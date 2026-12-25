import io
from dataclasses import replace
from types import SimpleNamespace
import unittest

from tools.can_application import MockInputs, Sample, Signal
from tools.can_inventory import CSV_HEADER, candump_frame, inventory, read_capture


class CanInventoryTests(unittest.TestCase):
    def report(self, source, format_="candump", **options):
        return inventory(read_capture(io.StringIO(source), format_), **options)

    def test_namespace_and_statistics(self):
        report = self.report(
            "(0.000000) can0 123#0001\n"
            "(0.000000) can0 00000123#04\n"
            "(0.000000) can1 123#07\n"
            "(0.000001) can0 123#R2\n"
            "(0.000011) can0 123#0101\n"
            "(0.000035) can0 123#010201\n"
            "(0.000050) can1 123#08\n",
            expected_period_us=15, timeout_us=14,
        )
        entries = {(item["channel"], item["format"], item["flags"]): item for item in report}
        data = entries["can0", "standard", "data"]
        self.assertEqual(data["count"], 3)
        self.assertEqual(data["identifier"], 0x123)
        self.assertEqual(data["mean_period_us"], 17.5)
        self.assertEqual(data["jitter_span_us"], 13)
        self.assertEqual(data["dlcs"], [2, 3])
        self.assertEqual(data["dlc_changes"], 1)
        self.assertEqual(data["byte_change_mask"], 3)
        self.assertTrue(data["gap_exceeds_expected_period"])
        self.assertTrue(data["timed_out"])
        self.assertFalse(entries["can1", "standard", "data"]["timed_out"])
        self.assertEqual(entries["can0", "extended", "data"]["count"], 1)
        self.assertEqual(entries["can0", "standard", "rtr"]["dlcs"], [2])

    def test_normalized_csv(self):
        header = ",".join(CSV_HEADER)
        report = self.report(header + "\n0,can0,extended,1FFFFFFF,data,0,\n"
                             "2,can0,standard,7FF,data,8,0011223344556677\n", "csv")
        self.assertEqual({item["identifier"] for item in report}, {0x1FFFFFFF, 0x7FF})
        self.assertTrue(all(item["classification"] == "unclassified" for item in report))

    def test_rejects_malformed_or_regressing_logs(self):
        for text in ("(0) can0 800#\n", "(0) can0 20000000#\n",
                     "(0) can0 123##0DE\n", "(0) can0 123#XYZ\n",
                     "(0) can0 123#000000000000000000\n",
                     "(1) can0 123#\n(0) can1 123#\n"):
            with self.subTest(text=text), self.assertRaises(ValueError):
                self.report(text)
        header = ",".join(CSV_HEADER)
        with self.assertRaisesRegex(ValueError, "payload length"):
            self.report(header + "\n0,can0,standard,123,data,2,AB\n", "csv")

    def test_mock_distinguishes_missing_future_stale_and_invalid(self):
        inputs = MockInputs()
        self.assertIsNone(inputs.read(Signal.TORQUE_REQUEST_NM, 20, 10))
        inputs.supply(Signal.STATIC_TORQUE_NM, Sample(-15, 10, True))
        inputs.supply(Signal.GEAR, Sample("D", 11, True))
        self.assertEqual(inputs.read(Signal.STATIC_TORQUE_NM, 20, 10).value, -15)
        self.assertIsNone(inputs.read(Signal.GEAR, 10, 10))
        self.assertIsNone(inputs.read(Signal.STATIC_TORQUE_NM, 21, 10))
        inputs.supply(Signal.GEAR, Sample("", 12, False))
        self.assertIsNone(inputs.read(Signal.GEAR, 12, 10))
        with self.assertRaises(ValueError):
            inputs.supply(Signal.GEAR, Sample("D", 11, True))
        with self.assertRaises(ValueError):
            inputs.supply(Signal.MAP_ABSOLUTE_PA, Sample(float("nan"), 12, True))

    def test_direct_aggregation_rejects_regression(self):
        frames = [candump_frame("(2) can0 123#"), candump_frame("(1) can1 123#")]
        with self.assertRaisesRegex(ValueError, "timestamp regression"):
            inventory(frames)

    def test_replay_requires_typed_timestamps_payloads_and_validity(self):
        frame = candump_frame("(0) can0 123#01")
        for changes in (dict(identifier=True), dict(dlc=1.0), dict(data=bytearray([1]))):
            with self.subTest(changes=changes), self.assertRaises(ValueError):
                replace(frame, **changes)
        inputs = MockInputs()
        for bad in (True, -1, 0.5, 2**64, float("nan")):
            with self.subTest(bad=bad):
                with self.assertRaises(ValueError):
                    replace(frame, timestamp_us=bad)
                with self.assertRaises(ValueError):
                    inventory([frame], timeout_us=bad)
                with self.assertRaises(ValueError):
                    Sample(1, bad, True)
                with self.assertRaises(ValueError):
                    inputs.read(Signal.TORQUE_REQUEST_NM, bad, 10)
                with self.assertRaises(ValueError):
                    inputs.read(Signal.TORQUE_REQUEST_NM, 0, bad)
        with self.assertRaises(ValueError):
            Sample(1, 0, "false")
        with self.assertRaises(ValueError):
            self.report("(0) can0 123#01", "unknown")

    def test_direct_callers_cannot_skip_frame_or_sample_validation(self):
        frame = candump_frame("(0) can0 123#01")
        invalid = SimpleNamespace(**{**vars(frame), "identifier": True})
        with self.assertRaises(ValueError):
            inventory([invalid])
        inputs = MockInputs()
        signal = Signal.TORQUE_REQUEST_NM
        original = Sample(-5, 99, True)
        inputs.supply(signal, original)
        with self.assertRaises(ValueError):
            inputs.supply(signal, SimpleNamespace(value=10, timestamp_us=99.5, valid="false"))
        self.assertIs(inputs.read(signal, 100, 1), original)

    def test_mock_signal_domains(self):
        inputs = MockInputs()
        for signal, value in ((Signal.ENGINE_SPEED_RPM, True), (Signal.ENGINE_SPEED_RPM, -1),
                              (Signal.MAP_ABSOLUTE_PA, 0), (Signal.MAP_ABSOLUTE_PA, -100),
                              (Signal.THROTTLE_PERCENT, 101), (Signal.GEAR, "unknown"),
                              (Signal.COOLANT_C, -300)):
            with self.subTest(signal=signal, value=value), self.assertRaises(ValueError):
                inputs.supply(signal, Sample(value, 10, True))
        inputs.supply(Signal.ENGINE_SPEED_RPM, Sample(0, 10, True))
        inputs.supply(Signal.TORQUE_REQUEST_NM, Sample(-25, 10, True))
        self.assertEqual(inputs.read(Signal.ENGINE_SPEED_RPM, 10, 0).value, 0)
        self.assertEqual(inputs.read(Signal.TORQUE_REQUEST_NM, 10, 0).value, -25)
