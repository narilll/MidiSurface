# Reason template and Remote codec — design

Status: approved by the owner on 2026-12-28 ("priprav to"), fast track.

## Intent

A third built-in template, **Reason**, laid out for what Reason's Remote system can actually
control, plus a Remote codec and map in `integrations/reason/` so it works with feedback, like the
Live Set template and its Bitwig/Ableton scripts.

## What Remote allows (research, 2026-12-28)

- A surface follows the sequencer's selected track (Master Keyboard Input) and controls that
  track's device. Every device type is mapped by name in the `.remotemap`; there is no generic
  scope, so Rack Extensions and VSTs are reached by wrapping them in a Combinator.
- `Reason Document` scope is always active (transport, undo, track/patch navigation, bar position,
  new dub/alt). `Reason Master Section` (mixer channels with bank) is active only on a surface
  locked to the Master Section, hence a second surface model.
- No clip launcher, scenes, crossfader, per-channel arm or text on the surface.
- Reason toggles Loop, Click and similar on a *press*.
- Sources: Reason 12/13 manuals (Remote chapter), the reference codecs cloned in
  `/private/tmp/claude-501/s/113554762812/scratchpad/repos/` (8mu, KeyLab mk3, Livid, Looptimus,
  Komplete Kontrol). The official Remote SDK is not public; item names come from those maps.

## Approaches

1. **One codec, two models on the one "MidiSurface" port** (chosen): "MidiSurface Reason"
   (follows the selected track; has keyboard) and "MidiSurface Reason Mixer" (the user locks it to
   the Master Section). Each map maps only its own CCs. Cheapest; relies on Reason accepting two
   surfaces on one port (unverified).
2. A second virtual port "MidiSurface Mixer" in the app: needs per-page output routing, which the
   router does not have (one output per project). Fallback only if 1 fails in Reason.
3. Remote Override only (no codec): no feedback, per-song learning. Rejected.

## Template (MIDI channel 2, like the Live Set)

Every CC below is bound IN+OUT. "Toggle" = MidiSurface toggle button whose state comes back from
Reason; the codec turns every incoming value of such an item into a press (1) then release (0), so
one tap is one Reason press. "Momentary" = acts on press.

### Perform
| Control | CC | Kind | Reason item (scope) |
|---|---|---|---|
| Play, Stop | 14, 15 | momentary | Play, Stop (Document) |
| Rec | 16 | toggle | Record |
| Precount | 17 | toggle | Precount On/Off |
| Loop | 18 | toggle | Loop On/Off |
| Click | 19 | toggle | Click On/Off |
| Tap, Tempo −, Tempo + | 20, 21, 22 | momentary | Tap Tempo; tempo −1/+1 BPM |
| Device knob 1–8 | 23–30 | knob | rotary 1–8 of the current device page |
| Device button 1–8 | 110–117 | toggle | button 1–8 of the current device page |
| ‹ Track, Track › | 31, 32 | momentary | Target Previous/Next Track |
| ‹ Patch, Patch › | 33, 34 | momentary | Select Prev/Next Patch for Target Device |
| ‹ Page, Page › | 35, 36 | momentary | device map group page down/up |
| Undo, Redo | 37, 38 | momentary | Undo, Redo |
| ‹ Bar, Bar › | 39, 40 | momentary | Bar Position Down/Up |
| New Dub, New Alt | 58, 59 | momentary | New Overdub, New Alternative Take |
| XY pad | x 23, y 24 | xyPad | device knobs 1 and 2 |
| Pitch, Mod | pitch bend, CC 1 | faders | Pitch Bend, Mod Wheel (Master Keyboard) |

Curated device maps (up to 4 pages of 8 knobs + 8 buttons each, exact item names only from the
reference maps): Combinator, Europa, Thor, Subtractor, Grain, Mimic, Kong, Redrum, ID8, and the
Main Mixer Channel. A device or page without enough items leaves controls unmapped.

### Mixer (surface "MidiSurface Reason Mixer", locked to Master Section)
| Control | CC | Reason item |
|---|---|---|
| Level 1–8 | 42–49 | Channel N Level |
| Pan 1–8 | 50–57 | Channel N Pan |
| FX1 1–8, FX2 1–8 | 70–77, 78–85 | Channel N FX1/FX2 Send Level |
| Mute 1–8, Solo 1–8 | 86–93, 94–101 | Channel N Mute/Solo (toggle) |
| ‹ Bank, Bank › | 102, 103 | Previous/Next 8 Remote Base Channel |
| Master | 104 | Master Level |
| All Mutes Off, All Solo Off | 105, 106 | same names |

Levels use a plain 0–127 fader (no Live dB curve: Reason's curve is unknown).

### Play
Same as the Live Set Play page: keyboard, drum grid from note 36 (Kong/Redrum), Pitch, Mod;
notes reach the device through the Master Keyboard `Keyboard` item.

## Code

- App (`modules/application`): extract the Live Set's `Builder` into `TemplateBuilder.h` (shared,
  no behaviour change), add `ReasonTemplate.{h,cpp}`, register it as the third built-in
  (`kBuiltinProjectIds` "reason", name "Reason"); existing libraries get it seeded once (UX-LIB-18).
- Integration (`integrations/reason/`): `MidiSurface/MidiSurface.luacodec`, one `.lua` per model,
  `MidiSurface Reason.remotemap`, `MidiSurface Reason Mixer.remotemap`, `README.md` (install,
  setup incl. locking the mixer surface, mapping table, limitations), `test/selfcheck.py`: a
  static cross-check (no Lua on this Mac) that every CC of the tables above has an item, auto
  input and auto output, and every remotemap item exists in its codec.
- Docs: root README integrations line, USER_GUIDE built-in templates.

## Not verified

Nothing can run in Reason here: the two-surfaces-on-one-port setup, item names taken from
third-party maps, tempo ±1, and the press pulse. The owner checks them in Reason.

## Rulings during implementation

- Bar ‹/› and New Dub/Alt moved from CC 64–67 to 39, 40, 58, 59: UX-LIB-18 keeps 64–69 (pedal
  CCs) free. Cost if wrong: four numbers in the template, codec and README.
- Pitch and Mod sit on both Perform and Play; a CC bound on two pages is allowed.
