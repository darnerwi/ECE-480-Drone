"""Read native MAVLink 2 sensor output, with pymavlink CRC validation.

Examples (from Firmware):
  python Tests/capture_mavlink.py --port COM11 --seconds 30 --display-hz 2
  python Tests/capture_mavlink.py --port COM11 --seconds 30 --expected-distance-m 1.0
  python Tests/capture_mavlink.py --port COM11 --seconds 30 --rotation-axis x
  python Tests/capture_mavlink.py --input capture.mavlink --output replay.jsonl

Install Tests/requirements-mavlink.txt first. --seconds 0 streams until Ctrl+C.
Close other readers of the COM port. This script does not send commands or
reset the MCU. JSONL, raw .mavlink bytes and .summary.json are saved together.
JSON null represents unknown/nonfinite MAVLink values. A wire/protocol pass
does not establish optical safety, axis calibration or distance accuracy.
"""

from __future__ import annotations

import argparse
from collections import Counter
from datetime import datetime, timezone
import json
import math
from pathlib import Path
import sys
import time


EXPECTED_MESSAGES = ("HEARTBEAT", "OPTICAL_FLOW_RAD", "DISTANCE_SENSOR", "SCALED_IMU")


def finite(value):
    return isinstance(value, (int, float)) and math.isfinite(value)


def json_safe(value):
    if isinstance(value, float) and not math.isfinite(value):
        return None
    if isinstance(value, dict):
        return {str(key): json_safe(item) for key, item in value.items()}
    if isinstance(value, (list, tuple)):
        return [json_safe(item) for item in value]
    if isinstance(value, (bytes, bytearray)):
        return value.hex()
    return value


class Stats:
    def __init__(self):
        self.count = 0
        self.total = self.squares = 0.0
        self.minimum = self.maximum = None

    def add(self, value):
        self.count += 1
        self.total += value
        self.squares += value * value
        self.minimum = value if self.minimum is None else min(self.minimum, value)
        self.maximum = value if self.maximum is None else max(self.maximum, value)

    def summary(self):
        return {"count": self.count, "min": self.minimum, "max": self.maximum,
                "mean": self.total / self.count if self.count else None,
                "rms": math.sqrt(self.squares / self.count) if self.count else None}


class RotationStats:
    """Paired, same-window angular integrals; fit flow = slope * gyro."""

    def __init__(self):
        self.count = self.sign_matches = self.sign_samples = 0
        self.gyro = self.flow = self.gg = self.ff = self.gf = 0.0
        self.total_motion = self.error2 = 0.0

    def add(self, gyro, flow):
        self.count += 1
        self.gyro += gyro
        self.flow += flow
        self.gg += gyro * gyro
        self.ff += flow * flow
        self.gf += gyro * flow
        self.total_motion += abs(gyro)
        self.error2 += (flow - gyro) ** 2
        if flow != 0.0 and gyro != 0.0:
            self.sign_samples += 1
            self.sign_matches += (flow > 0.0) == (gyro > 0.0)

    def summary(self, minimum_motion):
        enough = self.count >= 10 and self.total_motion >= minimum_motion
        denominator = (self.count * self.gg - self.gyro ** 2) * (
            self.count * self.ff - self.flow ** 2)
        correlation = ((self.count * self.gf - self.gyro * self.flow) /
                       math.sqrt(denominator)) if denominator > 0 else None
        return {"state": "MEASURED_REVIEW_REQUIRED" if enough else "INSUFFICIENT_MOTION",
                "paired_windows": self.count, "total_abs_gyro_rad": self.total_motion,
                "flow_per_gyro_slope": self.gf / self.gg if self.gg > 0 else None,
                "correlation": correlation,
                "flow_minus_gyro_rmse_rad": math.sqrt(self.error2 / self.count) if self.count else None,
                "same_sign_fraction": self.sign_matches / self.sign_samples if self.sign_samples else None,
                "note": "Expected slope/sign near +1 only for aligned sensors and controlled pure rotation; not calibration certification."}


class CaptureAnalysis:
    def __init__(self, expected_distance=None, distance_tolerance=0.05,
                 rotation_axis=None, minimum_quality=1, minimum_rotation=0.1,
                 system_id=1, component_id=200):
        self.expected_distance = expected_distance
        self.distance_tolerance = distance_tolerance
        self.rotation_axis = rotation_axis
        self.minimum_quality = minimum_quality
        self.minimum_rotation = minimum_rotation
        self.system_id, self.component_id = system_id, component_id
        self.messages = Counter()
        self.other_sources = Counter()
        self.problems = Counter()
        self.previous_sequence = {}
        self.previous_timestamp = {}
        self.arrivals = {}
        self.distance = Stats()
        self.distance_error = Stats()
        self.distance_within_tolerance = 0
        self.distance_unknown_quality = 0
        self.rotation = RotationStats()
        self.integrations = Stats()
        self.valid_flow_records = 0

    def consume(self, message, elapsed_s, sequence=None, system_id=1, component_id=200):
        """Consume a decoded message dictionary. No pymavlink dependency here."""
        kind = message.get("mavpackettype", "UNKNOWN")
        if system_id != self.system_id or component_id != self.component_id:
            self.other_sources[f"{system_id}/{component_id}"] += 1
            return
        self.messages[kind] += 1
        if kind not in self.arrivals:
            self.arrivals[kind] = [elapsed_s, elapsed_s]
        self.arrivals[kind][1] = elapsed_s
        source = (system_id, component_id)
        if sequence is not None:
            if source in self.previous_sequence:
                delta = (sequence - self.previous_sequence[source]) & 255
                if delta == 0:
                    self.problems["duplicate_packet_sequence"] += 1
                elif delta <= 128:
                    self.problems["estimated_missing_packets"] += delta - 1
                else:
                    self.problems["out_of_order_or_restart_sequence"] += 1
            self.previous_sequence[source] = sequence

        timestamp = message.get("time_usec", message.get("time_boot_ms"))
        repeated_sample = False
        if timestamp is not None:
            if kind in self.previous_timestamp:
                delta = timestamp - self.previous_timestamp[kind]
                repeated_sample = delta == 0
                if repeated_sample:
                    self.problems[f"{kind}_duplicate_sample_timestamp"] += 1
                if "time_boot_ms" in message:
                    delta &= 0xFFFFFFFF
                    backwards = delta > 0x7FFFFFFF
                    scale = 1000.0
                else:
                    backwards = delta < 0
                    scale = 1_000_000.0
                if backwards:
                    self.problems["timestamp_backwards_or_restart"] += 1
                elif delta / scale > 0.5:
                    self.problems[f"{kind}_timestamp_gap_over_500ms"] += 1
            self.previous_timestamp[kind] = timestamp

        if kind == "DISTANCE_SENSOR" and not repeated_sample:
            self._distance(message)
        elif kind == "OPTICAL_FLOW_RAD" and not repeated_sample:
            self._flow(message)
        elif kind == "SCALED_IMU":
            if not all(finite(message.get(key)) for key in ("xacc", "yacc", "zacc", "xgyro", "ygyro", "zgyro")):
                self.problems["invalid_imu_fields"] += 1

    def _distance(self, message):
        current, low, high = (message.get(key) for key in ("current_distance", "min_distance", "max_distance"))
        quality = message.get("signal_quality", 0)
        if message.get("orientation") != 25:
            self.problems["unexpected_distance_orientation"] += 1
        if message.get("type") != 0:
            self.problems["unexpected_distance_type"] += 1
        if (not all(finite(item) for item in (current, low, high)) or
                high <= low or current <= 0 or not low <= current <= high or
                quality == 1 or quality < 0 or quality > 100):
            self.problems["invalid_distance_record"] += 1
            return
        if quality == 0:
            self.distance_unknown_quality += 1
            return
        metres = current / 100.0
        self.distance.add(metres)
        if self.expected_distance is not None:
            error = metres - self.expected_distance
            self.distance_error.add(error)
            self.distance_within_tolerance += abs(error) <= self.distance_tolerance + 1e-9

    def _flow(self, message):
        interval = message.get("integration_time_us", 0)
        quality = message.get("quality", 0)
        if not finite(interval) or interval <= 0:
            self.problems["invalid_flow_integration_time"] += 1
            return
        self.integrations.add(interval)
        if quality == 0:
            self.problems["flow_quality_zero"] += 1
            return
        if not all(finite(message.get(key)) for key in ("integrated_x", "integrated_y")):
            self.problems["nonfinite_valid_flow"] += 1
            return
        self.valid_flow_records += 1
        if not self.rotation_axis or quality < self.minimum_quality:
            return
        flow = message.get("integrated_" + self.rotation_axis)
        gyro = message.get("integrated_" + self.rotation_axis + "gyro")
        if not finite(gyro):
            self.problems["rotation_unknown_gyro"] += 1
            return
        # Exclude stationary quantisation and gyro bias from the scale fit.
        if abs(gyro) >= 0.001:
            self.rotation.add(gyro, flow)

    def summary(self, elapsed_s):
        rates = {}
        for kind, (first, last) in self.arrivals.items():
            rates[kind] = (self.messages[kind] - 1) / (last - first) if last > first else None
        distance = {"valid_metres": self.distance.summary(),
                    "unknown_quality_records": self.distance_unknown_quality}
        if self.expected_distance is None:
            distance["tape_check"] = "NOT_REQUESTED"
        elif self.distance_error.count < 10:
            distance["tape_check"] = "INSUFFICIENT_VALID_READINGS"
        else:
            distance["tape_check"] = ("ALL_READINGS_WITHIN_TOLERANCE" if
                self.distance_within_tolerance == self.distance_error.count else "OUTSIDE_TOLERANCE")
        if self.expected_distance is not None:
            distance.update(expected_metres=self.expected_distance,
                            tolerance_metres=self.distance_tolerance,
                            errors_metres=self.distance_error.summary(),
                            readings_within_tolerance=self.distance_within_tolerance)
        return {"elapsed_s": elapsed_s, "expected_source": f"{self.system_id}/{self.component_id}",
                "message_counts": dict(self.messages), "estimated_rates_hz": rates,
                "missing_message_types": [kind for kind in EXPECTED_MESSAGES if self.messages[kind] == 0],
                "other_source_counts": dict(self.other_sources), "problems": dict(self.problems),
                "flow_integration_us": self.integrations.summary(), "distance": distance,
                "sensor_checks": {
                    "flow": "VALID_FLOW_SEEN" if self.valid_flow_records else "NO_VALID_FLOW",
                    "range": "VALID_RANGE_SEEN" if self.distance.count else "NO_VALID_RANGE",
                    "imu": "IMU_MESSAGES_SEEN" if self.messages["SCALED_IMU"] else "NO_IMU_MESSAGES"},
                "rotation": self.rotation.summary(self.minimum_rotation) if self.rotation_axis else {"state": "NOT_REQUESTED"},
                "scope": "Protocol and bench metrics only. No optical-safety or flight-readiness certification."}


def format_message(message):
    kind = message.get("mavpackettype", "UNKNOWN")
    if kind == "OPTICAL_FLOW_RAD":
        return (f"FLOW dt={message['integration_time_us']} us quality={message['quality']} "
                f"flow=({message['integrated_x']:.5f}, {message['integrated_y']:.5f}) rad "
                f"gyro=({message['integrated_xgyro']:.5f}, {message['integrated_ygyro']:.5f}, "
                f"{message['integrated_zgyro']:.5f}) rad distance={message['distance']:.3f} m")
    if kind == "DISTANCE_SENSOR":
        return (f"TOF distance={message['current_distance'] / 100.0:.2f} m "
                f"quality={message.get('signal_quality', 0)} orientation={message['orientation']}")
    if kind == "SCALED_IMU":
        return (f"IMU accel=({message['xacc']}, {message['yacc']}, {message['zacc']}) mg "
                f"gyro=({message['xgyro']}, {message['ygyro']}, {message['zgyro']}) mrad/s")
    if kind == "HEARTBEAT":
        return f"HEARTBEAT type={message['type']} state={message['system_status']}"
    return kind


def parse_args(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    source = parser.add_mutually_exclusive_group()
    source.add_argument("--port", help="Serial device, default COM11")
    source.add_argument("--input", type=Path, help="Replay raw MAVLink bytes instead of opening serial")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--seconds", type=float, default=30.0, help="Capture duration; 0 means until Ctrl+C")
    parser.add_argument("--display-hz", type=float, default=2.0)
    parser.add_argument("--output", type=Path, help="JSONL output path; raw and summary files are adjacent")
    parser.add_argument("--expected-distance-m", type=float)
    parser.add_argument("--distance-tolerance-m", type=float, default=0.05)
    parser.add_argument("--rotation-axis", choices=("x", "y"))
    parser.add_argument("--min-flow-quality", type=int, default=1)
    parser.add_argument("--min-rotation-rad", type=float, default=0.1)
    parser.add_argument("--system-id", type=int, default=1)
    parser.add_argument("--component-id", type=int, default=200)
    args = parser.parse_args(argv)
    if (not finite(args.seconds) or args.seconds < 0 or not finite(args.display_hz) or
            args.display_hz <= 0 or args.display_hz > 100):
        parser.error("--seconds must be finite and nonnegative; --display-hz must be in (0,100]")
    if args.baud <= 0 or not 1 <= args.system_id <= 255 or not 0 <= args.component_id <= 255:
        parser.error("Invalid baud, system ID or component ID")
    if not 0 <= args.min_flow_quality <= 255:
        parser.error("--min-flow-quality must be in [0,255]")
    if (not finite(args.distance_tolerance_m) or args.distance_tolerance_m < 0 or
            not finite(args.min_rotation_rad) or args.min_rotation_rad <= 0):
        parser.error("Invalid distance tolerance or minimum rotation")
    if args.expected_distance_m is not None and (not finite(args.expected_distance_m) or args.expected_distance_m <= 0):
        parser.error("--expected-distance-m must be finite and positive")
    if args.input and not args.input.is_file():
        parser.error("--input file does not exist")
    args.port = args.port or "COM11"
    return args


def main(argv=None):
    args = parse_args(argv)
    try:
        from pymavlink.dialects.v20 import common
        import serial
    except ImportError as exc:
        print(f"Missing dependency: {exc}. Install: python -m pip install -r Tests/requirements-mavlink.txt", file=sys.stderr)
        return 2
    timestamp = datetime.now(timezone.utc).strftime("%Y%m%d-%H%M%S")
    output = args.output or Path(__file__).resolve().parents[1] / "build" / "hardware-tests" / f"mavlink-{timestamp}.jsonl"
    output = output.resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    raw_path, summary_path = output.with_suffix(".mavlink"), output.with_suffix(".summary.json")
    if args.input and args.input.resolve() in (output, raw_path, summary_path):
        print("Output must not overwrite input.", file=sys.stderr)
        return 2
    if len({output, raw_path, summary_path}) != 3:
        print("--output must have a distinct JSONL suffix.", file=sys.stderr)
        return 2
    analysis = CaptureAnalysis(args.expected_distance_m, args.distance_tolerance_m,
                               args.rotation_axis, args.min_flow_quality, args.min_rotation_rad,
                               args.system_id, args.component_id)
    parser = common.MAVLink(None)
    parser.robust_parsing = True
    last_display = {}
    byte_count = bad_data_bytes = bad_data_records = crc_failures = 0
    ascii_seen = False
    trailing = b""
    started = time.monotonic()
    stream = None
    interrupted = False
    exit_code = 0
    error = None
    try:
        if args.input:
            stream = args.input.open("rb")
        else:
            stream = serial.Serial(port=None, baudrate=args.baud, timeout=0.2,
                                   bytesize=8, parity="N", stopbits=1,
                                   xonxoff=False, rtscts=False, dsrdtr=False)
            stream.dtr = stream.rts = False
            stream.port = args.port
            stream.open()
        print(f"Reading {args.input or args.port}; expected MAVLink source {args.system_id}/{args.component_id}")
        print(f"Log: {output}\nCtrl+C stops capture; no commands are sent.")
        with output.open("w", encoding="utf-8") as log, raw_path.open("wb") as raw:
            def record(value):
                log.write(json.dumps(json_safe(value), allow_nan=False) + "\n")
                log.flush()
            record({"record": "metadata", "started_utc": datetime.now(timezone.utc).isoformat(),
                    "arguments": {key: str(value) if isinstance(value, Path) else value for key, value in vars(args).items()},
                    "dialect": "pymavlink.dialects.v20.common"})
            started = time.monotonic()
            next_notice = 5.0
            while args.seconds == 0 or time.monotonic() - started < args.seconds:
                data = stream.read(4096 if args.input else max(1, min(stream.in_waiting, 4096)))
                elapsed = time.monotonic() - started
                if not data:
                    if args.input:
                        break
                    if elapsed >= next_notice and not analysis.messages:
                        print("No expected-source MAVLink messages yet. Check port, close other readers, and load the MAVLink build.", file=sys.stderr)
                        next_notice += 5.0
                    continue
                raw.write(data)
                raw.flush()
                byte_count += len(data)
                if not ascii_seen and any(prefix in trailing + data for prefix in (b"IMU t_ms=", b"FLOW t_ms=", b"TOF t_ms=")):
                    print("ASCII sensor output detected: the board is running the TEXT build, not native MAVLink.", file=sys.stderr)
                    ascii_seen = True
                    if not analysis.messages:
                        error = "TEXT firmware detected; load the MAVLink build before capturing."
                        exit_code = 1
                        break
                trailing = (trailing + data)[-10:]
                for packet in parser.parse_buffer(data) or []:
                    message = packet.to_dict()
                    if packet.get_type() == "BAD_DATA":
                        bad_data_records += 1
                        bad_data_bytes += len(getattr(packet, "data", b""))
                        reason = str(getattr(packet, "reason", ""))
                        crc_failures += "crc" in reason.lower()
                        record({"record": "bad_data", "elapsed_s": elapsed, "reason": reason,
                                "data_hex": bytes(getattr(packet, "data", b"")).hex()})
                        continue
                    system_id, component_id = packet.get_srcSystem(), packet.get_srcComponent()
                    analysis.consume(message, elapsed, packet.get_seq(), system_id, component_id)
                    record({"record": "message", "elapsed_s": elapsed, "source_system": system_id,
                            "source_component": component_id, "packet_sequence": packet.get_seq(),
                            "message": message})
                    kind = packet.get_type()
                    if (system_id == args.system_id and component_id == args.component_id and
                            elapsed - last_display.get(kind, -math.inf) >= 1.0 / args.display_hz):
                        print(format_message(message))
                        last_display[kind] = elapsed
    except KeyboardInterrupt:
        interrupted = True
    except (OSError, serial.SerialException) as exc:
        error = str(exc)
        print(f"Capture failed: {exc}", file=sys.stderr)
        exit_code = 2
    finally:
        if stream is not None:
            stream.close()
    summary = analysis.summary(time.monotonic() - started)
    summary.update(raw_bytes=byte_count, bad_data_records=bad_data_records,
                   discarded_bytes=bad_data_bytes, crc_failures=crc_failures,
                   ascii_sensor_output_seen=ascii_seen, interrupted=interrupted, error=error,
                   jsonl=str(output), raw=str(raw_path))
    with summary_path.open("w", encoding="utf-8") as writer:
        json.dump(json_safe(summary), writer, indent=2, allow_nan=False)
        writer.write("\n")
    print(json.dumps(json_safe(summary), indent=2, allow_nan=False))
    print(f"Summary: {summary_path}")
    if not analysis.messages and not exit_code:
        print("No expected-source MAVLink messages decoded.", file=sys.stderr)
        exit_code = 1
    return exit_code


if __name__ == "__main__":
    raise SystemExit(main())
