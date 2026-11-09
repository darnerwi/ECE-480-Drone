#ifndef ECE480_MAVLINK_TELEMETRY_H
#define ECE480_MAVLINK_TELEMETRY_H

#include "Mpu6050.h"
#include "Paw3902.h"
#include "AfbrS50.h"
#include <stddef.h>
#include <stdint.h>

/* Sensor-frame defaults, NOT a verified vehicle mounting/calibration.
 * Signed one-based axes: +1=X, -2=-Y, etc. Adjust to the physical assembly.
 * PX4 PAW3902 nominal scale: 1/(11.914 CPI/m * 39.3701 inches/m).
 * https://github.com/PX4/PX4-Autopilot/blob/main/src/drivers/optical_flow/paw3902/PAW3902.cpp
 */
#ifndef MAVLINK_FLOW_RAD_PER_COUNT
#define MAVLINK_FLOW_RAD_PER_COUNT (1.0f / (11.914f * 39.3701f))
#endif
#ifndef MAVLINK_FLOW_X_AXIS
#define MAVLINK_FLOW_X_AXIS 1
#endif
#ifndef MAVLINK_FLOW_Y_AXIS
#define MAVLINK_FLOW_Y_AXIS 2
#endif
#ifndef MAVLINK_IMU_X_AXIS
#define MAVLINK_IMU_X_AXIS 1
#endif
#ifndef MAVLINK_IMU_Y_AXIS
#define MAVLINK_IMU_Y_AXIS 2
#endif
#ifndef MAVLINK_IMU_Z_AXIS
#define MAVLINK_IMU_Z_AXIS 3
#endif
#ifndef MAVLINK_DISTANCE_ORIENTATION
#define MAVLINK_DISTANCE_ORIENTATION 25 /* ROTATION_PITCH_270: downward */
#endif

/* TX-only MAVLink 2 common dialect. No receive/command or laser-control path.
 * Standard wire layouts/CRC extras, verified independently with pymavlink.
 * Only Encode writes the caller's buffer; UART retains it until completion.
 */
class MavlinkTelemetry {
 public:
  static constexpr size_t kMaxPacketBytes = 164U;
  void Reset(uint32_t nowMs);
  void Observe(uint32_t nowMs, const ImuSample& imu, bool imuFresh,
               const FlowSample& flow, bool flowFresh);
  size_t Encode(uint8_t* output, size_t capacity, uint32_t nowMs,
                const ImuSample& imu, bool imuFresh,
                const TofSample& tof, bool tofFresh);

 private:
  struct GyroPoint { uint32_t ms; int32_t rate[3]; };
  bool IntegrateGyro(uint32_t startMs, uint32_t endMs, float result[3]) const;
  void ClearWindow();
  uint64_t Timestamp(uint32_t sampleMs, uint32_t nowMs) const;
  uint8_t sequence_ = 0U;
  uint64_t uptimeUs_ = 0U;
  uint32_t observedMs_ = 0U;
  uint32_t lastHeartbeatMs_ = 0U;
  bool sentHeartbeat_ = false;
  GyroPoint history_[16] = {};
  uint8_t historyHead_ = 0U;
  uint8_t historyCount_ = 0U;
  uint32_t imuSequence_ = 0U;
  uint32_t flowSequence_ = 0U;
  uint32_t flowPreviousMs_ = 0U;
  bool flowBaseline_ = false;
  int32_t flowSum_[2] = {};
  float gyroSum_[3] = {};
  uint32_t durationMs_ = 0U;
  uint32_t flowEndMs_ = 0U;
  uint8_t quality_ = 255U;
  bool gyroValid_ = true;
};
#endif
