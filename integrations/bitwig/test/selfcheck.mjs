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
has("host.createMainTrackBank(8,2,0).getItemAt(0).mute().set(true)");
midiCb(B1, 23, 0);                         // macro 1
has("host.createCursorTrack(0,0).createCursorDevice().createCursorRemoteControlsPage(8).getParameter(0).value().set(0)");
midiCb(B1, 22, 127);                       // tempo +
has("host.createTransport().increaseTempo(1,647)");
midiCb(B1, 33, 127);                       // FX Reverb -> user control 0
has("host.createUserControls(7).getControl(0).value().set(1)");
midiCb(0xB0, 42, 0);                       // wrong channel ignored
assert(!calls.includes("host.createMainTrackBank(8,2,0).getItemAt(0).volume().value().set(0)"));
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
obs(/getControl\(6\)\.value\(\)$/)(10);     // Cue
has("host.getMidiOutPort(0).sendMidi(177,39,10)");
for (let cc = 0; cc < 128; cc++) for (const v of [127, 64, 0]) midiCb(B1, cc, v); // nothing may create objects after init()
console.log("selfcheck OK: inbound, feedback, volume curve and note input as expected");
