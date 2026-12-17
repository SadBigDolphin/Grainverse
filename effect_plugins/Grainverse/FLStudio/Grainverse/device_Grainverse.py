#name=Grainverse
"""Grainverse VST3 MIDI controller for the FL Studio mixer."""
import math

import mixer
import plugins


# Set to a zero-based slot to distinguish instances on the same insert.
SLOT = None
CC_MAP = {20: "x", 21: "y", 22: "mix", 23: "freeze", 24: "size",
          25: "density", 26: "position", 27: "spray", 28: "pitch",
          29: "feedback", 30: "depth", 31: "motion"}

# Host name, physical min, max, skew and step. Checked against parameters.json.
PARAMETERS = {
    "x": ("Macro X", 0, 1, 1, 0.001),
    "y": ("Macro Y", 0, 1, 1, 0.001),
    "mix": ("Dry Wet", 0, 100, 1, 0.1),
    "freeze": ("Freeze", 0, 1, 1, 1),
    "motion": ("Motion", 0, 5, 1, 1),
    "cycle": ("Motion Cycle", 0, 5, 1, 1),
    "depth": ("Motion Depth", 0, 100, 1, 0.1),
    "backwards": ("Motion Reverse", 0, 1, 1, 1),
    "sync": ("Grain Sync", 0, 7, 1, 1),
    "scale": ("Pitch Scale", 0, 5, 1, 1),
    "size": ("Grain Size", 5, 500, 0.5, 0.1),
    "density": ("Density", 1, 120, 0.55, 0.1),
    "position": ("Position", 0, 4000, 0.42, 1),
    "spray": ("Spray", 0, 100, 1, 0.1),
    "pitch": ("Pitch", -24, 24, 1, 0.01),
    "jitter": ("Pitch Random", 0, 24, 0.4, 0.01),
    "reverse": ("Reverse", 0, 100, 1, 0.1),
    "width": ("Stereo Spread", 0, 100, 1, 0.1),
    "shape": ("Shape", 0, 100, 1, 0.1),
    "feedback": ("Feedback", 0, 95, 1, 0.1),
    "lowCut": ("Low Cut", 20, 4000, 0.3, 1),
    "highCut": ("High Cut", 200, 20000, 0.45, 1),
    "x_size": ("X Grain Size", -100, 100, 1, 0.1),
    "x_density": ("X Density", -100, 100, 1, 0.1),
    "x_position": ("X Position", -100, 100, 1, 0.1),
    "x_spray": ("X Spray", -100, 100, 1, 0.1),
    "x_pitch": ("X Pitch", -100, 100, 1, 0.1),
    "x_jitter": ("X Pitch Random", -100, 100, 1, 0.1),
    "x_reverse": ("X Reverse", -100, 100, 1, 0.1),
    "x_width": ("X Stereo Spread", -100, 100, 1, 0.1),
    "x_shape": ("X Shape", -100, 100, 1, 0.1),
    "x_feedback": ("X Feedback", -100, 100, 1, 0.1),
    "x_lowCut": ("X Low Cut", -100, 100, 1, 0.1),
    "x_highCut": ("X High Cut", -100, 100, 1, 0.1),
    "y_size": ("Y Grain Size", -100, 100, 1, 0.1),
    "y_density": ("Y Density", -100, 100, 1, 0.1),
    "y_position": ("Y Position", -100, 100, 1, 0.1),
    "y_spray": ("Y Spray", -100, 100, 1, 0.1),
    "y_pitch": ("Y Pitch", -100, 100, 1, 0.1),
    "y_jitter": ("Y Pitch Random", -100, 100, 1, 0.1),
    "y_reverse": ("Y Reverse", -100, 100, 1, 0.1),
    "y_width": ("Y Stereo Spread", -100, 100, 1, 0.1),
    "y_shape": ("Y Shape", -100, 100, 1, 0.1),
    "y_feedback": ("Y Feedback", -100, 100, 1, 0.1),
    "y_lowCut": ("Y Low Cut", -100, 100, 1, 0.1),
    "y_highCut": ("Y High Cut", -100, 100, 1, 0.1),
    "bypass": ("Bypass", 0, 1, 1, 1),
}


def _is_grainverse(track, slot):
    if not plugins.isValid(track, slot):
        return False
    name = plugins.getPluginName(track, slot).strip().lower()
    return name in ("grainverse", "grainverse (vst3)", "grainverse [vst3]", "grainverse.vst3")


def _resolve(ids, track, slot):
    if any(key not in PARAMETERS for key in ids):
        return None
    if track is None:
        track = mixer.trackNumber()
    if not isinstance(track, int) or track < 0:
        return None
    if slot is None:
        slot = SLOT
    if slot is None:
        matches = [i for i in range(10) if _is_grainverse(track, i)]
        if len(matches) != 1:
            return None
        slot = matches[0]
    elif not isinstance(slot, int) or not 0 <= slot < 10 or not _is_grainverse(track, slot):
        return None

    # Hosts can add or reorder parameters. Never reuse a stale index.
    names = [plugins.getParamName(i, track, slot).strip()
             for i in range(plugins.getParamCount(track, slot))]
    targets = []
    for key in ids:
        name = PARAMETERS[key][0]
        if names.count(name) != 1:
            return None
        targets.append((names.index(name), track, slot))
    return targets


def _finite(value):
    return isinstance(value, (int, float)) and math.isfinite(value)


def _normalize(key, value):
    _, lo, hi, skew, step = PARAMETERS[key]
    value = max(lo, min(hi, value))
    if step:
        value = min(hi, lo + math.floor((value - lo) / step + .5) * step)
    return ((value - lo) / (hi - lo)) ** skew


def set_normalized(parameter, value, track=None, slot=None):
    if not _finite(value):
        return False
    targets = _resolve([parameter], track, slot)
    if not targets:
        return False
    _, lo, hi, skew, step = PARAMETERS[parameter]
    value = min(1., max(0., float(value)))
    if step == 1 and skew == 1:
        value = _normalize(parameter, lo + (hi - lo) * value)
    plugins.setParamValue(value, *targets[0])
    return True


def set_value(parameter, value, track=None, slot=None):
    """Write a physical value, or a zero-based index for choices."""
    if parameter not in PARAMETERS or not _finite(value):
        return False
    return set_normalized(parameter, _normalize(parameter, value), track, slot)


def set_xy(x, y, track=None, slot=None):
    """Validate both axes and the instance before writing either axis."""
    if not _finite(x) or not _finite(y):
        return False
    targets = _resolve(["x", "y"], track, slot)
    if not targets:
        return False
    for target, value in zip(targets, (x, y)):
        plugins.setParamValue(min(1., max(0., float(value))), *target)
    return True


def get_normalized(parameter, track=None, slot=None):
    targets = _resolve([parameter], track, slot)
    if not targets:
        return None
    value = plugins.getParamValue(*targets[0])
    return min(1., max(0., value)) if _finite(value) else None


def OnControlChange(event):
    key = CC_MAP.get(event.data1)
    if key and set_normalized(key, event.data2 / 127.):
        event.handled = True
