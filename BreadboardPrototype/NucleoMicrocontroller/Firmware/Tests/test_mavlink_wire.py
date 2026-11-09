"""Independently decode native C++ fixtures using the official pymavlink dialect.

Run Tests/run_mavlink_tests.ps1 first, then python -m unittest discover -s
Tests -p test_mavlink_wire.py. Fixtures are synthetic, not hardware evidence.
"""
import json
import math
from pathlib import Path
import unittest

from pymavlink.dialects.v20 import common

FIXTURE = Path(__file__).resolve().parents[1] / "build/mavlink-host-tests/fixture.mavlink"


def decode(data):
    parser = common.MAVLink(None)
    parser.robust_parsing = True
    return parser.parse_buffer(data) or []


class WireTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.raw = FIXTURE.read_bytes()
        cls.packets = decode(cls.raw)
        cls.by_type = {item.get_type(): item for item in cls.packets}
        cls.contract = json.loads(FIXTURE.with_name("fixture-contract.json").read_text())

    def test_common_dialect_crc_and_packet_identity(self):
        self.assertEqual([item.get_type() for item in self.packets], self.contract["messages"])
        for sequence, item in enumerate(self.packets):
            self.assertEqual((item.get_srcSystem(), item.get_srcComponent()), (1, 200))
            self.assertEqual(item.get_seq(), sequence)
            self.assertEqual(item.get_msgbuf()[0], 0xFD)
            # Official encoder must reproduce exactly the native MCU bytes.
            encoder = common.MAVLink(None, srcSystem=1, srcComponent=200)
            encoder.seq = sequence
            original = bytes(item.get_msgbuf())
            self.assertEqual(bytes(item.pack(encoder)), original)
        heartbeat = self.by_type["HEARTBEAT"]
        self.assertEqual(heartbeat.type, common.MAV_TYPE_ONBOARD_CONTROLLER)
        self.assertEqual(heartbeat.autopilot, common.MAV_AUTOPILOT_INVALID)
        self.assertEqual(heartbeat.mavlink_version, 3)

    def test_flow_radians_and_same_interval_gyro(self):
        flow = self.by_type["OPTICAL_FLOW_RAD"]
        self.assertEqual(flow.time_usec, 110000)
        self.assertEqual(flow.integration_time_us, 100000)
        scale = 1.0 / (11.914 * 39.3701)
        self.assertAlmostEqual(flow.integrated_x, 55 * scale, places=6)
        self.assertAlmostEqual(flow.integrated_y, -110 * scale, places=6)
        for actual, degrees_per_second in zip(
                (flow.integrated_xgyro, flow.integrated_ygyro, flow.integrated_zgyro), (90, -45, 30)):
            self.assertAlmostEqual(actual, math.radians(degrees_per_second) * 0.1, places=6)
        self.assertGreater(flow.quality, 0)
        self.assertEqual(flow.distance, -1.0)  # colocation is unverified

    def test_distance_centimetres_and_imu_units(self):
        distance = self.by_type["DISTANCE_SENSOR"]
        self.assertEqual(distance.current_distance, 124)
        self.assertEqual((distance.min_distance, distance.max_distance), (1, 3000))
        self.assertEqual(distance.type, common.MAV_DISTANCE_SENSOR_LASER)
        self.assertEqual(distance.orientation, common.MAV_SENSOR_ROTATION_PITCH_270)
        self.assertEqual(distance.covariance, 255)
        self.assertEqual(distance.signal_quality, 91)
        imu = self.by_type["SCALED_IMU"]
        self.assertEqual((imu.xacc, imu.yacc, imu.zacc), (123, -456, 981))
        self.assertEqual((imu.xgyro, imu.ygyro, imu.zgyro), (1570, -785, 523))

    def test_corruption_is_rejected_and_stream_recovers(self):
        packet = bytearray(self.by_type["DISTANCE_SENSOR"].get_msgbuf())
        packet[18] ^= 1  # corrupt one range payload byte without changing CRC
        packets = decode(bytes(packet) + self.raw)
        self.assertTrue(any(item.get_type() == "BAD_DATA" for item in packets))
        valid = [item.get_type() for item in packets if item.get_type() != "BAD_DATA"]
        self.assertEqual(valid, self.contract["messages"])


if __name__ == "__main__":
    unittest.main()
