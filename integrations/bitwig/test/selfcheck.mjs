// Run: node integrations/bitwig/test/selfcheck.mjs
// Loads the script against a recording mock of Bitwig's `host` and checks inbound and feedback MIDI.
import assert from "node:assert/strict";
import fs from "node:fs";
import vm from "node:vm";

const calls = [], observers = {};
let midiCb, initDone = false;
const node = path => new Proxy(function () {}, {
    get: (_, prop) => node(path + "." + String(prop)),
    apply: (_, __, args) => {
        // Bitwig only allows creating objects during init(); the real host throws afterwards.
        if (initDone && /(^|\.)(create\w*|\w*Action|getItemAt|getParameter|getControl|sendBank)$/.test(path)) throw new Error(`called after init(): ${path}`);
        const plain = args.filter(a => typeof a !== "function");
        const fn = args.find(a => typeof a === "function");
        if (path.endsWith(".addValueObserver")) observers[path.slice(0, -".addValueObserver".length)] = fn;
        if (path.endsWith(".setMidiCallback")) midiCb = fn;
        const call = `${path}(${plain.join(",")})`;
        calls.push(call);
        return node(call);
    },
});
const ctx = vm.createContext({ host: node("host"), loadAPI() {} });
vm.runInContext(fs.readFileSync(new URL("../MidiSurfaceLiveSet.control.js", import.meta.url), "utf8"), ctx);
ctx.init();
initDone = true;
const has = s => assert(calls.includes(s), `missing call: ${s}`);
const obs = re => { const k = Object.keys(observers).find(k => re.test(k)); assert(k, `no observer ${re}`); return observers[k]; };
const B1 = 0xB1; // channel 2

// inbound
midiCb(B1, 42, 108);                       // track 1 volume, 0 dB
assert(calls.some(c => { const m = /getItemAt\(0\)\.volume\(\)\.value\(\)\.set\(([\d.]+)\)$/.exec(c); return m && Math.abs(m[1] - 0.7937) < 1e-3; }), "CC 108 should set v = 0.7937");
midiCb(B1, 86, 127);                       // track 1 mute
has("host.createMainTrackBank(8,2,8).getItemAt(0).mute().set(true)");
midiCb(B1, 23, 0);                         // macro 1
has("host.createCursorTrack(2,0).createCursorDevice().createCursorRemoteControlsPage(8).getParameter(0).value().set(0)");
midiCb(B1, 22, 127);                       // tempo +
has("host.createTransport().increaseTempo(1,647)");
const T = "host.createMainTrackBank(8,2,8)", C = "host.createCursorTrack(2,0)";
const D = C + ".createCursorDevice()", P = D + ".createCursorRemoteControlsPage(8)";
for (const [cc, call] of [[31, C + ".selectPrevious()"], [32, C + ".selectNext()"],
    [33, D + ".selectPrevious()"], [34, D + ".selectNext()"],
    [35, P + ".selectPreviousPage(false)"], [36, P + ".selectNextPage(false)"],
    [37, "host.createApplication().undo()"], [38, "host.createApplication().redo()"],
    [39, "host.getProject().getRootTrackGroup().stop()"]].concat([...Array(8).keys()].map(i => [110 + i, T + `.sceneBank().launchScene(${i})`]))) {
    const n = calls.length; midiCb(B1, cc, 0); assert(calls.length === n, `CC ${cc} acts on release`);
    midiCb(B1, cc, 127); has(call);
}
{ midiCb(B1, 37, 0); const n = calls.filter(c => c === "host.createApplication().undo()").length;
  for (let v = 1; v < 128; v++) midiCb(B1, 37, v);   // a fader-like sweep fires once
  assert.equal(calls.filter(c => c === "host.createApplication().undo()").length, n + 1); midiCb(B1, 37, 0); }
midiCb(B1, 58, 108);                       // selected track volume, same curve as the strips
assert(calls.some(c => { const m = /createCursorTrack\(2,0\)\.volume\(\)\.value\(\)\.set\(([\d.]+)\)$/.exec(c); return m && Math.abs(m[1] - 0.7937) < 1e-3; }));
midiCb(B1, 59, 64); has(C + ".pan().value().set(0.5)");
midiCb(B1, 60, 127); has(C + ".sendBank().getItemAt(0).value().set(1)");
midiCb(B1, 61, 127); has(C + ".sendBank().getItemAt(1).value().set(1)");
obs(/createCursorTrack\(2,0\)\.sendBank\(\)\.getItemAt\(1\)\.value\(\)$/)(64);
has("host.getMidiOutPort(0).sendMidi(177,61,64)");
obs(/createCursorTrack\(2,0\)\.volume\(\)\.value\(\)$/)(Math.round(0.5 * 16383));   // changed in Bitwig: fed back
assert(calls.some(c => c.startsWith("host.getMidiOutPort(0).sendMidi(177,58,")), "selected volume feedback");
// the removed Returns / Master / Cue / FX / Filter XY CCs do nothing now
{ const n = calls.length; midiCb(B1, 40, 127); assert(calls.length === n, "CC 40 is unclaimed"); }
midiCb(0xB0, 42, 0);                       // wrong channel ignored
assert(!calls.includes("host.createMainTrackBank(8,2,8).getItemAt(0).volume().value().set(0)"));
has("host.getMidiInPort(0).createNoteInput(MidiSurface Play,81????,91????,E1????,B101??)");
midiCb(B1, 14, 127);
has("host.createTransport().play()");

// feedback
obs(/getItemAt\(2\)\.volume\(\)\.value\(\)$/)(Math.round(0.7937 * 16383));
has("host.getMidiOutPort(0).sendMidi(177,44,108)");
assert(Math.abs(ctx.ccToVolume(108) - 0.7937) < 1e-3);
for (let cc = 0; cc < 128; cc++) assert.equal(ctx.volumeToCc(ctx.ccToVolume(cc)), cc, `round trip CC ${cc}`);
assert(!Object.keys(observers).some(k => /isPlaying/.test(k)), "momentary Play has no light");
midiCb(B1, 16, 127);
has("host.createTransport().isArrangerRecordEnabled().set(true)");   // Rec toggle: 127 enables
midiCb(B1, 16, 0);
has("host.createTransport().isArrangerRecordEnabled().set(false)");  // 0 disables
obs(/isArrangerRecordEnabled\(\)$/)(true);
has("host.getMidiOutPort(0).sendMidi(177,16,127)");                 // state change sends CC 16
obs(/getItemAt\(4\)\.exists\(\)$/)(false);
has("host.getMidiOutPort(0).sendMidi(177,106,0)");  // strip 5 has no track: arm stays 0 (the mock keeps the last observer per path)
for (let cc = 0; cc < 128; cc++) for (const v of [127, 64, 0]) midiCb(B1, cc, v); // nothing may create objects after init()
console.log("selfcheck OK: inbound, feedback, volume curve and note input as expected");
