# Copyright MidiSurface contributors. Licensed under the Apache License, Version 2.0.
# Ableton Live MIDI Remote Script for MidiSurface's built-in "Live Set" template.
# Source of truth: modules/application/src/LiveSetTemplate.cpp (kChannel = 2 -> wire status 0xB1).
# UNVERIFIED against a running Live (none was available); see README.md.
from _Framework.ButtonElement import ButtonElement
from _Framework.ControlSurface import ControlSurface
from _Framework.DeviceComponent import DeviceComponent
from _Framework.InputControlElement import MIDI_CC_TYPE
from _Framework.MixerComponent import MixerComponent
from _Framework.SliderElement import SliderElement
from _Framework.TransportComponent import TransportComponent

CH = 1                      # 0-based channel 2 (MIDI_SPEC: wire nibble = channel - 1)
STATUS_CC = 0xB0 | CH
# --- the CC map, one place to edit (LiveSetTemplate.cpp lines in brackets) ---------------------
PLAY, STOP, REC, OVERDUB, LOOP, METRONOME, TAP, TEMPO_DN, TEMPO_UP = range(14, 23)  # [perform]
MACROS = range(23, 31)      # Macro 1-8
RETURN_A, RETURN_B, CUE, MASTER = 37, 38, 39, 40
CROSSFADER = 41
VOLUME, PAN, SEND_A, SEND_B = 42, 50, 70, 78    # + track 0..7   [tracks]
MUTE, SOLO, ARM = 86, 94, 102                    # + track 0..7, toggles: 127 = on, 0 = off
# Not claimed (map by hand with Live's MIDI Map mode): FX 33-36, Filter XY 31/32, Play page.
CLAIMED_CCS = sorted(
    set(range(14, 31)) | {37, 38, 39, 40, 41}
    | {b + i for b in (VOLUME, PAN, SEND_A, SEND_B, MUTE, SOLO, ARM) for i in range(8)})


class MidiSurfaceLiveSet(ControlSurface):
    def __init__(self, c_instance):
        super().__init__(c_instance)
        self._cache = {}
        with self.component_guard():
            slider = lambda cc: SliderElement(MIDI_CC_TYPE, CH, cc)
            button = lambda cc, momentary=True: ButtonElement(momentary, MIDI_CC_TYPE, CH, cc)

            transport = TransportComponent()
            transport.set_play_button(button(PLAY))
            transport.set_stop_button(button(STOP))
            transport.set_record_button(button(REC))          # arrangement record
            transport.set_tap_tempo_button(button(TAP))
            for cc, delta in ((TEMPO_DN, -1.0), (TEMPO_UP, 1.0)):
                button(cc).add_value_listener(self._tempo(delta))

            mixer = MixerComponent(8, 2)
            for i in range(8):
                strip = mixer.channel_strip(i)
                strip.set_volume_control(slider(VOLUME + i))
                strip.set_pan_control(slider(PAN + i))
                strip.set_send_controls((slider(SEND_A + i), slider(SEND_B + i)))
            mixer.return_strip(0).set_volume_control(slider(RETURN_A))
            mixer.return_strip(1).set_volume_control(slider(RETURN_B))
            mixer.master_strip().set_volume_control(slider(MASTER))
            mixer.set_prehear_volume_control(slider(CUE))      # Cue -> master cue volume
            mixer.set_crossfader_control(slider(CROSSFADER))

            device = DeviceComponent(device_selection_follows_track_selection=True)
            device.set_parameter_controls(tuple(slider(cc) for cc in MACROS))
            self.set_device_component(device)

            # The template's toggles send 127 / 0 as *state*, so the framework's press-toggles
            # would desync: set the state directly, and echo it back from update_display().
            s = self.song()
            self._states = {OVERDUB: (lambda: s.overdub, lambda v: setattr(s, "overdub", v)),
                            LOOP: (lambda: s.loop, lambda v: setattr(s, "loop", v)),
                            METRONOME: (lambda: s.metronome, lambda v: setattr(s, "metronome", v))}
            for i in range(8):
                for base, attr in ((MUTE, "mute"), (SOLO, "solo"), (ARM, "arm")):
                    self._states[base + i] = (self._track_get(i, attr), self._track_set(i, attr))
            for cc, (_, setter) in self._states.items():
                button(cc, False).add_value_listener(lambda v, f=setter: f(v > 0))

    def _tempo(self, delta):
        def on(value):
            if value > 0:
                self.song().tempo = min(999.0, max(20.0, self.song().tempo + delta))
        return on

    def _track_get(self, i, attr):
        def get():
            tracks = self.song().visible_tracks
            return i < len(tracks) and bool(getattr(tracks[i], attr, False))
        return get

    def _track_set(self, i, attr):
        def put(on):
            tracks = self.song().visible_tracks
            if i < len(tracks) and (attr != "arm" or tracks[i].can_be_armed):
                setattr(tracks[i], attr, on)
        return put

    def update_display(self):  # ~every 100 ms: echo state buttons that changed in Live
        super().update_display()
        for cc, (getter, _) in self._states.items():
            on = 127 if getter() else 0
            if self._cache.get(cc) != on:
                self._cache[cc] = on
                self._send_midi((STATUS_CC, cc, on))
