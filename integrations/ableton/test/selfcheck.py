# Run: python3 integrations/ableton/test/selfcheck.py
# 1) py_compile every script file, 2) run create_instance against a stub _Framework (Live is not
# installed here) and check the CC table against LiveSetTemplate.cpp, 3) check state echo.
import contextlib, os, py_compile, sys, types
from unittest.mock import MagicMock

here = os.path.dirname(os.path.abspath(__file__))
root = os.path.join(here, "..", "MidiSurfaceLiveSet")
for f in os.listdir(root):
    if f.endswith(".py"):
        py_compile.compile(os.path.join(root, f), doraise=True)

class ControlSurface:
    def __init__(self, c): self.sent, self._song = [], MagicMock()
    @contextlib.contextmanager
    def component_guard(self): yield
    def song(self): return self._song
    def set_device_component(self, d): pass
    def update_display(self): pass
    def schedule_message(self, n, f): f()
    def _send_midi(self, m): self.sent.append(m)

made = []
listeners = []
def element(*a):
    made.append(a); m = MagicMock()
    m.add_value_listener.side_effect = lambda f, cc=a[-1]: listeners.append((cc, f))
    return m
for mod, attrs in {"ControlSurface": {"ControlSurface": ControlSurface},
                   "ButtonElement": {"ButtonElement": element},
                   "SliderElement": {"SliderElement": element},
                   "InputControlElement": {"MIDI_CC_TYPE": "cc"},
                   "MixerComponent": {"MixerComponent": lambda *a, **k: MagicMock()},
                   "DeviceComponent": {"DeviceComponent": type("DeviceComponent", (MagicMock,), {"_update_device_bank_nav_buttons": lambda self: self.lit()})}}.items():
    m = types.ModuleType("_Framework." + mod); m.__dict__.update(attrs)
    sys.modules["_Framework." + mod] = m
sys.modules["_Framework"] = types.ModuleType("_Framework")
sys.path.insert(0, os.path.join(here, ".."))
import MidiSurfaceLiveSet as pkg

inst = pkg.create_instance(object())
# Literal list derived from LiveSetTemplate.cpp: transport 14+i, macros 23+i, navigate/undo/redo/
# stop clips 31-39, crossfader 41, selected track 58-61, scenes 110-117, tracks 42/50/70/78/86/94/102 + i.
want = set(range(14, 42)) - {40} | set(range(58, 62)) | set(range(110, 118)) | {b + i for b in (42, 50, 70, 78, 86, 94, 102) for i in range(8)}
got = {a[-1] for a in made}
assert all(a[-2] == 1 for a in made), "channel must be 0-based 1 (wire 0xB1)"
assert got == want, (sorted(got ^ want))
assert not got & {40, 1}
# actions: each new button acts on press only
s = inst._song
s.view.selected_track = tr = [MagicMock() for _ in range(3)][1]
s.visible_tracks = [MagicMock(), tr, MagicMock()]
def press(cc, v=127):
    for a in listeners:
        if a[0] == cc: a[1](v)
m = s.master_track = MagicMock(); s.return_tracks = [r := MagicMock()]
for want_next in (s.visible_tracks[2], r, m, m):   # steps on through returns to master, then stops
    press(32); press(32, 0); assert s.view.selected_track is want_next
for _ in range(3): press(31); press(31, 0)
assert s.view.selected_track is s.visible_tracks[1]
d = [MagicMock(), MagicMock()]; tr.devices = d; tr.view.selected_device = d[0]
press(34); s.view.select_device.assert_called_with(d[1])
for v in range(1, 128): press(37, v)   # a fader-like sweep fires once
press(37, 0); s.undo.assert_called_once()
press(37); press(37, 0); assert s.undo.call_count == 2

s.can_redo = False; press(38); s.redo.assert_not_called()
press(39); s.stop_all_clips.assert_called_once()
s.scenes = [MagicMock() for _ in range(3)]
press(111); s.scenes[1].fire.assert_called_once(); press(117)   # scene 8 does not exist: ignored
# Page < / > never get a light: the device component's bank-button update is a no-op
dc = sys.modules["MidiSurfaceLiveSet.MidiSurfaceLiveSet"]._DeviceComponent(); dc._update_device_bank_nav_buttons(); dc.lit.assert_not_called()
# state echo: mute 1 on -> CC 86 = 127 sent on 0xB1
t = MagicMock(); t.mute = True; inst._song.visible_tracks = [t]
inst.update_display()
assert (0xB1, 86, 127) in inst.sent and (0xB1, 87, 0) in inst.sent
inst._song.record_mode = True; inst._cache.clear(); inst.update_display()
assert (0xB1, 16, 127) in inst.sent  # Rec echoes record_mode
rec = [c for c in made if c[-1] == 16][0]; assert rec[0] is False, "Rec is a non-momentary button"
print("selfcheck OK: %d elements, %d CCs, echo OK" % (len(made), len(got)))
