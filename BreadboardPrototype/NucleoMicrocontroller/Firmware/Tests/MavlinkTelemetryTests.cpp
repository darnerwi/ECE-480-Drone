#include "MavlinkTelemetry.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>

namespace {
unsigned failures = 0U;
std::vector<uint8_t> fixture;
constexpr double kPi = 3.14159265358979323846;
constexpr double kNominalRadPerCount = 1.0 / (11.914 * 39.3701);

void Expect(bool condition, const char* reason)
{
  if (!condition) { std::fprintf(stderr, "FAIL: %s\n", reason); ++failures; }
}
void Near(double actual, double expected, double tolerance, const char* reason)
{
  Expect(std::isfinite(actual) && std::fabs(actual - expected) <= tolerance, reason);
}
void Run(const char* name, void (*test)())
{
  const unsigned before = failures;
  std::printf("[RUN ] %s\n", name); std::fflush(stdout);
  test();
  std::printf("[%s] %s\n", before == failures ? "PASS" : "FAIL", name);
  std::fflush(stdout);
}

struct Frame {
  uint32_t id = 0U;
  uint8_t sequence = 0U;
  uint8_t length = 0U;
  std::array<uint8_t, 255> payload{};
};
using Frames = std::vector<Frame>;
using Buffer = std::array<uint8_t, MavlinkTelemetry::kMaxPacketBytes>;

uint16_t U16(const uint8_t* bytes)
{
  return static_cast<uint16_t>(bytes[0] | (static_cast<uint16_t>(bytes[1]) << 8U));
}
int16_t I16(const uint8_t* bytes) { return static_cast<int16_t>(U16(bytes)); }
uint32_t U32(const uint8_t* bytes)
{
  return static_cast<uint32_t>(U16(bytes)) | (static_cast<uint32_t>(U16(bytes + 2)) << 16U);
}
uint64_t U64(const uint8_t* bytes)
{
  return static_cast<uint64_t>(U32(bytes)) | (static_cast<uint64_t>(U32(bytes + 4)) << 32U);
}
float F32(const uint8_t* bytes)
{
  const uint32_t bits = U32(bytes);
  float value;
  std::memcpy(&value, &bits, sizeof(value));
  return value;
}
/* Independent bitwise CRC-16/MCRF4XX, rather than the encoder's byte-fold
 * algorithm. Fixtures are also decoded externally by pymavlink. */
uint16_t BitCrc(uint16_t crc, uint8_t value)
{
  crc ^= value;
  for (unsigned bit = 0U; bit < 8U; ++bit)
  {
    crc = static_cast<uint16_t>((crc >> 1U) ^ ((crc & 1U) ? 0x8408U : 0U));
  }
  return crc;
}
Frames Parse(const uint8_t* bytes, size_t count)
{
  Frames frames;
  size_t cursor = 0U;
  while (cursor < count)
  {
    if (count - cursor < 12U) { Expect(false, "complete MAVLink2 frame header"); break; }
    const uint8_t* p = bytes + cursor;
    const size_t size = 12U + p[1];
    if (size > count - cursor) { Expect(false, "complete MAVLink2 frame payload"); break; }
    Expect(p[0] == 0xFDU && p[2] == 0U && p[3] == 0U, "unsigned MAVLink2 framing");
    Expect(p[5] == 1U && p[6] == 200U, "stable source system/component identifiers");
    Frame frame;
    frame.id = static_cast<uint32_t>(p[7]) | (static_cast<uint32_t>(p[8]) << 8U) |
               (static_cast<uint32_t>(p[9]) << 16U);
    frame.sequence = p[4]; frame.length = p[1];
    std::memcpy(frame.payload.data(), p + 10U, frame.length);
    Expect(frame.length >= 1U && (frame.length == 1U || p[9U + frame.length] != 0U),
           "MAVLink2 trims trailing zero bytes while retaining one payload byte");
    uint8_t extra = 0U;
    switch (frame.id)
    {
      case 0U: extra = 50U; break;
      case 26U: extra = 170U; break;
      case 106U: extra = 138U; break;
      case 132U: extra = 85U; break;
      default: Expect(false, "only declared common-dialect messages emitted"); break;
    }
    uint16_t crc = 0xFFFFU;
    for (size_t i = 1U; i < 10U + frame.length; ++i) { crc = BitCrc(crc, p[i]); }
    crc = BitCrc(crc, extra);
    Expect(crc == U16(p + 10U + frame.length), "independent CRC matches complete packet");
    frames.push_back(frame); cursor += size;
  }
  Expect(cursor == count, "no stray text or partial packet mixed into output");
  return frames;
}
const Frame* Find(const Frames& frames, uint32_t id)
{
  for (const Frame& frame : frames) { if (frame.id == id) { return &frame; } }
  return nullptr;
}
const Frame& Require(const Frames& frames, uint32_t id)
{
  const Frame* frame = Find(frames, id);
  Expect(frame != nullptr, "required message present");
  static const Frame missing;
  return frame ? *frame : missing;
}
ImuSample Imu(uint32_t ms, uint32_t sequence)
{
  ImuSample sample;
  sample.timestampMs = ms; sample.sequence = sequence; sample.valid = true;
  sample.accelMg[0] = 123; sample.accelMg[1] = -456; sample.accelMg[2] = 981;
  sample.gyroMdps[0] = 90000; sample.gyroMdps[1] = -45000; sample.gyroMdps[2] = 30000;
  return sample;
}
FlowSample Flow(uint32_t ms, uint32_t sequence, int32_t dx = 1, int32_t dy = -2)
{
  FlowSample sample;
  sample.timestampMs = ms; sample.sequence = sequence;
  sample.dx = dx; sample.dy = dy; sample.squal = 255U;
  sample.valid = true; sample.trackingValid = true;
  return sample;
}
TofSample Range(uint32_t ms = 110U, int32_t mm = 1235)
{
  TofSample sample;
  sample.timestampMs = ms; sample.sequence = 5U; sample.rangeMm = mm;
  sample.amplitude = 500U; sample.quality = 91U;
  sample.valid = true; sample.rangeValid = true; sample.sdkStatus = 0;
  return sample;
}
Frames Encode(MavlinkTelemetry& telemetry, uint32_t nowMs,
              const ImuSample& imu = ImuSample{}, bool imuFresh = false,
              const TofSample& range = TofSample{}, bool rangeFresh = false)
{
  Buffer bytes{};
  const size_t count = telemetry.Encode(bytes.data(), bytes.size(), nowMs, imu, imuFresh, range, rangeFresh);
  Expect(count > 0U && count <= bytes.size(), "encoder returns a bounded packet collection");
  return Parse(bytes.data(), count);
}

void TestWindowAndFixture()
{
  MavlinkTelemetry telemetry;
  telemetry.Reset(0U);
  for (uint32_t sequence = 1U; sequence <= 11U; ++sequence)
  {
    const uint32_t ms = sequence * 10U;
    const ImuSample imu = Imu(ms, sequence);
    const FlowSample flow = Flow(ms, sequence, sequence == 1U ? 777 : static_cast<int32_t>(sequence - 1U),
                                 sequence == 1U ? 777 : -2 * static_cast<int32_t>(sequence - 1U));
    telemetry.Observe(ms, imu, true, flow, true);
    telemetry.Observe(ms, imu, true, flow, true); // repeat main-loop observation: not another sample
  }
  Buffer bytes{};
  const size_t count = telemetry.Encode(bytes.data(), bytes.size(), 110U, Imu(110U, 11U), true, Range(), true);
  const Frames frames = Parse(bytes.data(), count);
  Expect(frames.size() == 4U, "healthy collection has heartbeat, IMU, flow and distance");
  const Frame& flow = Require(frames, 106U);
  Expect(U64(flow.payload.data()) == 110000U && U32(flow.payload.data() + 8U) == 100000U,
         "flow timestamp and measured 100ms integration window");
  Near(F32(flow.payload.data() + 12U), 55.0 * kNominalRadPerCount, 0.000001,
       "all ten distinct X deltas accumulated, first unknown delta excluded");
  Near(F32(flow.payload.data() + 16U), -110.0 * kNominalRadPerCount, 0.000001,
       "all ten distinct Y deltas accumulated once");
  Near(F32(flow.payload.data() + 20U), kPi / 20.0, 0.000001, "90deg/s over100ms becomes pi/20rad");
  Near(F32(flow.payload.data() + 24U), -kPi / 40.0, 0.000001, "negative Y gyro integral");
  Near(F32(flow.payload.data() + 28U), kPi / 60.0, 0.000001, "Z gyro integral uses same interval");
  Near(F32(flow.payload.data() + 36U), -1.0, 0.0, "unconfirmed center-of-flow distance stays unknown");
  Expect(flow.payload[43] == 255U, "high-quality tracking retained");
  const Frame& imu = Require(frames, 26U);
  Expect(U32(imu.payload.data()) == 110U && I16(imu.payload.data() + 4U) == 123 &&
         I16(imu.payload.data() + 6U) == -456 && I16(imu.payload.data() + 8U) == 981,
         "scaled IMU timestamp and acceleration remain milliseconds and mG");
  Expect(I16(imu.payload.data() + 10U) == 1570 && I16(imu.payload.data() + 12U) == -785 &&
         I16(imu.payload.data() + 14U) == 523, "gyro millidegrees/s converted to milliradians/s");
  const Frame& distance = Require(frames, 132U);
  Expect(U16(distance.payload.data() + 8U) == 124U && distance.payload[12] == 25U &&
         distance.payload[13] == 255U && distance.payload[38] == 91U,
         "1235mm becomes124cm with downward orientation, unknown covariance and real quality");
  const Frame& heartbeat = Require(frames, 0U);
  Expect(heartbeat.payload[4] == 18U && heartbeat.payload[5] == 8U && heartbeat.payload[8] == 3U,
         "heartbeat declares a sensor-side controller, not a flight autopilot");
  for (size_t i = 0U; i < frames.size(); ++i)
  {
    Expect(frames[i].sequence == static_cast<uint8_t>(i), "one sequence increment per complete message");
  }
  fixture.assign(bytes.begin(), bytes.begin() + static_cast<Buffer::difference_type>(count));
  const Frames consumed = Encode(telemetry, 110U);
  const Frame& empty = Require(consumed, 106U);
  Expect(U32(empty.payload.data() + 8U) == 0U && empty.payload[43] == 0U,
         "already-sent accumulated flow cannot be replayed as fresh");
}

void TestDistanceValidation()
{
  for (unsigned fault = 0U; fault < 11U; ++fault)
  {
    MavlinkTelemetry telemetry; telemetry.Reset(0U);
    TofSample sample = Range(); bool fresh = true;
    switch (fault)
    {
      case 0U: fresh = false; break;
      case 1U: sample.valid = false; break;
      case 2U: sample.rangeValid = false; break;
      case 3U: sample.sdkStatus = -113; break;
      case 4U: sample.quality = 0U; break;
      case 5U: sample.quality = 1U; break;
      case 6U: sample.amplitude = 0U; break;
      case 7U: sample.rangeMm = 511999; break;
      case 8U: sample.rangeMm = 9; break;
      case 9U: sample.rangeMm = 30001; break;
      default: sample.rangeMm = -100; break;
    }
    telemetry.Observe(110U, ImuSample{}, false, FlowSample{}, false);
    Expect(Find(Encode(telemetry, 110U, ImuSample{}, false, sample, fresh), 132U) == nullptr,
           "stale, invalid, no-target, bad-status or out-of-range ToF is omitted");
  }
}

void TestDistanceUnitsAndLimits()
{
  const int32_t input[] = {10, 14, 15, 1234, 1235, 30000};
  const uint16_t expected[] = {1U, 1U, 2U, 123U, 124U, 3000U};
  for (unsigned i = 0U; i < sizeof(input) / sizeof(input[0]); ++i)
  {
    MavlinkTelemetry telemetry; telemetry.Reset(0U);
    telemetry.Observe(110U, ImuSample{}, false, FlowSample{}, false);
    const Frames frames = Encode(telemetry, 110U, ImuSample{}, false, Range(105U, input[i]), true);
    const Frame& distance = Require(frames, 132U);
    Expect(U32(distance.payload.data()) == 105U && U16(distance.payload.data() + 4U) == 1U &&
           U16(distance.payload.data() + 6U) == 3000U && U16(distance.payload.data() + 8U) == expected[i],
           "measurement timestamp, specified limits and rounded centimeter units");
  }
}

void TestMissingAndGappedGyro()
{
  MavlinkTelemetry missing; missing.Reset(0U);
  missing.Observe(10U, ImuSample{}, false, Flow(10U, 1U), true);
  missing.Observe(20U, ImuSample{}, false, Flow(20U, 2U), true);
  const Frames frames = Encode(missing, 20U);
  const Frame& flow = Require(frames, 106U);
  Expect(Find(frames, 26U) == nullptr, "missing IMU not emitted as zero-valued measurements");
  for (unsigned axis = 0U; axis < 3U; ++axis)
  {
    Expect(std::isnan(F32(flow.payload.data() + 20U + axis * 4U)), "missing gyro integral is NaN");
  }
  MavlinkTelemetry gap; gap.Reset(0U);
  gap.Observe(10U, Imu(10U, 1U), true, Flow(10U, 1U), true);
  gap.Observe(20U, Imu(10U, 1U), true, Flow(20U, 2U), true);
  gap.Observe(30U, Imu(10U, 1U), true, Flow(30U, 3U), true);
  gap.Observe(40U, Imu(40U, 2U), true, Flow(40U, 4U), true);
  const Frames gapFrames = Encode(gap, 40U);
  const Frame& gapped = Require(gapFrames, 106U);
  Expect(std::isnan(F32(gapped.payload.data() + 20U)), "30ms gyro sample gap does not become a fabricated integral");
}

void TestFlowFaultAndRecovery()
{
  MavlinkTelemetry telemetry; telemetry.Reset(0U);
  telemetry.Observe(10U, Imu(10U, 1U), true, Flow(10U, 1U, 777), true);
  telemetry.Observe(20U, Imu(20U, 2U), true, Flow(20U, 2U, 2), true);
  FlowSample invalid = Flow(30U, 3U, 300); invalid.trackingValid = false;
  telemetry.Observe(30U, Imu(30U, 3U), true, invalid, true);
  const Frames lost = Encode(telemetry, 30U);
  const Frame& flowLost = Require(lost, 106U);
  Expect(U32(flowLost.payload.data() + 8U) == 0U && flowLost.payload[43] == 0U,
         "tracking loss discards incomplete flow window");
  telemetry.Observe(40U, Imu(40U, 4U), true, Flow(40U, 4U, 400), true);
  telemetry.Observe(50U, Imu(50U, 5U), true, Flow(50U, 5U, 5), true);
  const Frames recovered = Encode(telemetry, 50U);
  const Frame& flow = Require(recovered, 106U);
  Expect(U32(flow.payload.data() + 8U) == 10000U, "recovery restarts a known-boundary window");
  Near(F32(flow.payload.data() + 12U), 5.0 * kNominalRadPerCount, 0.000001,
       "unbounded recovery delta and pre-fault deltas are excluded");
  telemetry.Observe(60U, Imu(60U, 6U), true, Flow(60U, 6U, 600), false);
  const Frames stale = Encode(telemetry, 60U);
  Expect(Require(stale, 106U).payload[43] == 0U, "stale flow cannot retain quality from an earlier window");
}

void TestVariableGyroWindow()
{
  MavlinkTelemetry telemetry; telemetry.Reset(0U);
  ImuSample first = Imu(10U, 1U);
  telemetry.Observe(10U, first, true, Flow(10U, 1U), true);
  ImuSample middle = Imu(15U, 2U); middle.gyroMdps[0] = 180000;
  telemetry.Observe(15U, middle, true, Flow(10U, 1U), true);
  ImuSample last = Imu(20U, 3U); last.gyroMdps[0] = 0;
  telemetry.Observe(20U, last, true, Flow(20U, 2U), true);
  const Frames frames = Encode(telemetry, 20U, last, true);
  Near(F32(Require(frames, 106U).payload.data() + 20U), 3.0 * kPi / 400.0, 0.000001,
       "gyro history integrates90deg/s for5ms plus180deg/s for5ms, not finalzero sample");
}

void TestWindowQuality()
{
  MavlinkTelemetry telemetry; telemetry.Reset(0U);
  telemetry.Observe(10U, Imu(10U, 1U), true, Flow(10U, 1U), true);
  FlowSample weak = Flow(20U, 2U); weak.squal = 48U;
  telemetry.Observe(20U, Imu(20U, 2U), true, weak, true);
  telemetry.Observe(30U, Imu(30U, 3U), true, Flow(30U, 3U), true);
  const Frames frames = Encode(telemetry, 30U);
  Expect(Require(frames, 106U).payload[43] == 25U,
         "window quality retains weakest normalized bright-mode observation rather than lastsample");
}

void TestSkippedFlowAndLongWindow()
{
  MavlinkTelemetry telemetry; telemetry.Reset(0U);
  telemetry.Observe(10U, Imu(10U, 1U), true, Flow(10U, 1U), true);
  telemetry.Observe(20U, Imu(20U, 2U), true, Flow(20U, 2U), true);
  telemetry.Observe(40U, Imu(40U, 3U), true, Flow(40U, 4U, 400), true);
  const Frames skipped = Encode(telemetry, 40U);
  Expect(Require(skipped, 106U).payload[43] == 0U, "skipped flow sequence invalidates incomplete accumulation");
  telemetry.Observe(50U, Imu(50U, 4U), true, Flow(50U, 5U, 5), true);
  const Frames recovered = Encode(telemetry, 50U);
  Near(F32(Require(recovered, 106U).payload.data() + 12U), 5.0 * kNominalRadPerCount, 0.000001,
       "next consecutive flow can recover after a skipped read");
  telemetry.Observe(200U, Imu(200U, 5U), true, Flow(200U, 6U, 600), true);
  const Frames longGap = Encode(telemetry, 200U);
  Expect(U32(Require(longGap, 106U).payload.data() + 8U) == 0U,
         "unbounded long flow read interval is discarded rather than called100ms");
}

void TestBufferAndCadence()
{
  MavlinkTelemetry telemetry; telemetry.Reset(0U);
  std::array<uint8_t, MavlinkTelemetry::kMaxPacketBytes + 32U> storage;
  storage.fill(0xCDU);
  Expect(telemetry.Encode(storage.data() + 16U, MavlinkTelemetry::kMaxPacketBytes - 1U, 0U,
                          ImuSample{}, false, TofSample{}, false) == 0U, "short buffer rejected");
  Expect(telemetry.Encode(nullptr, MavlinkTelemetry::kMaxPacketBytes, 0U,
                          ImuSample{}, false, TofSample{}, false) == 0U, "null buffer rejected");
  for (uint8_t byte : storage) { Expect(byte == 0xCDU, "rejected encode does not alter caller memory"); }
  telemetry.Observe(0U, Imu(0U, 1U), true, FlowSample{}, false);
  const size_t used = telemetry.Encode(storage.data() + 16U, MavlinkTelemetry::kMaxPacketBytes,
                                       0U, Imu(0U, 1U), true, Range(0U), true);
  Expect(used <= MavlinkTelemetry::kMaxPacketBytes, "all four messages fit declared maximum");
  const Frames first = Parse(storage.data() + 16U, used);
  Expect(Require(first, 0U).sequence == 0U, "rejected encode does not consume heartbeat or packet sequence");
  for (size_t i = 0U; i < 16U; ++i)
  {
    Expect(storage[i] == 0xCDU && storage[16U + MavlinkTelemetry::kMaxPacketBytes + i] == 0xCDU,
           "encoder preserves leading and trailing canaries");
  }
  const uint32_t times[] = {999U, 1000U, 1999U, 2000U};
  for (unsigned i = 0U; i < 4U; ++i)
  {
    telemetry.Observe(times[i], ImuSample{}, false, FlowSample{}, false);
    const Frames frames = Encode(telemetry, times[i]);
    Expect((Find(frames, 0U) != nullptr) == ((i & 1U) != 0U), "heartbeat emitted at1Hz without deadline replay");
  }
}

void TestTimestampAndSequenceWrap()
{
  MavlinkTelemetry telemetry; telemetry.Reset(0xFFFFFFF0U);
  telemetry.Observe(0xFFFFFFFAU, Imu(0xFFFFFFFAU, 1U), true, Flow(0xFFFFFFFAU, 1U), true);
  telemetry.Observe(4U, Imu(4U, 2U), true, Flow(4U, 2U), true);
  const Frames wrapped = Encode(telemetry, 4U, Imu(4U, 2U), true);
  const Frame& flow = Require(wrapped, 106U);
  Expect(U64(flow.payload.data()) == (0x100000000ULL + 4U) * 1000U &&
         U32(flow.payload.data() + 8U) == 10000U, "64-bit flow uptime remains monotonic across32-bit millisecond wrap");
  Expect(U32(Require(wrapped, 26U).payload.data()) == 4U, "SCALED_IMU preserves specified32-bit time_boot_ms rollover");
  telemetry.Reset(0U);
  uint8_t next = 0U; unsigned total = 0U;
  for (uint32_t ms = 0U; ms < 350U; ++ms)
  {
    telemetry.Observe(ms, ImuSample{}, false, FlowSample{}, false);
    const Frames frames = Encode(telemetry, ms);
    for (const Frame& frame : frames)
    {
      Expect(frame.sequence == next++, "packet sequence increments modulo256 across all message types");
      ++total;
    }
  }
  Expect(total > 256U, "sequence rollover test exercises more than256 packets");
}

void TestClampingAndUnavailableFields()
{
  MavlinkTelemetry telemetry; telemetry.Reset(0U);
  ImuSample sample = Imu(100U, 1U);
  sample.accelMg[0] = 40000; sample.accelMg[1] = -40000;
  sample.gyroMdps[0] = 2000000; sample.gyroMdps[1] = -2000000;
  telemetry.Observe(100U, sample, true, FlowSample{}, false);
  const Frames frames = Encode(telemetry, 100U, sample, true);
  const Frame& imu = Require(frames, 26U);
  Expect(I16(imu.payload.data() + 4U) == 32767 && I16(imu.payload.data() + 6U) == -32768 &&
         I16(imu.payload.data() + 10U) == 32767 && I16(imu.payload.data() + 12U) == -32768,
         "scaled IMU extremes saturate instead of wrapping sign");
  Expect(I16(imu.payload.data() + 16U) == 0 && I16(imu.payload.data() + 18U) == 0 &&
         I16(imu.payload.data() + 20U) == 0 && I16(imu.payload.data() + 22U) == 0,
         "unsupported magnetometer and temperature remain unset");
}

void SaveFixture()
{
  std::ofstream out("fixture.mavlink", std::ios::binary | std::ios::trunc);
  out.write(reinterpret_cast<const char*>(fixture.data()), static_cast<std::streamsize>(fixture.size()));
  Expect(static_cast<bool>(out), "known-value binary fixture saved");
  out.close();
  std::ofstream contract("fixture-contract.json", std::ios::trunc);
  contract << "{\n  \"source\": [1,200],\n  \"messages\": [\"HEARTBEAT\",\"SCALED_IMU\",\"OPTICAL_FLOW_RAD\",\"DISTANCE_SENSOR\"],\n"
           << "  \"time_usec\": 110000,\n  \"integration_time_us\": 100000,\n  \"flow_counts\": [55,-110],\n"
           << "  \"rad_per_count\": 0.002131944458956472,\n  \"gyro_integrals_rad\": [0.15707963267948966,-0.07853981633974483,0.05235987755982989],\n"
           << "  \"scaled_accel_mg\": [123,-456,981],\n  \"scaled_gyro_mrad_s\": [1570,-785,523],\n"
           << "  \"distance_cm\": 124,\n  \"min_distance_cm\": 1,\n  \"max_distance_cm\": 3000,\n"
           << "  \"distance_orientation\": 25,\n  \"distance_quality\": 91,\n  \"distance_covariance\": 255\n}\n";
  Expect(static_cast<bool>(contract), "fixture expected-values contract saved");
}
}

int main()
{
  Run("Every flow delta once, matching gyro window and known-value fixture", TestWindowAndFixture);
  Run("No-target, stale and invalid ToF omitted", TestDistanceValidation);
  Run("Distance centimeter rounding and specified limits", TestDistanceUnitsAndLimits);
  Run("Missing and gapped gyro integrals stay unknown", TestMissingAndGappedGyro);
  Run("Time-varying gyro uses the exact flow interval", TestVariableGyroWindow);
  Run("Window quality retains weakest scene", TestWindowQuality);
  Run("Tracking fault, stale flow and rebaseline recovery", TestFlowFaultAndRecovery);
  Run("Skipped flow sequence and long read interval", TestSkippedFlowAndLongWindow);
  Run("UART buffer canaries, rejection and heartbeat cadence", TestBufferAndCadence);
  Run("Boot timestamp and packet sequence rollover", TestTimestampAndSequenceWrap);
  Run("IMU saturation and unavailable fields", TestClampingAndUnavailableFields);
  SaveFixture();
  std::printf("11 MAVLink scenarios: %s (%u failed checks)\n", failures == 0U ? "PASS" : "FAIL", failures);
  return failures == 0U ? 0 : 1;
}
