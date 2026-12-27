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
    trackPrev: 31, trackNext: 32, devicePrev: 33, deviceNext: 34, pagePrev: 35, pageNext: 36,
    undo: 37, redo: 38, stopClips: 39,
    crossfader: 41,
    selVolume: 58, selPan: 59, selSendA: 60, selSendB: 61, scene: 110, // scene 110..117 = scenes 1..8
    volume: 42, pan: 50, sendA: 70, sendB: 78, mute: 86, solo: 94, arm: 102, // 8 tracks each
};
// ---------------------------------------------------------------------------------------------

const STATUS = 0xB0 | (CHANNEL - 1);
const handlers = {};   // cc -> function(value 0..127)
const lastSent = {};   // cc -> last value exchanged, to suppress feedback echoes

function send(cc, v) {
    if (lastSent[cc] === v) return;
    lastSent[cc] = v;
    host.getMidiOutPort(0).sendMidi(STATUS, cc, v);
}
// Bind one CC. `param` is a ranged value (linear 0..127 <-> 0..1).
function bindRanged(cc, param, centre) {
    handlers[cc] = v => { lastSent[cc] = v; param.value().set(centre && v === 64 ? 0.5 : v / 127); };
    param.value().addValueObserver(128, v => send(cc, v));
}
// With `exists` (the track's existence), a strip without a track stays at 0.
function bindBool(cc, value, exists) {
    let here = true;
    handlers[cc] = v => {
        if (here) { lastSent[cc] = v; value.set(v > 0); } else { lastSent[cc] = undefined; send(cc, 0); }
    };
    value.addValueObserver(on => send(cc, here && on ? 127 : 0));
    if (exists) exists.addValueObserver(on => { here = on; send(cc, on && value.get() ? 127 : 0); });
}
// A momentary button: acts on the 0 -> >0 edge only (a fader-like sweep of an older project fires once).
// ponytail: no light on momentary buttons (feedback is dropped while touched and would swallow the next press, MIDI_SPEC 9.1).
function bindPress(cc, action) {
    let down = false;
    handlers[cc] = v => { if (v > 0 && !down) action(); down = v > 0; };
}

// Ableton Live's Volume fader: the dB a 7-bit CC value 0..127 shows, with CC = v * 127 and v the
// device parameter value 0..1 (v >= 0.4 is linear, dB = (v - 0.85) * 40; below it the curve bends).
// Data: github.com/2slabs/gain-stage, references/live-fader-curve.tsv (MIT licence, measured
// in Live 12.4 beta), sampled at v = CC / 127; see docs/LICENSING.md. The CC -> v step is an
// inference (FAST_TRACK.md debts). Index 0 is -inf.
//
// MIT License
//
// Copyright (c) 2026 2SLABS, LLC
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
// (Copied from kLiveVolumeDb in LiveVolumeCurve.h: CC 0..127 -> dB.)
const LIVE_VOLUME_DB = [
    -Infinity,
    -67.05, -64.53, -62.40, -60.61, -59.15, -57.67, -56.23, -54.84, -53.48, -52.12,
    -50.77, -49.46, -48.20, -46.96, -45.71, -44.50, -43.32, -42.17, -41.05, -39.93,
    -38.85, -37.79, -36.77, -35.76, -34.77, -33.81, -32.88, -31.98, -31.10, -30.23,
    -29.40, -28.59, -27.81, -27.05, -26.31, -25.61, -24.92, -24.26, -23.63, -23.01,
    -22.43, -21.87, -21.33, -20.82, -20.34, -19.87, -19.44, -19.02, -18.64, -18.27,
    -17.94, -17.62, -17.31, -16.99, -16.68, -16.36, -16.05, -15.73, -15.42, -15.10,
    -14.79, -14.47, -14.16, -13.84, -13.53, -13.21, -12.90, -12.58, -12.27, -11.95,
    -11.64, -11.32, -11.01, -10.69, -10.38, -10.06, -9.75, -9.43, -9.12, -8.80,
    -8.49, -8.17, -7.86, -7.54, -7.23, -6.91, -6.60, -6.28, -5.97, -5.65,
    -5.34, -5.02, -4.71, -4.39, -4.08, -3.76, -3.45, -3.13, -2.82, -2.50,
    -2.19, -1.87, -1.56, -1.24, -0.93, -0.61, -0.30, 0.02, 0.33, 0.65,
    0.96, 1.28, 1.59, 1.91, 2.22, 2.54, 2.85, 3.17, 3.48, 3.80,
    4.11, 4.43, 4.74, 5.06, 5.37, 5.69, 6.00,
];
// ponytail: Bitwig volume amplitude is assumed to be 2*v^3 (v normalised 0..1), fitted to ONE owner
// measurement (CC 108 = 0 dB showed +1.8 dB with a linear map). Upgrade: measure more points.
function ccToVolume(cc) {
    if (cc <= 0) return 0;
    return Math.min(1, Math.cbrt(Math.pow(10, LIVE_VOLUME_DB[cc] / 20) / 2));
}
function volumeToCc(v) {
    if (v <= 0) return 0;
    const db = 20 * Math.log10(2 * v * v * v);
    let best = 0;
    for (let i = 1; i < 128; i++) if (Math.abs(LIVE_VOLUME_DB[i] - db) < Math.abs(LIVE_VOLUME_DB[best] - db)) best = i;
    return best;
}
// Volume faders and knobs follow Live's dB curve instead of a linear map.
function bindVolume(cc, param) {
    handlers[cc] = v => { lastSent[cc] = v; param.value().set(ccToVolume(v)); };
    param.value().addValueObserver(16384, n => send(cc, volumeToCc(n / 16383)));
}

function init() {
    const transport = host.createTransport();
    bindPress(CC.play, () => transport.play());
    bindPress(CC.stop, () => transport.stop());
    bindBool(CC.rec, transport.isArrangerRecordEnabled());
    bindBool(CC.overdub, transport.isClipLauncherOverdubEnabled());
    bindBool(CC.loop, transport.isArrangerLoopEnabled());
    bindBool(CC.metronome, transport.isMetronomeEnabled());
    bindPress(CC.tap, () => transport.tapTempo());
    // ponytail: -1 via increaseTempo(-1, 647) is outside the documented [0..range-1]; tempo().incRaw(-1) if it misbehaves.
    bindPress(CC.tempoDown, () => transport.increaseTempo(-1, 647)); // tempo range 20..666 BPM
    bindPress(CC.tempoUp, () => transport.increaseTempo(1, 647));
    // ponytail: linear, no centre snap (the template's reset sends CC 64 = 0.504); snap like pan if it matters.
    bindRanged(CC.crossfader, transport.crossfade());

    // Macros 1-8: remote controls (page of 8) of the selected device.
    const cursor = host.createCursorTrack(2, 0);
    const device = cursor.createCursorDevice();
    const page = device.createCursorRemoteControlsPage(8);
    for (let i = 0; i < 8; i++) {
        const p = page.getParameter(i);
        p.setIndication(true);
        bindRanged(CC.macro + i, p);
    }

    // Perform page: navigation, undo/redo, scenes, stop clips, the selected (cursor) track.
    // ponytail: no light on any of these momentary buttons (MIDI_SPEC 9.1).
    const app = host.createApplication();
    // Tracks page: the first 8 tracks (no bank scrolling); 8 scenes for the Launch buttons.
    const tracks = host.createMainTrackBank(8, 2, 8);
    const scenes = tracks.sceneBank();
    const root = host.getProject().getRootTrackGroup();   // stop() on it stops every track
    bindPress(CC.trackPrev, () => cursor.selectPrevious());
    bindPress(CC.trackNext, () => cursor.selectNext());
    bindPress(CC.devicePrev, () => device.selectPrevious());
    bindPress(CC.deviceNext, () => device.selectNext());
    bindPress(CC.pagePrev, () => page.selectPreviousPage(false));
    bindPress(CC.pageNext, () => page.selectNextPage(false));
    bindPress(CC.undo, () => app.undo());
    bindPress(CC.redo, () => app.redo());
    // ponytail: root track group stop() = stop all clips (as Bitwig's own Maschine JAM script); owner check in Bitwig.
    bindPress(CC.stopClips, () => root.stop());
    for (let i = 0; i < 8; i++) bindPress(CC.scene + i, () => scenes.launchScene(i));
    bindVolume(CC.selVolume, cursor.volume());
    bindRanged(CC.selPan, cursor.pan(), true);
    bindRanged(CC.selSendA, cursor.sendBank().getItemAt(0));
    bindRanged(CC.selSendB, cursor.sendBank().getItemAt(1));
    for (let i = 0; i < 8; i++) {
        const t = tracks.getItemAt(i);
        bindVolume(CC.volume + i, t.volume());
        bindRanged(CC.pan + i, t.pan(), true);
        bindRanged(CC.sendA + i, t.sendBank().getItemAt(0));
        bindRanged(CC.sendB + i, t.sendBank().getItemAt(1));
        bindBool(CC.mute + i, t.mute(), t.exists());
        bindBool(CC.solo + i, t.solo(), t.exists());
        bindBool(CC.arm + i, t.arm(), t.exists());
    }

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
