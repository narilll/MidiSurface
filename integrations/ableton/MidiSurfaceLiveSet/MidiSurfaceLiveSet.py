# Ableton Live MIDI Remote Script for MidiSurface's built-in "Live Set" template.
# Source of truth: modules/application/src/LiveSetTemplate.cpp (kChannel = 2 -> wire status 0xB1).
# UNVERIFIED against a running Live (none was available); see README.md.
from _Framework.ButtonElement import ButtonElement
from _Framework.ControlSurface import ControlSurface
from _Framework.DeviceComponent import DeviceComponent
from _Framework.InputControlElement import MIDI_CC_TYPE
from _Framework.MixerComponent import MixerComponent
from _Framework.SliderElement import SliderElement

CH = 1                      # 0-based channel 2 (MIDI_SPEC: wire nibble = channel - 1)
STATUS_CC = 0xB0 | CH
# --- the CC map, one place to edit (LiveSetTemplate.cpp lines in brackets) ---------------------
PLAY, STOP, REC, OVERDUB, LOOP, METRONOME, TAP, TEMPO_DN, TEMPO_UP = range(14, 23)  # [perform]
MACROS = range(23, 31)      # Macro 1-8
TRACK_PREV, TRACK_NEXT, DEVICE_PREV, DEVICE_NEXT, PAGE_PREV, PAGE_NEXT = range(31, 37)
UNDO, REDO, STOP_CLIPS = 37, 38, 39
CROSSFADER = 41
SEL_VOLUME, SEL_PAN, SEL_SEND_A, SEL_SEND_B = 58, 59, 60, 61   # the selected track
SCENE = 110                                      # 110..117 = scenes 1..8
VOLUME, PAN, SEND_A, SEND_B = 42, 50, 70, 78    # + track 0..7   [tracks]
MUTE, SOLO, ARM = 86, 94, 102                    # + track 0..7, toggles: 127 = on, 0 = off
# Not claimed: CC 40 and the Play page.


class _DeviceComponent(DeviceComponent):
    def _update_device_bank_nav_buttons(self):
        pass  # Page < / > are momentary: no light (MIDI_SPEC 9.1)


class MidiSurfaceLiveSet(ControlSurface):
    def __init__(self, c_instance):
        super().__init__(c_instance)
        self._cache = {}
        self._down = {}         # cc -> held; a press acts only on the 0 -> >0 edge
        with self.component_guard():
            slider = lambda cc: SliderElement(MIDI_CC_TYPE, CH, cc)
            button = lambda cc, momentary=True: ButtonElement(momentary, MIDI_CC_TYPE, CH, cc)

            # Momentary buttons never get light feedback: a lit 127 would make MidiSurface's
            # duplicate filter swallow the next press (MIDI_SPEC 9.1). Value listeners only.
            s = self.song()
            actions = {PLAY: s.start_playing, STOP: s.stop_playing, TAP: s.tap_tempo,
                       TEMPO_DN: self._tempo(-1.0), TEMPO_UP: self._tempo(1.0),
                       TRACK_PREV: lambda: self._step_track(-1), TRACK_NEXT: lambda: self._step_track(1),
                       DEVICE_PREV: lambda: self._step_device(-1), DEVICE_NEXT: lambda: self._step_device(1),
                       UNDO: lambda: s.can_undo and s.undo(), REDO: lambda: s.can_redo and s.redo(),
                       STOP_CLIPS: s.stop_all_clips}
            for i in range(8):
                actions[SCENE + i] = lambda i=i: i < len(s.scenes) and s.scenes[i].fire()
            for cc, act in actions.items():
                button(cc).add_value_listener(lambda v, f=act, cc=cc: self._press(cc, v, f))

            mixer = MixerComponent(8, 2)
            for i in range(8):
                strip = mixer.channel_strip(i)
                strip.set_volume_control(slider(VOLUME + i))
                strip.set_pan_control(slider(PAN + i))
                strip.set_send_controls((slider(SEND_A + i), slider(SEND_B + i)))
            mixer.set_crossfader_control(slider(CROSSFADER))
            sel = mixer.selected_strip()                       # follows the selected track
            sel.set_volume_control(slider(SEL_VOLUME))
            sel.set_pan_control(slider(SEL_PAN))
            sel.set_send_controls((slider(SEL_SEND_A), slider(SEL_SEND_B)))

            device = _DeviceComponent(device_selection_follows_track_selection=True)
            device.set_parameter_controls(tuple(slider(cc) for cc in MACROS))
            device.set_bank_nav_buttons(button(PAGE_PREV), button(PAGE_NEXT))  # Page < / >
            self.set_device_component(device)

            # The template's toggles send 127 / 0 as *state*, so the framework's press-toggles
            # would desync: set the state directly, and echo it back from update_display().
            self._states = {REC: (lambda: s.record_mode, lambda v: setattr(s, "record_mode", v)),  # arrangement
                            OVERDUB: (lambda: s.overdub, lambda v: setattr(s, "overdub", v)),
                            LOOP: (lambda: s.loop, lambda v: setattr(s, "loop", v)),
                            METRONOME: (lambda: s.metronome, lambda v: setattr(s, "metronome", v))}
            for i in range(8):
                for base, attr in ((MUTE, "mute"), (SOLO, "solo"), (ARM, "arm")):
                    self._states[base + i] = (self._track_get(i, attr), self._track_set(i, attr))
            for cc, (_, setter) in self._states.items():
                button(cc, False).add_value_listener(lambda v, f=setter, cc=cc: self._set(f, v, cc))

    def _set(self, setter, value, cc):
        setter(value > 0)
        self._cache.pop(cc, None)
        # again ~300 ms later: a poll during the press is dropped by MidiSurface's echo filter
        self.schedule_message(3, lambda: self._cache.pop(cc, None))

    def _tempo(self, delta):
        return lambda: setattr(self.song(), "tempo",
                               min(999.0, max(20.0, self.song().tempo + delta)))

    def _press(self, cc, v, f):
        # edge only: a fader-like sweep from an older project's page (CC 1..127) fires once
        if v > 0 and not self._down.get(cc):
            f()
        self._down[cc] = v > 0

    def _step_track(self, d):
        s = self.song()  # like the framework: visible tracks, returns, master
        view, tracks = s.view, list(s.visible_tracks) + list(s.return_tracks) + [s.master_track]
        if view.selected_track in tracks:
            i = tracks.index(view.selected_track) + d
            if 0 <= i < len(tracks):
                view.selected_track = tracks[i]

    def _step_device(self, d):
        track = self.song().view.selected_track
        devices = list(track.devices)
        cur = track.view.selected_device
        i = (devices.index(cur) + d) if cur in devices else (0 if d > 0 else len(devices) - 1)
        if 0 <= i < len(devices):
            self.song().view.select_device(devices[i])

    def _track_get(self, i, attr):
        def get():
            tracks = self.song().visible_tracks
            return (i < len(tracks) and (attr != "arm" or tracks[i].can_be_armed)
                    and bool(getattr(tracks[i], attr)))
        return get

    def _track_set(self, i, attr):
        def put(on):
            tracks = self.song().visible_tracks
            if i < len(tracks) and (attr != "arm" or tracks[i].can_be_armed):
                setattr(tracks[i], attr, on)
        return put

    def refresh_state(self):
        self._cache.clear()
        super().refresh_state()

    def update_display(self):  # ~every 100 ms: echo state buttons that changed in Live
        super().update_display()
        for cc, (getter, _) in self._states.items():
            on = 127 if getter() else 0
            if self._cache.get(cc) != on:
                self._cache[cc] = on
                self._send_midi((STATUS_CC, cc, on))
