"""Exercise the FL device script with a JUCE host, emulating only the FL API."""
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
from types import SimpleNamespace
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT.parents[1] / "build/effect_plugins/Grainverse"
EXE = BUILD / "GrainverseHost_artefacts/Release/GrainverseHost.exe"
VST = BUILD / "Grainverse_artefacts/Release/VST3/Grainverse.vst3"


def run(host):
    name = host.stdout.readline().strip()
    count = int(host.stdout.readline())
    names = [host.stdout.readline().strip() for _ in range(count)]

    def send(command, track, slot):
        assert (track, slot) == (5, 8)
        print(command, file=host.stdin, flush=True)
        return float(host.stdout.readline())

    api = SimpleNamespace(
        isValid=lambda t, s: (t, s) == (5, 8),
        getPluginName=lambda t, s: name,
        getParamCount=lambda t, s: count,
        getParamName=lambda i, t, s: names[i],
        setParamValue=lambda v, i, t, s: send(f"w {i} {v}", t, s),
        getParamValue=lambda i, t, s: send(f"r {i}", t, s))
    spec = importlib.util.spec_from_file_location(
        "controller", ROOT / "FLStudio/Grainverse/device_Grainverse.py")
    script = importlib.util.module_from_spec(spec)
    with patch.dict(sys.modules, plugins=api, mixer=SimpleNamespace(trackNumber=lambda: 5)):
        spec.loader.exec_module(script)
    assert script.set_xy(.321, .979)
    assert abs(script.get_normalized("x") - .321) < .0001
    assert abs(script.get_normalized("y") - .979) < .0001
    for item in json.loads((ROOT / "parameters.json").read_text(encoding="utf8"))["parameters"]:
        key = item["id"]
        for v in (0, 1):
            assert script.set_normalized(key, v), key
            assert abs(script.get_normalized(key) - v) < .0001, key
        assert script.set_value(key, item["default"]), key
        expected = script._normalize(key, item["default"])
        assert abs(script.get_normalized(key) - expected) < .0001, key
    print(f"{name} Python/VST3 round trips passed for {count} parameters")


if __name__ == "__main__":
    with subprocess.Popen([EXE, VST, "--bridge"], stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE, text=True) as process:
        run(process)
        process.stdin.close()
        assert process.wait(timeout=10) == 0
