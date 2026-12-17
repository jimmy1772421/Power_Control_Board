import json
import sys
import unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from telemetry_monitor import parse_frame, display

class MonitorTest(unittest.TestCase):
    def frame(self):
        return dict(v=1, seq=7, ms=1000, sample_ms=990,
                    set_mv=20000, command_mv=19000, state="FALL", enabled=True,
                    measurements=dict(vin_mv=29022, vout_mv=19800,
                                      iout_ma=123, vdda_mv=3300))

    def test_valid(self):
        row = parse_frame(json.dumps(self.frame()))
        self.assertEqual(row["vin_mv"], 29022)
        self.assertIn("29.022 V", display(row))
        self.assertIn("FALL", display(row))

    def test_invalid_adc(self):
        f = self.frame()
        f.update(measurements=None, state="ADC_ERR", enabled=False)
        row = parse_frame(json.dumps(f))
        self.assertEqual(row["vin_mv"], "")
        self.assertIn("---", display(row))

    def test_rejects_corruption(self):
        for line in ('[]', '{"v":2}', '{"v":1}', 'not json'):
            with self.assertRaises(ValueError):
                parse_frame(line)
        f = self.frame()
        f["measurements"]["vin_mv"] = "bad"
        with self.assertRaises(ValueError):
            parse_frame(json.dumps(f))

if __name__ == "__main__":
    unittest.main()
