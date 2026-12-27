// SPDX-License-Identifier: Apache-2.0
// Copyright MidiSurface contributors
//
// Bitwig Studio controller script for MidiSurface's built-in "Live Set" template.
// The CC map is derived from modules/application/src/LiveSetTemplate.cpp (kChannel = 2).
loadAPI(18);

host.defineController("MidiSurface", "MidiSurface Live Set", "1.0",
    "5b0d2c1e-8f43-4a7e-9a52-3c6e1d7b9f04", "MidiSurface");
host.defineMidiPorts(1, 1);
// MidiSurface's virtual source and destination are both named "MidiSurface" (Router::openVirtualPorts).
host.addDeviceNameBasedDiscoveryPair(["MidiSurface"], ["MidiSurface"]);

// ---- THE CC MAP: the one place to edit ------------------------------------------------------
// Template channel 2 is 1-based (MIDI_SPEC.md: wire nibble = channel - 1), so the wire status is 0xB1.
const CHANNEL = 2;
const CC = {
    play: 14, stop: 15, rec: 16, overdub: 17, loop: 18, metronome: 19, tap: 20, tempoDown: 21, tempoUp: 22,
    macro: 23,                                  // 23..30, remote controls 1..8 of the selected device
    filterX: 31, filterY: 32,                   // user controls
    fx: 33,                                     // 33..36 (Reverb, Delay, Repeat, Filter), user controls
    returnA: 37, returnB: 38, cue: 39, master: 40, // cue is a user control
    crossfader: 41,
    volume: 42, pan: 50, sendA: 70, sendB: 78, mute: 86, solo: 94, arm: 102, // 8 tracks each
};
// User controls, in this order: Bitwig shows them as "MidiSurface User 1..7" (right-click -> Learn).
const USER = [["FX Reverb", CC.fx], ["FX Delay", CC.fx + 1], ["FX Repeat", CC.fx + 2], ["FX Filter", CC.fx + 3],
    ["Filter X", CC.filterX], ["Filter Y", CC.filterY], ["Cue", CC.cue]];
// ---------------------------------------------------------------------------------------------

const STATUS = 0xB0 | (CHANNEL - 1);
const handlers = {};   // cc -> function(value 0..127)
const lastSent = {};   // cc -> last value exchanged, to suppress feedback echoes

function send(cc, v) {
    if (lastSent[cc] === v) return;
    lastSent[cc] = v;
    host.getMidiOutPort(0).sendMidi(STATUS, cc, v);
}
// Bind one CC. `param` is a ranged value (linear 0..127 <-> 0..1) or, with `bool`, a boolean value.
function bindRanged(cc, param, centre) {
    handlers[cc] = v => { lastSent[cc] = v; param.value().set(centre && v === 64 ? 0.5 : v / 127); };
    param.value().addValueObserver(128, v => send(cc, v));
}
function bindBool(cc, value) {
    handlers[cc] = v => { lastSent[cc] = v; value.set(v > 0); };
    value.addValueObserver(on => send(cc, on ? 127 : 0));
}
// A momentary button: acts on press only. Optional boolean `state` drives its light.
function bindPress(cc, action, state) {
    handlers[cc] = v => { if (v > 0) action(); };
    if (state) state.addValueObserver(on => send(cc, on ? 127 : 0));
}

function init() {
    const transport = host.createTransport();
    bindPress(CC.play, () => transport.playAction().invoke(), transport.isPlaying());
    bindPress(CC.stop, () => transport.stopAction().invoke());
    bindPress(CC.rec, () => transport.recordAction().invoke(), transport.isArrangerRecordEnabled());
    bindBool(CC.overdub, transport.isClipLauncherOverdubEnabled());
    bindBool(CC.loop, transport.isArrangerLoopEnabled());
    bindBool(CC.metronome, transport.isMetronomeEnabled());
    bindPress(CC.tap, () => transport.tapTempoAction().invoke());
    bindPress(CC.tempoDown, () => transport.increaseTempo(-1, 647)); // tempo range 20..666 BPM
    bindPress(CC.tempoUp, () => transport.increaseTempo(1, 647));
    bindRanged(CC.crossfader, transport.crossfade());

    // Macros 1-8: remote controls (page of 8) of the selected device.
    const page = host.createCursorTrack(0, 0).createCursorDevice().createCursorRemoteControlsPage(8);
    for (let i = 0; i < 8; i++) {
        const p = page.getParameter(i);
        p.setIndication(true);
        bindRanged(CC.macro + i, p);
    }

    // Tracks page: the first 8 tracks (no bank scrolling).
    const tracks = host.createTrackBank(8, 2, 0);
    for (let i = 0; i < 8; i++) {
        const t = tracks.getItemAt(i);
        bindRanged(CC.volume + i, t.volume());
        bindRanged(CC.pan + i, t.pan(), true);
        bindRanged(CC.sendA + i, t.sendBank().getItemAt(0));
        bindRanged(CC.sendB + i, t.sendBank().getItemAt(1));
        bindBool(CC.mute + i, t.mute());
        bindBool(CC.solo + i, t.solo());
        bindBool(CC.arm + i, t.arm());
    }
    const fxTracks = host.createEffectTrackBank(2, 0, 0);
    bindRanged(CC.returnA, fxTracks.getItemAt(0).volume());
    bindRanged(CC.returnB, fxTracks.getItemAt(1).volume());
    bindRanged(CC.master, host.createMasterTrack(0).volume());

    // FX buttons, Filter XY, Cue: user controls, mapped by the owner in Bitwig.
    const user = host.createUserControls(USER.length);
    USER.forEach(([name, cc], i) => {
        const c = user.getControl(i);
        c.setLabel(name);
        bindRanged(cc, c);
    });

    // Play page: notes, pitch bend, mod wheel of the template's channel only (CC 1; the script's CCs stay out).
    const ch = (CHANNEL - 1).toString(16);
    host.getMidiInPort(0).createNoteInput("MidiSurface Play",
        "8" + ch + "????", "9" + ch + "????", "E" + ch + "????", "B" + ch + "01??");
    host.getMidiInPort(0).setMidiCallback(onMidi);
}

function onMidi(status, d1, d2) {
    if (status === STATUS && handlers[d1]) handlers[d1](d2);
}

function flush() {}
function exit() {}
