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
def element(*a): made.append(a); return MagicMock()
for mod, attrs in {"ControlSurface": {"ControlSurface": ControlSurface},
                   "ButtonElement": {"ButtonElement": element},
                   "SliderElement": {"SliderElement": element},
                   "InputControlElement": {"MIDI_CC_TYPE": "cc"},
                   "MixerComponent": {"MixerComponent": lambda *a, **k: MagicMock()},
                   "DeviceComponent": {"DeviceComponent": lambda *a, **k: MagicMock()}}.items():
    m = types.ModuleType("_Framework." + mod); m.__dict__.update(attrs)
    sys.modules["_Framework." + mod] = m
sys.modules["_Framework"] = types.ModuleType("_Framework")
sys.path.insert(0, os.path.join(here, ".."))
import MidiSurfaceLiveSet as pkg

inst = pkg.create_instance(object())
# Literal list derived from LiveSetTemplate.cpp: transport 14+i (l.~140), macros 23+i, returns/
# master 37+i, crossfader 41, tracks 42/50/70/78/86/94/102 + i. FX 33-36 and XY 31/32 unclaimed.
want = set(range(14, 31)) | set(range(37, 42)) | {b + i for b in (42, 50, 70, 78, 86, 94, 102) for i in range(8)}
got = {a[-1] for a in made}
assert all(a[-2] == 1 for a in made), "channel must be 0-based 1 (wire 0xB1)"
assert got == want, (sorted(got ^ want))
assert not got & {31, 32, 33, 34, 35, 36, 1}
# state echo: mute 1 on -> CC 86 = 127 sent on 0xB1
t = MagicMock(); t.mute = True; inst._song.visible_tracks = [t]
inst.update_display()
assert (0xB1, 86, 127) in inst.sent and (0xB1, 87, 0) in inst.sent
inst._song.record_mode = True; inst._cache.clear(); inst.update_display()
assert (0xB1, 16, 127) in inst.sent  # Rec echoes record_mode
rec = [c for c in made if c[-1] == 16][0]; assert rec[0] is False, "Rec is a non-momentary button"
print("selfcheck OK: %d elements, %d CCs, echo OK" % (len(made), len(got)))
