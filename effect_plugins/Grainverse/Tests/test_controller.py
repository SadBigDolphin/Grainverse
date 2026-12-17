"""Run with python -B effect_plugins/Grainverse/Tests/test_controller.py."""
import importlib.util
import json
from pathlib import Path
import sys
from types import SimpleNamespace
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
PARAMS = json.loads((ROOT / "parameters.json").read_text(encoding="utf8"))["parameters"]


class ControllerTest(unittest.TestCase):
    def setUp(self):
        self.slots = {(3, 2): "Grainverse (VST3)", (3, 4): "Other"}
        self.names = ["Wrapper"] + [p["name"] for p in reversed(PARAMS)]
        self.writes = {}
        plugins = SimpleNamespace(
            isValid=lambda t, s: (t, s) in self.slots,
            getPluginName=lambda t, s: self.slots[t, s],
            getParamCount=lambda t, s: len(self.names),
            getParamName=lambda i, t, s: self.names[i],
            setParamValue=lambda v, i, t, s: self.writes.update({(i, t, s): v}),
            getParamValue=lambda i, t, s: self.writes[i, t, s])
        spec = importlib.util.spec_from_file_location(
            "controller", ROOT / "FLStudio/Grainverse/device_Grainverse.py")
        self.c = importlib.util.module_from_spec(spec)
        with patch.dict(sys.modules, plugins=plugins, mixer=SimpleNamespace(trackNumber=lambda: 3)):
            spec.loader.exec_module(self.c)

    def test_mapping(self):
        self.assertEqual(list(self.c.PARAMETERS), [p["id"] for p in PARAMS])
        for p in PARAMS:
            key = p["id"]
            high = p.get("max", len(p.get("choices", [0, 1])) - 1)
            low = p.get("min", 0)
            skew = p.get("skew", 1)
            self.assertEqual(self.c.PARAMETERS[key], (p["name"], low, high, skew, p.get("step", 1)))
            for value in (low, p["default"], high):
                self.assertTrue(self.c.set_value(key, value))
                expected = ((value - low) / (high - low)) ** skew
                self.assertAlmostEqual(self.c.get_normalized(key), expected)
            for i in range(len(p.get("choices", []))):
                self.assertTrue(self.c.set_value(key, i))
                self.assertAlmostEqual(self.c.get_normalized(key), i / high)

    def test_slots(self):
        self.assertFalse(self.c.set_xy(.1, .8, 3, 4))
        self.assertFalse(self.c.set_xy(.1, .8, 2))
        self.slots[3, 0] = "Grainverse"
        self.assertFalse(self.c.set_xy(.1, .8))
        self.assertFalse(self.writes)
        self.assertTrue(self.c.set_xy(-1, 2, 3, 0))
        self.assertEqual(self.c.get_normalized("x", 3, 0), 0)
        self.assertEqual(self.c.get_normalized("y", 3, 0), 1)

    def test_names(self):
        self.assertTrue(self.c.set_xy(.2, .8))
        self.names.reverse()
        self.assertTrue(self.c.set_xy(.4, .7))
        self.assertEqual(self.c.get_normalized("x"), .4)
        self.assertEqual(self.c.get_normalized("y"), .7)
        self.writes.clear()
        self.names.append("Macro Y")
        self.assertFalse(self.c.set_xy(.4, .9))
        self.names.remove("Macro X")
        self.assertFalse(self.c.set_normalized("x", 1))
        self.assertFalse(self.c.set_normalized("bad", 1))
        self.assertFalse(self.writes)

    def test_events(self):
        for bad in (float("inf"), float("nan"), None):
            self.assertFalse(self.c.set_normalized("x", bad))
            self.assertFalse(self.c.set_xy(.4, bad))
        self.assertFalse(self.writes)
        for cc, handled in [(20, True), (23, True), (31, True), (19, False)]:
            event = SimpleNamespace(data1=cc, data2=65, handled=False)
            self.c.OnControlChange(event)
            self.assertEqual(event.handled, handled)
        self.assertEqual(self.c.get_normalized("freeze"), 1)
        self.assertAlmostEqual(self.c.get_normalized("motion"), .6)
        self.slots.clear()
        event = SimpleNamespace(data1=20, data2=80, handled=False)
        self.c.OnControlChange(event)
        self.assertFalse(event.handled)


if __name__ == "__main__":
    unittest.main()
