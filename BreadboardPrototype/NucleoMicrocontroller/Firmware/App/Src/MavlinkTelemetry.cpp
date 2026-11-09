#include "MavlinkTelemetry.h"
#include <cstring>
#include <limits>

namespace {
constexpr int Abs(int value) { return value < 0 ? -value : value; }
static_assert(Abs(MAVLINK_FLOW_X_AXIS) >= 1 && Abs(MAVLINK_FLOW_X_AXIS) <= 2 &&
              Abs(MAVLINK_FLOW_Y_AXIS) >= 1 && Abs(MAVLINK_FLOW_Y_AXIS) <= 2 &&
              Abs(MAVLINK_FLOW_X_AXIS) != Abs(MAVLINK_FLOW_Y_AXIS), "Flow axis mapping");
static_assert(Abs(MAVLINK_IMU_X_AXIS) >= 1 && Abs(MAVLINK_IMU_X_AXIS) <= 3 &&
              Abs(MAVLINK_IMU_Y_AXIS) >= 1 && Abs(MAVLINK_IMU_Y_AXIS) <= 3 &&
              Abs(MAVLINK_IMU_Z_AXIS) >= 1 && Abs(MAVLINK_IMU_Z_AXIS) <= 3 &&
              Abs(MAVLINK_IMU_X_AXIS) != Abs(MAVLINK_IMU_Y_AXIS) &&
              Abs(MAVLINK_IMU_X_AXIS) != Abs(MAVLINK_IMU_Z_AXIS) &&
              Abs(MAVLINK_IMU_Y_AXIS) != Abs(MAVLINK_IMU_Z_AXIS), "IMU axis mapping");
constexpr int kImuAxes[3] = {MAVLINK_IMU_X_AXIS, MAVLINK_IMU_Y_AXIS, MAVLINK_IMU_Z_AXIS};
constexpr float kRadiansPerMdpsMs = 0.000000017453292519943295f;
constexpr float kMradsPerMdps = 0.017453292519943295f;
constexpr uint32_t kMaxGyroGapMs = 20U;

int32_t Axis(const int32_t* values, int axis)
{
  return axis < 0 ? -values[-axis - 1] : values[axis - 1];
}
int16_t Clamp16(int32_t value)
{
  return static_cast<int16_t>(value > 32767 ? 32767 : value < -32768 ? -32768 : value);
}
void Put16(uint8_t* p, uint16_t value)
{
  p[0] = static_cast<uint8_t>(value); p[1] = static_cast<uint8_t>(value >> 8U);
}
void Put32(uint8_t* p, uint32_t value)
{
  Put16(p, static_cast<uint16_t>(value)); Put16(p + 2, static_cast<uint16_t>(value >> 16U));
}
void Put64(uint8_t* p, uint64_t value)
{
  Put32(p, static_cast<uint32_t>(value)); Put32(p + 4, static_cast<uint32_t>(value >> 32U));
}
void PutFloat(uint8_t* p, float value)
{
  static_assert(sizeof(float) == 4U && std::numeric_limits<float>::is_iec559, "IEEE754 float required");
  uint32_t bits; std::memcpy(&bits, &value, sizeof(bits)); Put32(p, bits);
}
void CrcByte(uint16_t& crc, uint8_t byte)
{
  uint8_t tmp = byte ^ static_cast<uint8_t>(crc);
  tmp ^= static_cast<uint8_t>(tmp << 4U);
  crc = static_cast<uint16_t>((crc >> 8U) ^ (static_cast<uint16_t>(tmp) << 8U) ^
                            (static_cast<uint16_t>(tmp) << 3U) ^ (tmp >> 4U));
}
/* MAVLink2: trim trailing zero payload bytes, checksum header excluding STX,
 * payload and common.xml CRC-extra. Unsigned packets, sysid=1/compid=200. */
size_t Packet(uint8_t* p, uint8_t id, const uint8_t* payload, uint8_t length,
              uint8_t extra, uint8_t& sequence)
{
  while (length > 1U && payload[length - 1U] == 0U) { --length; }
  p[0] = 0xFDU; p[1] = length; p[2] = p[3] = 0U; p[4] = sequence++;
  p[5] = 1U; p[6] = 200U; p[7] = id; p[8] = p[9] = 0U;
  std::memcpy(p + 10, payload, length);
  uint16_t crc = 0xFFFFU;
  for (size_t i = 1U; i < static_cast<size_t>(10U + length); ++i) { CrcByte(crc, p[i]); }
  CrcByte(crc, extra); Put16(p + 10U + length, crc);
  return 12U + length;
}
}

void MavlinkTelemetry::Reset(uint32_t nowMs)
{
  *this = MavlinkTelemetry{};
  observedMs_ = nowMs;
  uptimeUs_ = static_cast<uint64_t>(nowMs) * 1000U;
}
void MavlinkTelemetry::ClearWindow()
{
  flowSum_[0] = flowSum_[1] = 0;
  gyroSum_[0] = gyroSum_[1] = gyroSum_[2] = 0.0f;
  durationMs_ = 0U; quality_ = 255U; gyroValid_ = true;
}
uint64_t MavlinkTelemetry::Timestamp(uint32_t sampleMs, uint32_t nowMs) const
{
  return uptimeUs_ - static_cast<uint64_t>(nowMs - sampleMs) * 1000U;
}

bool MavlinkTelemetry::IntegrateGyro(uint32_t startMs, uint32_t endMs, float result[3]) const
{
  const uint32_t interval = endMs - startMs;
  const GyroPoint* current = nullptr;
  uint32_t cursor = startMs;
  /* Zero-order hold using timestamped IMU samples. Every segment has bounded
   * age. Endpoints are the same host read-completion timestamps as flow.
   * This is not hardware synchronization or an IMU bias calibration. */
  for (uint8_t i = 0U; i < historyCount_; ++i)
  {
    const GyroPoint& point = history_[(historyHead_ + 16U - historyCount_ + i) & 15U];
    if (static_cast<uint32_t>(startMs - point.ms) <= kMaxGyroGapMs)
    {
      current = &point;
    }
    else if (static_cast<uint32_t>(point.ms - startMs) <= interval)
    {
      if (!current || static_cast<uint32_t>(point.ms - current->ms) > kMaxGyroGapMs) { return false; }
      for (unsigned axis = 0; axis < 3U; ++axis)
      {
        result[axis] += static_cast<float>(Axis(current->rate, kImuAxes[axis])) *
                        static_cast<float>(point.ms - cursor) * kRadiansPerMdpsMs;
      }
      cursor = point.ms; current = &point;
    }
  }
  if (!current || static_cast<uint32_t>(endMs - current->ms) > kMaxGyroGapMs) { return false; }
  for (unsigned axis = 0; axis < 3U; ++axis)
  {
    result[axis] += static_cast<float>(Axis(current->rate, kImuAxes[axis])) *
                    static_cast<float>(endMs - cursor) * kRadiansPerMdpsMs;
  }
  return true;
}

void MavlinkTelemetry::Observe(uint32_t nowMs, const ImuSample& imu, bool imuFresh,
                              const FlowSample& flow, bool flowFresh)
{
  uptimeUs_ += static_cast<uint64_t>(nowMs - observedMs_) * 1000U;
  observedMs_ = nowMs;
  if (!imuFresh)
  {
    historyCount_ = 0U; gyroValid_ = false;
  }
  else if (imu.sequence != imuSequence_)
  {
    if (imu.sequence != imuSequence_ + 1U) { historyCount_ = 0U; }
    imuSequence_ = imu.sequence;
    GyroPoint& point = history_[historyHead_];
    point.ms = imu.timestampMs;
    for (unsigned axis = 0; axis < 3U; ++axis) { point.rate[axis] = imu.gyroMdps[axis]; }
    historyHead_ = (historyHead_ + 1U) & 15U;
    if (historyCount_ < 16U) { ++historyCount_; }
  }
  if (!flowFresh || !flow.trackingValid)
  {
    flowBaseline_ = false; ClearWindow(); return;
  }
  if (flow.sequence == flowSequence_) { return; }
  const bool consecutive = flow.sequence == flowSequence_ + 1U;
  flowSequence_ = flow.sequence;
  const uint32_t dt = flow.timestampMs - flowPreviousMs_;
  const uint32_t startMs = flowPreviousMs_;
  flowPreviousMs_ = flow.timestampMs;
  if (!flowBaseline_ || !consecutive || dt == 0U || dt > 100U || durationMs_ + dt > 200U)
  {
    flowBaseline_ = true; ClearWindow(); return; /* first delta has unknown start */
  }
  const int32_t delta[2] = {flow.dx, flow.dy};
  flowSum_[0] += Axis(delta, MAVLINK_FLOW_X_AXIS);
  flowSum_[1] += Axis(delta, MAVLINK_FLOW_Y_AXIS);
  durationMs_ += dt; flowEndMs_ = flow.timestampMs;
  /* Bright-mode SQUAL floor from PAW3902/PX4. No invented confidence on faults. */
  const uint8_t quality = flow.squal <= 25U ? 0U :
      static_cast<uint8_t>((static_cast<uint32_t>(flow.squal) - 25U) * 255U / 230U);
  if (quality < quality_) { quality_ = quality; }
  float segment[3] = {};
  if (IntegrateGyro(startMs, flow.timestampMs, segment))
  {
    for (unsigned axis = 0; axis < 3U; ++axis) { gyroSum_[axis] += segment[axis]; }
  }
  else { gyroValid_ = false; }
}

size_t MavlinkTelemetry::Encode(uint8_t* output, size_t capacity, uint32_t nowMs,
                               const ImuSample& imu, bool imuFresh,
                               const TofSample& tof, bool tofFresh)
{
  if (!output || capacity < kMaxPacketBytes) { return 0U; }
  /* One UART buffer contains whole frames; no writes past kMaxPacketBytes. */
  uint8_t payload[44] = {};
  size_t used = 0U;
  if (!sentHeartbeat_ || static_cast<uint32_t>(nowMs - lastHeartbeatMs_) >= 1000U)
  {
    payload[4] = 18U; /* MAV_TYPE_ONBOARD_CONTROLLER */
    payload[5] = 8U;  /* MAV_AUTOPILOT_INVALID: sensor peripheral */
    payload[7] = 4U;  /* MAV_STATE_ACTIVE: running, NOT sensor-health certification */
    payload[8] = 3U;
    used += Packet(output + used, 0U, payload, 9U, 50U, sequence_);
    sentHeartbeat_ = true; lastHeartbeatMs_ = nowMs;
  }
  std::memset(payload, 0, sizeof(payload));
  if (imuFresh)
  {
    Put32(payload, imu.timestampMs);
    for (unsigned axis = 0; axis < 3U; ++axis)
    {
      Put16(payload + 4U + axis * 2U, static_cast<uint16_t>(Clamp16(Axis(imu.accelMg, kImuAxes[axis]))));
      const float mrads = static_cast<float>(Axis(imu.gyroMdps, kImuAxes[axis])) * kMradsPerMdps;
      Put16(payload + 10U + axis * 2U, static_cast<uint16_t>(Clamp16(static_cast<int32_t>(mrads))));
    }
    /* No magnetometer/temperature provided; fields remain zero. */
    used += Packet(output + used, 26U, payload, 24U, 170U, sequence_);
  }
  std::memset(payload, 0, sizeof(payload));
  const bool hasFlow = durationMs_ > 0U;
  Put64(payload, Timestamp(hasFlow ? flowEndMs_ : nowMs, nowMs));
  Put32(payload + 8, durationMs_ * 1000U);
  PutFloat(payload + 12, static_cast<float>(flowSum_[0]) * MAVLINK_FLOW_RAD_PER_COUNT);
  PutFloat(payload + 16, static_cast<float>(flowSum_[1]) * MAVLINK_FLOW_RAD_PER_COUNT);
  for (unsigned axis = 0; axis < 3U; ++axis)
  {
    PutFloat(payload + 20U + axis * 4U, hasFlow && gyroValid_ ? gyroSum_[axis] :
             std::numeric_limits<float>::quiet_NaN());
  }
  PutFloat(payload + 36, -1.0f); /* center-of-flow/ToF alignment NOT yet confirmed */
  Put16(payload + 40, 32767U);  /* unknown temperature, not an invented 0 C */
  payload[43] = hasFlow ? quality_ : 0U;
  used += Packet(output + used, 106U, payload, 44U, 138U, sequence_);
  ClearWindow();

  /* common.xml has no current_distance invalid sentinel. Omit unknown,
   * stale, bad-status, no-target and out-of-spec readings entirely. */
  if (tofFresh && tof.valid && tof.rangeValid && tof.sdkStatus == 0 &&
      tof.amplitude > 0U && tof.quality > 1U && tof.rangeMm >= 10 && tof.rangeMm <= 30000)
  {
    std::memset(payload, 0, sizeof(payload));
    Put32(payload, tof.timestampMs);
    Put16(payload + 4, 1U); Put16(payload + 6, 3000U);
    Put16(payload + 8, static_cast<uint16_t>((tof.rangeMm + 5) / 10));
    payload[12] = MAVLINK_DISTANCE_ORIENTATION;
    payload[13] = 255U; /* covariance unknown */
    payload[38] = tof.quality > 100U ? 100U : tof.quality;
    used += Packet(output + used, 132U, payload, 39U, 85U, sequence_);
  }
  return used;
}
