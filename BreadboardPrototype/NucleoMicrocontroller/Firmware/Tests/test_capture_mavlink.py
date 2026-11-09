"""Pure bench-analysis tests; no serial hardware or pymavlink is needed."""

import json
import math
import unittest

from capture_mavlink import CaptureAnalysis, json_safe, parse_args


def distance(cm=100, **fields):
    message = dict(mavpackettype="DISTANCE_SENSOR", time_boot_ms=100,
                   min_distance=0, max_distance=3000, current_distance=cm,
                   type=0, id=0, orientation=25, covariance=255, signal_quality=100)
    message.update(fields)
    return message


def flow(angle=0.02, gyro=0.02, **fields):
    message = dict(mavpackettype="OPTICAL_FLOW_RAD", time_usec=100000,
                   integration_time_us=100000, integrated_x=angle, integrated_y=0.0,
                   integrated_xgyro=gyro, integrated_ygyro=0.0, integrated_zgyro=0.0,
                   quality=100, distance=-1.0)
    message.update(fields)
    return message


class AnalysisTests(unittest.TestCase):
    def test_tape_measure_pass_requires_reference_and_ten_samples(self):
        analysis = CaptureAnalysis(expected_distance=1.0)
        for index in range(9):
            analysis.consume(distance(time_boot_ms=index * 100), index / 10)
        self.assertEqual(analysis.summary(1)["distance"]["tape_check"], "INSUFFICIENT_VALID_READINGS")
        analysis.consume(distance(time_boot_ms=900), 0.9)
        self.assertEqual(analysis.summary(1)["distance"]["tape_check"], "ALL_READINGS_WITHIN_TOLERANCE")
        self.assertEqual(analysis.summary(1)["distance"]["valid_metres"]["mean"], 1.0)

    def test_bad_distance_does_not_create_accuracy_pass(self):
        analysis = CaptureAnalysis(expected_distance=1.0)
        for index, value in enumerate((0, 65535, 51200, -1)):
            analysis.consume(distance(value, time_boot_ms=index * 100), 0)
        analysis.consume(distance(signal_quality=1, time_boot_ms=400), 0)
        analysis.consume(distance(signal_quality=0, time_boot_ms=500), 0)
        result = analysis.summary(1)
        self.assertEqual(result["distance"]["valid_metres"]["count"], 0)
        self.assertEqual(result["distance"]["unknown_quality_records"], 1)
        self.assertEqual(result["problems"]["invalid_distance_record"], 5)
        self.assertEqual(result["distance"]["tape_check"], "INSUFFICIENT_VALID_READINGS")

    def test_tape_failure_reports_error_and_tolerance_fraction(self):
        analysis = CaptureAnalysis(expected_distance=1.0, distance_tolerance=0.05)
        for index in range(10):
            analysis.consume(distance(105 if index < 9 else 120, time_boot_ms=index * 100), index / 10)
        result = analysis.summary(1)["distance"]
        self.assertEqual(result["tape_check"], "OUTSIDE_TOLERANCE")
        self.assertEqual(result["readings_within_tolerance"], 9)
        self.assertAlmostEqual(result["errors_metres"]["mean"], 0.065)

    def test_controlled_rotation_metrics_detect_sign_reversal(self):
        aligned = CaptureAnalysis(rotation_axis="x")
        reversed_axis = CaptureAnalysis(rotation_axis="x")
        for index in range(20):
            angle = 0.01 * (index % 4 + 1) * (-1 if index % 2 else 1)
            aligned.consume(flow(angle, angle, time_usec=index * 100000), index / 10)
            reversed_axis.consume(flow(-angle, angle, time_usec=index * 100000), index / 10)
        good, bad = aligned.summary(2)["rotation"], reversed_axis.summary(2)["rotation"]
        self.assertEqual(good["state"], "MEASURED_REVIEW_REQUIRED")
        self.assertAlmostEqual(good["flow_per_gyro_slope"], 1.0)
        self.assertAlmostEqual(good["correlation"], 1.0)
        self.assertEqual(good["flow_minus_gyro_rmse_rad"], 0)
        self.assertAlmostEqual(bad["flow_per_gyro_slope"], -1.0)
        self.assertEqual(bad["same_sign_fraction"], 0)

    def test_stationary_unknown_gyro_and_bad_quality_cannot_pass_rotation(self):
        analysis = CaptureAnalysis(rotation_axis="x")
        for index in range(20):
            analysis.consume(flow(0, 0, time_usec=index * 300000), index / 10)
            analysis.consume(flow(gyro=math.nan, time_usec=index * 300000 + 100000), index / 10)
            analysis.consume(flow(quality=0, time_usec=index * 300000 + 200000), index / 10)
        result = analysis.summary(2)
        self.assertEqual(result["rotation"]["state"], "INSUFFICIENT_MOTION")
        self.assertEqual(result["rotation"]["paired_windows"], 0)
        self.assertEqual(result["problems"]["rotation_unknown_gyro"], 20)
        self.assertEqual(result["problems"]["flow_quality_zero"], 20)

    def test_source_filter_sequence_wrap_and_gap(self):
        analysis = CaptureAnalysis()
        for index, sequence in enumerate((254, 255, 0, 2, 2)):
            analysis.consume(flow(time_usec=index * 100000), index / 10, sequence)
        analysis.consume(flow(), 1, 3, system_id=2)
        result = analysis.summary(1)
        self.assertEqual(result["message_counts"]["OPTICAL_FLOW_RAD"], 5)
        self.assertEqual(result["problems"]["estimated_missing_packets"], 1)
        self.assertEqual(result["problems"]["duplicate_packet_sequence"], 1)
        self.assertEqual(result["other_source_counts"], {"2/200": 1})

    def test_timestamp_wrap_and_long_gap(self):
        analysis = CaptureAnalysis()
        analysis.consume(distance(time_boot_ms=0xFFFFFFF0), 0)
        analysis.consume(distance(time_boot_ms=84), .1)
        analysis.consume(distance(time_boot_ms=1084), 1.1)
        result = analysis.summary(1.1)
        self.assertNotIn("timestamp_backwards_or_restart", result["problems"])
        self.assertEqual(result["problems"]["DISTANCE_SENSOR_timestamp_gap_over_500ms"], 1)

    def test_repeated_distance_sample_cannot_fake_a_tape_check(self):
        analysis = CaptureAnalysis(expected_distance=1.0)
        for index in range(20):
            analysis.consume(distance(time_boot_ms=100), index / 10, sequence=index)
        result = analysis.summary(2)
        self.assertEqual(result["distance"]["tape_check"], "INSUFFICIENT_VALID_READINGS")
        self.assertEqual(result["distance"]["valid_metres"]["count"], 1)
        self.assertEqual(result["problems"]["DISTANCE_SENSOR_duplicate_sample_timestamp"], 19)

    def test_json_unknowns_are_standards_compliant(self):
        value = json_safe({"gyro": math.nan, "other": [math.inf, -math.inf], "raw": b"\xfd\x01"})
        self.assertEqual(json.loads(json.dumps(value, allow_nan=False)),
                         {"gyro": None, "other": [None, None], "raw": "fd01"})

    def test_cli_defaults_and_continuous_mode(self):
        args = parse_args(["--seconds", "0"])
        self.assertEqual(args.port, "COM11")
        self.assertEqual(args.seconds, 0)
        self.assertEqual(args.display_hz, 2)


if __name__ == "__main__":
    unittest.main()
