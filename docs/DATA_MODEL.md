# MidiSurface — Data Model

| | |
|---|---|
| Purpose | Defines the project file format (`.midisurface`), the runtime state file, the device-local settings file, their validation and versioning, and the C++20 value types that hold a project in memory. Coding agents implement `model`, `registry` (data part) and `storage` from this document; external tools and AI generate valid project files from this document and `schema/project.schema.json` alone. |
| Status | Draft 1 |
| Related documents | `PRD.md` (requirements, glossary, release labels), `ARCHITECTURE.md` (modules, ports, threads), `MIDI_SPEC.md` (wire semantics of every message type, value conversion, feedback, learn), `DESIGN_SYSTEM.md` (token names, palette, control anatomy, minimum sizes), `UI_UX_SPEC.md` (editor and inspector behaviour), `TESTING.md` (fixture and validation tests), `BRIEF.md` (§6, §9, §11) |
| Machine-readable files | `schema/project.schema.json` (JSON Schema draft 2020-12, `$id` `https://midisurface.app/schema/project/1`), `examples/minimal.midisurface`, `examples/mixer.midisurface` |

Release labels: `MVP`, `V1`, `FUT` as defined in PRD.md §6. A release label on a field says when the app implements it; the format defines every field from schema version 1 (§10.4 says what an older build does with a field it does not implement). Normative language: "must" is mandatory, "should" is recommended, "may" is optional.

---

## 1. Scope and conventions

| Convention | Rule |
|---|---|
| Encoding | UTF-8 without BOM. A leading UTF-8 BOM is accepted on read and never written. |
| Keys | lowerCamelCase ASCII. Every object is closed: a key not listed in this document is an error (`E_UNKNOWN_KEY`). There is no extension mechanism in schema version 1. |
| Duplicate keys | A JSON object with the same key twice is an error (`E_DUPLICATE_KEY`). JSON Schema cannot see this; `storage` detects it while parsing. |
| Ids | Strings matching `^[A-Za-z0-9_-]{1,64}$`. Human-readable ids are allowed (`"vol-1"`). Ids are case-sensitive. |
| Ids created by the app | The project id is a random UUID v4 (§3.1). Every other id the editor creates is `<prefix>-<n>`: the prefix is `page`, `binding`, `variant`, `preset` or `port`, and for a control its type id (`knob`, `xyPad`, …); `n` is one more than the highest integer `m` among existing ids of the form `<prefix>-<m>` in the same scope (1 if there is none). Ids from files are kept as written, including readable ids from external generators, and existing ids are never renumbered. Copy, paste and duplicate give every new control a new id by the same rule, in paste order with children depth-first, and remap its placements; bindings keep their ids because their scope is the control. Duplicating a project changes only the project id. |
| Id scopes | Control ids are unique among all controls of all pages, including nested children. Page ids are unique among pages. Binding ids are unique within their control. Port, layout variant and preset ids are unique within their list. The scopes are separate: a page and a control may share an id. |
| Numbers | Integer fields accept only numbers without a fractional part (`7` or `7.0`; `7.5` is `E_TYPE`). Normalised values are numbers in [0, 1]. |
| MIDI numbers in JSON | MIDI channels are 1–16. Note, controller and program numbers are 0–127. 14-bit values are 0–16383. |
| Units | Positions and sizes are integer logical points (pt) of the layout variant's canvas (DESIGN_SYSTEM.md §7.4). |
| Defaults | An optional field that is absent takes the default stated in its table. The default is part of the format: changing it requires a schema version change and a migration (§10.3). |
| Files | Project: one file per project, extension `.midisurface`; import also accepts `.json` (REQ-DATA-001, REQ-DATA-016). Maximum file size on read: 16 MiB (`E_FILE_TOO_LARGE`). |
| Project file name | In the projects directory (`AppPaths::projectsDirectory()`) a project is stored as `<projectId>.midisurface`, where `<projectId>` is the file's top-level `id`. The id pattern above (ASCII letters, digits, `_`, `-`; at most 64 characters) is safe as a file name on every supported file system, so the id is used unescaped. The app compares project ids ignoring ASCII case when it checks whether an id already exists in the library, because the file system may be case-insensitive (APFS by default); ids that differ only in case count as the same id. Duplicating a project gives the copy a new UUID v4 and therefore a new file, `<newId>.midisurface` (UX-LIB-07). Importing a file whose id already exists (UX-LIB-10): "Keep both" gives the imported project a new UUID v4 and stores it under that id; "Replace" writes it to the existing `<projectId>.midisurface`. Renaming a project changes `meta.name` only; the file name does not change. The migration backup (§10.1) is `<projectId>.v<old>.bak` beside the project file; the library lists only `*.midisurface` files. Export writes to a location and name the user chooses; on import the source file name is ignored. |

---

## 2. Concepts and separation of concerns

The brief requires that the data model keep a control's functional identity, MIDI configuration, current value and visual placement apart (brief §9, REQ-DATA-027). The format realises this with four separate places and three separate stores.

| Concern | Where it lives | Store | Written when |
|---|---|---|---|
| Functional identity: `id`, `type`, `name`, `props`, `style`, `children` | Control object in `pages[].controls[]` | Project file | Edit Mode changes (autosave, REQ-DATA-014) |
| MIDI configuration | `bindings[]` of the control; logical ports in `ports[]` | Project file | Edit Mode changes |
| Visual placement | `pages[].layouts[<variantId>].placements[<controlId>]` | Project file | Edit Mode changes |
| Current value | Value channels in the runtime `ValueStore` | Runtime state file | While playing (§9.1) |
| Endpoint per logical port | Device settings | Device-local settings file | When the user maps a port (§9.2) |

```
                 shareable, portable                       per device, never shared
  +------------------------------------------------+    +----------------------------+
  |  PROJECT FILE  (*.midisurface)                 |    |  RUNTIME STATE FILE        |
  |                                                |    |  <projectId>.state.json    |
  |  ports[] ------------------------------+       |    |   currentPage              |
  |   "main"  (logical port)               |       |    |   values[controlId][src]   |
  |                                        |       |    +-------------^--------------+
  |  pages[] -> controls[]                 |       |                  |  ValueStore
  |    +-------------------------------+   |       |                  |  (normalised 0-1)
  |    | Control  (identity)           |   |       |                  |
  |    |   id, type, name, props, style|<--+-------+-- current value --+
  |    |   bindings[] (MIDI config) ---+---+       |
  |    |   children[] (group only)     |           |    +----------------------------+
  |    +---------------^---------------+           |    |  DEVICE SETTINGS FILE      |
  |                    | controlId                 |    |  settings.json             |
  |  pages[].layouts[variantId].placements{} ------+    |   projects[projectId]      |
  |    (placement: x, y, width, height)            |    |     .ports[portId] ->      |
  |                                                |    |       input/output         |
  |  layoutVariants[] (canvas, fit, grid, match)   |    |       endpoint (id + name) |
  |  theme, presets[] (named value snapshots)      |    |   defaultEndpoints         |
  +------------------------------------------------+    |   preferences              |
                                                        +----------------------------+
```

Rules that follow from the separation:

1. Changing a value never modifies the project file. Only `presets[]` holds values inside a project, and only when the user stores a preset (REQ-DATA-009).
2. A project file never names an endpoint, a device or a transport (REQ-DATA-019, REQ-CONN-012). It names logical ports; the device settings map them.
3. A control has no position. The same control can be placed differently in each layout variant, and controls and bindings are shared by all variants (adaptive layout, REQ-LAYOUT-014).
4. Groups are controls of type `group` (REQ-DATA-004); they are not a separate list.

### 2.1 Value channels and the value pipeline

Every control type declares its value channels (REQ-CTRL-017). A channel has a name (the binding's `source`) and a kind:

| Kind | Stored value | Used by |
|---|---|---|
| `continuous` | Any number in [0, 1] | knob, encoder, fader, `xyPad` (`x`, `y`), valueDisplay, led, meter, `sceneMorph` (`crossfader`) |
| `binary` | Exactly 0 or 1 | button |
| `gate` | 0 = released; a number in (0, 1] = held with that intensity | drumPad |
| `noteEvents` | No stored value; the control emits and receives note-on/note-off events with a note number and velocity | keyboard, padGrid |

The value held in the `ValueStore` for a channel is the **channel value** `v`. The control's on-screen **position** `p` (arc length, fill length, puck position) is derived from it. For a control with the properties `invert`, `curve` and `steps` (§4):

```
gesture  ->  p  in [0, 1]
v  = Q(C(I(p)))          I = invert (1 - p when invert is true), C = curve (§4.0), Q = steps quantisation
p  = I^-1(C^-1(v))       used to draw the control from a stored or received value
displayed value = displayMin + v * (displayMax - displayMin), formatted with decimals and unit
```

Steps quantisation: with `steps = n ≥ 2`, `Q(x) = round(x · (n − 1)) / (n − 1)`; with `steps = 0`, `Q(x) = x`. The display range belongs to the control; the MIDI value range belongs to the binding (`range`, §5.3; plan K6). `MIDI_SPEC.md` defines how `v` becomes a raw MIDI value and back, including rounding. `mapping` implements the pipeline as strategies.

---

## 3. Project file reference

Tables are top-down. "Req." is required (`yes`) or optional (`no`). The JSON Schema enforces every constraint marked (S); the others are semantic rules checked in §11 with the code given.

### 3.1 Top level

| Key | Type | Req. | Default | Constraints | Meaning | Rel. |
|---|---|---|---|---|---|---|
| `format` | string | yes | — | const `"midisurface.project"` (S) | Identifies the file as a project. | MVP |
| `schemaVersion` | integer | yes | — | `1` for this schema (S); newer → `E_VERSION_NEWER` | Format version (REQ-DATA-021). | MVP |
| `id` | id | yes | — | Unique in the device's library | Project identity; keys the runtime state and the device settings. The app generates a random UUID v4 in lower case; external tools should do the same. | MVP |
| `meta` | object §3.2 | yes | — | | Metadata (REQ-DATA-002). | MVP |
| `ports` | array of §3.3 | yes | — | 1–16 items (S); ids unique | Logical port declarations (REQ-DATA-011). MVP user interface exposes one. | MVP; several V1 |
| `defaults` | object §3.4 | yes | — | | Project default logical port and MIDI channel. | MVP |
| `theme` | object §7.1 | no | `{ "baseTheme": "builtin.dark" }` | | Visual settings of the surface (REQ-DATA-008). | MVP; overrides V1 |
| `layoutVariants` | array of §6.1 | yes | — | 1–8 items (S); ids unique | Canvases. MVP uses exactly one. | MVP; several V1 |
| `pages` | array of §3.5 | yes | — | 1–100 items (S); ids unique | Pages in tab order (REQ-DATA-003). | MVP |
| `presets` | array of §8 | no | `[]` | 0–256 items (S); ids unique | Named value snapshots (REQ-DATA-009). | V1 |

Key order when the app writes a file is the order of this table (§3.8).

### 3.2 `meta`

| Key | Type | Req. | Default | Constraints | Meaning | Rel. |
|---|---|---|---|---|---|---|
| `name` | string | yes | — | 1–100 chars (S) | Project name shown in the library. | MVP |
| `description` | string | no | `""` | 0–2000 chars (S) | Free text. | MVP |
| `author` | string | no | `""` | 0–100 chars (S) | Free text; the app never fills it from an account (REQ-PLAT-008). The built-in projects carry "MidiSurface", which the library shows as a BUILT-IN tag (UI_UX_SPEC UX-LIB-02); a duplicate clears it. | MVP |
| `createdAt` | string | no | absent | RFC 3339 date-time (S) | Set by the app when the project is created. | MVP |
| `modifiedAt` | string | no | absent | RFC 3339 date-time (S) | Set by the app on every save. | MVP |

### 3.3 `ports[]` — logical port

A logical port is a named pair of one input endpoint and one output endpoint (REQ-CONN-011). Which endpoints is decided per device (§9.2).

| Key | Type | Req. | Default | Constraints | Meaning | Rel. |
|---|---|---|---|---|---|---|
| `id` | id | yes | — | unique in `ports` (`E_DUPLICATE_ID`) | Referenced by `defaults.port`, `outputPort`, `inputPort`. | MVP |
| `name` | string | yes | — | 1–100 chars (S) | Shown in the connection screen and the monitor. | MVP |

### 3.4 `defaults`

| Key | Type | Req. | Default | Constraints | Meaning | Rel. |
|---|---|---|---|---|---|---|
| `port` | id | yes | — | must name a port (`E_REF_PORT`) | Logical port of every binding without `outputPort` / `inputPort`. | MVP |
| `channel` | integer | yes | — | 1–16 (S) | MIDI channel of every message without `channel`. | MVP |

### 3.5 `pages[]` — page

| Key | Type | Req. | Default | Constraints | Meaning | Rel. |
|---|---|---|---|---|---|---|
| `id` | id | yes | — | unique among pages | Page identity; runtime state stores the current page by id. | MVP |
| `name` | string | yes | — | 1–64 chars (S) | Tab title (REQ-EDIT-019). | MVP |
| `controls` | array of §3.6 | yes | — | 0–1000 items (S); at most 1000 controls per page including nested children (`E_TOO_MANY_CONTROLS`) | Top-level controls. Array order is draw order (first drawn first, so later controls are on top) and reverse hit-test order. | MVP |
| `layouts` | object | yes | — | keys are layout variant ids (`E_REF_VARIANT`); values §6.2 | Placements of this page per layout variant. A missing key means an empty layout for that variant (`W_PAGE_LAYOUT_MISSING`). | MVP |
| `background` | object | no | none | keys `color`, `image`, `fit`, `dim`, all optional (`E_UNKNOWN_KEY`); `color` matches `^#[0-9A-Fa-f]{6}$` (`E_PATTERN`); `image` is standard padded base64 of the encoded JPEG or PNG bytes, 4 to 8 Mi characters (`E_PATTERN`, `E_LENGTH`); `fit` is `cover` (default), `contain` or `stretch` (`E_ENUM`); `dim` is a number 0–1, default 0.4 (`E_RANGE`) | Backdrop of this page (stage 1). Drawn in the variant's canvas rectangle: the `color` (the theme's base surface when absent), then the `image` with `fit`, then a `dim` overlay of the sunken surface colour over the image so controls stay readable (only with an image). The app downscales an imported image to at most 2048 px on the long side. Optional: no schema version change. | MVP |

### 3.6 `controls[]` — control

| Key | Type | Req. | Default | Constraints | Meaning | Rel. |
|---|---|---|---|---|---|---|
| `id` | id | yes | — | unique among all controls of the project | Control identity; keys placements, presets, runtime values. | MVP |
| `type` | string | yes | — | matches `^[a-z][A-Za-z0-9]{0,31}$` (stage 1); one of the 14 canonical type ids of §4 (S); registered in this build (`E_TYPE_NOT_SUPPORTED`, stage 2b, whether or not the format defines the type) | Control type (§4). | MVP |
| `name` | string | yes | — | 1–100 chars (S); need not be unique | Identifies the control in the editor and the MIDI monitor (REQ-CFG-002). Not drawn on the surface; the caption is `props.label` (REQ-CFG-003). | MVP |
| `props` | object | no | `{}` | keys and values per the type's property descriptors (§4; S; stage 2b: `E_UNKNOWN_KEY`, `E_TYPE`, `E_ENUM`, `E_RANGE`, `E_LENGTH`, `E_PROP_CONSTRAINT`) | Type-specific behaviour and content. A key that is absent takes the descriptor default. | MVP |
| `style` | object | no | `{}` | keys of §7.2 (stage 1 `E_UNKNOWN_KEY`); keys per the type (S; stage 2b: the codes of `props` plus `E_PATTERN`) | Visual style, in design-token terms. | MVP |
| `bindings` | array of §5.1 | no | `[]` | 0–64 items (S); allowed only for types with value channels (S; stage 2b `E_UNKNOWN_KEY`) | MIDI configuration (REQ-CFG-022). | MVP |
| `children` | array of §3.6 | no | `[]` | only for container types, i.e. `group` (S; stage 2b `E_UNKNOWN_KEY`); nesting depth ≤ 8 (`E_NESTING_TOO_DEEP`) | Contained controls, in draw order above the group. | MVP |

The keys `x`, `y`, `width`, `height`, `value`, `channel` and `port` do not exist on a control. They are the most common mistakes of hand-written files (§13.3).

### 3.7 Example

`examples/minimal.midisurface` is the smallest project in canonical form (§3.8): one port, one layout variant, one page, one knob with one outgoing CC binding. A smaller file is valid too (for example without `theme`, `fit`, `grid`, `props`, `style` and `presets`), but the app would rewrite it into this form.

```json
{
  "format": "midisurface.project",
  "schemaVersion": 1,
  "id": "minimal",
  "meta": {
    "name": "Minimal"
  },
  "ports": [
    {
      "id": "main",
      "name": "Main"
    }
  ],
  "defaults": {
    "port": "main",
    "channel": 1
  },
  "theme": {
    "baseTheme": "builtin.dark"
  },
  "layoutVariants": [
    {
      "id": "default",
      "name": "Default",
      "canvas": {
        "width": 1024,
        "height": 768
      },
      "fit": "contain",
      "grid": {
        "size": 8,
        "snap": true
      }
    }
  ],
  "pages": [
    {
      "id": "page-1",
      "name": "Page 1",
      "controls": [
        {
          "id": "cutoff",
          "type": "knob",
          "name": "Cutoff",
          "props": {},
          "style": {},
          "bindings": [
            {
              "id": "cc74",
              "source": "value",
              "direction": "out",
              "message": {
                "type": "cc",
                "controller": 74
              }
            }
          ]
        }
      ],
      "layouts": {
        "default": {
          "placements": {
            "cutoff": {
              "x": 64,
              "y": 64,
              "width": 88,
              "height": 106
            }
          }
        }
      }
    }
  ],
  "presets": []
}
```

`examples/mixer.midisurface` is a realistic MVP project in canonical form: two pages, nested groups of channel strips with bidirectional CC bindings, an XY pad with two bindings, eight drum pads sending notes, labels, one layout variant and one preset (a V1 feature that an MVP build loads and preserves, §10.4). Both examples are generated by a script, not edited by hand, and are byte-identical to what the writer produces from them.

### 3.8 Canonical form written by the app

The reader accepts any valid file. The writer (`storage::ProjectCodec`) always produces the canonical form, so that files diff cleanly and a canonical file round-trips byte for byte: `encode(decode(f)) == f`.

**Content.**

- Every key of §3.1 is written, including `theme` and `presets` (`[]` when there are none).
- In `meta`, `name` is always written; `description` and `author` only when not empty; `createdAt` and `modifiedAt` only when present.
- In each layout variant, `fit` and `grid` are always written; `match` only when present (§12.3).
- For every control, `props` and `style` are written (`{}` when empty); `bindings` only for control types with value channels (`[]` when empty); `children` only for container types (`[]` when empty). The writer asks the registry which types have channels or are containers.
- `props` and `style` contain exactly the keys present in the model (keys the user or the file set explicitly); descriptor defaults are not expanded.
- Optional keys of bindings and messages are written only when present in the model.
- `background` is written only when the page has a `color` or an `image`; inside it `color` in upper case, and `fit` and `dim` only when not their defaults (`cover`, `0.4`).
- In `theme`, `baseTheme` is always written; `id`, `name` and `typeface` only when present in the model (a `typeface` of `"system"` that the file set is present and is written); `colors` and `palette` only when they have at least one entry. Colour values are written in upper case: `#RRGGBB`, or `#RRGGBBAA` only when the alpha is not `FF`. The same applies to a custom `#RRGGBB` in `style.color`. A file with lower-case hex or `FF` alpha is valid but is not canonical.

**Order.** Object keys follow the row order of the tables of this document (§3–§9; `x`, `y`, `width`, `height` for placements; `type` first in a message, then its fields in the order of §5.3). `style` is a typed value, so its keys are written in the row order of §7.2 (`color`, `showValue`, `font`, `icon`, `variant`, `fillOrigin`, `align`, `colorMode`, `dimmable`) and the keys of `font` as `size`, `weight`, `family`, whatever order the file used. Arrays keep model order. Only real maps (`layouts`, `placements`, preset `values` and the inner maps of a preset, `props`, theme `colors` and `palette`) keep the order in which their keys were read or created.

**Layout.**

- UTF-8 without BOM, LF line endings, one final LF.
- Two-space indentation per nesting level.
- Every non-empty object and array has one member or element per line; the opening `{` or `[` ends its line, and the closing bracket stands on its own line at the indentation of the line that opened it. Members and elements are separated by `,` at the end of the line.
- An empty object is written `{}` and an empty array `[]`, on the line of their key.
- A member is written `"key": value`: one space after the colon, none before it.
- Strings are escaped only where JSON requires it (`"`, `\`, control characters; `\b`, `\f`, `\n`, `\r`, `\t` in their short form, other control characters as `\u00XX` with lower-case hex); all other characters, including non-ASCII, are written as UTF-8.
- Whether a number is an integer or a `double` follows from its model type (§12), not from how the file wrote it. Every number outside `props` and preset `values` is an integer field and is written as an integer: optional `-`, digits, no decimal point, no exponent. `double` values are preset values (§8) and `PropertyBag` entries that the file wrote with a fraction or exponent (§12.3); a preset value read as `0` or `1` is written back as `0.0` or `1.0`.
- A `double` is written as Python's `repr` of a float writes it: the shortest digit string that reads back as the same `double`. When 1e-4 ≤ |x| < 1e16, or x is 0, it is written in positional form with at least one digit after the point (`0.0`, `0.0001`, `0.5`, `0.787`, `1.0`, `-12.5`). Otherwise it is written as mantissa, `e`, sign and an exponent of at least two digits, the mantissa without a point when it has a single digit (`1e-05`, `2.5e-07`, `1e+16`). Every `double` the format allows is at most 1 000 000 in magnitude, so the exponent form only appears for values below 1e-4.

**Reference and writer.** The reference is Python's `json.dumps(obj, indent=2, ensure_ascii=False) + "\n"`; the examples were produced with it, and a canonical file equals that expression applied to its own parsed content. `storage` writes with `nlohmann::ordered_json` and `dump(2)` (the plain `nlohmann::json` sorts keys and must not be used), or with a hand-written emitter; either way it builds integers as integer JSON values and doubles as floating-point values from the model types. The round-trip test over both examples, `encode(decode(f)) == f` byte for byte, is what proves that the C++ writer matches the reference.

---

## 4. Control type reference

Each type is registered in `registry` by `controls` (ARCHITECTURE.md). Its definition supplies everything in this section: value channels, property descriptors, allowed style keys (§7.2), default and minimum size (DESIGN_SYSTEM.md §7.5) and capabilities. REQ-CFG-001 requires the inspector to offer only applicable properties; the matrix in §4.1 is that applicability definition.

**Brief §6 configuration items** (the "Brief" column of every table):

| # | Brief §6 item | Requirements | Realised by |
|---|---|---|---|
| B1 | Name and label | REQ-CFG-002, REQ-CFG-003 | `name`; `props.label` (`props.text` for `label`) |
| B2 | Position and size | REQ-CFG-004 | Placement (§6.2) |
| B3 | Colour and visual style | REQ-CFG-005, REQ-CFG-006 | `style.color`; `style.variant`, `fillOrigin`, `align`, `colorMode`, `dimmable` |
| B4 | Font and icon | REQ-CFG-007, REQ-CFG-008 | `style.font`, `style.icon` |
| B5 | Show current value | REQ-CFG-009 | `style.showValue`; `decimals`, `unit` |
| B6 | Minimum and maximum value | REQ-CFG-010 | `displayMin`, `displayMax` |
| B7 | Default value | REQ-CFG-011 | `defaultValue` (`defaultX`, `defaultY`) |
| B8 | Sensitivity | REQ-CFG-012 | `sensitivity` |
| B9 | Inversion | REQ-CFG-013 | `invert` (`invertX`, `invertY`) |
| B10 | Linear or non-linear curve | REQ-CFG-014, REQ-CFG-015 | `curve` |
| B11 | Stepping | REQ-CFG-016 | `steps` |
| B12 | Absolute or relative control | REQ-CFG-017, REQ-CFG-018, REQ-MAP-005 | `touchMode`; per binding `relative` |
| B13 | Momentary, toggle or trigger | REQ-CFG-019 to REQ-CFG-021 | `behavior` |
| B14 | MIDI mapping | REQ-CFG-022 | `bindings` |
| B15 | Input and output MIDI port | REQ-CFG-023, REQ-CFG-024 | `inputPort`, `outputPort` |

### 4.0 Shared descriptor semantics

| Key | JSON type | Semantics |
|---|---|---|
| `label` | string, 0–64 chars | Caption drawn on the surface. `""` hides the label row (DESIGN_SYSTEM.md §11.0). |
| `displayMin`, `displayMax` | number, −1 000 000 to 1 000 000 | Displayed value at `v = 0` and `v = 1`. `displayMin` may exceed `displayMax`; equal values are `E_PROP_CONSTRAINT`. |
| `decimals` | integer 0–4 | Digits after the decimal point of the value text. |
| `unit` | string, 0–8 chars | Appended to the value text after a space. |
| `defaultValue` | number 0–1 | Channel value used when no runtime state exists for the channel (REQ-CFG-011), and by "reset to default" in the editor. |
| `sensitivity` | number 0.1–10 | Multiplier of gesture speed in relative touch mode and for knob and encoder drags. Full range is covered by a drag of `D / sensitivity`, where `D` is 200 pt for knob and encoder and the track length (fader) or field side (`xyPad`). Gesture geometry is owned by UI_UX_SPEC.md. |
| `invert` | boolean | `I(p) = 1 − p` (§2.1). |
| `curve` | string | One of the curve set below (REQ-CFG-015). |
| `steps` | integer, `0` or 2–1024 | `0` = continuous; `n` = `n` equally spaced values (§2.1). |
| `touchMode` | string | `absolute`: the value jumps to the touched position (REQ-CFG-017). `relative`: a drag changes the value from its current state (REQ-CFG-018). |

**Curve set** (REQ-CFG-015). Every curve maps 0 → 0 and 1 → 1, is strictly increasing and has an exact inverse. A curve id is a string; whether it is known is checked in stage 2b through the `curve` property descriptor, whose allowed values come from the curve registry (ARCHITECTURE.md §14.3). Schema version 1 defines these four:

| Id | `C(x)` | Character | Rel. |
|---|---|---|---|
| `linear` | `x` | Default (REQ-CFG-014) | MVP |
| `exponential` | `x³` | Fine control at the low end (audio-taper-like) | V1 |
| `logarithmic` | `1 − (1 − x)³` | Fine control at the high end | V1 |
| `sCurve` | `3x² − 2x³` | Fine control at both ends | V1 |

### 4.1 Applicability matrix

`●` applicable, `–` not applicable. Columns: kn `knob`, en `encoder`, fa `fader`, bu `button`, xy `xyPad`, dp `drumPad`, kb `keyboard`, vd `valueDisplay`, le `led`, me `meter`, la `label`, di `divider`, gr `group`, ps `pageSelector`.

| Item | kn | en | fa | bu | xy | dp | kb | vd | le | me | la | di | gr | ps |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| B1 `name` | ● | ● | ● | ● | ● | ● | ● | ● | ● | ● | ● | ● | ● | ● |
| B1 `props.label` / `text` | ● | ● | ● | ● | ● | ● | – | ● | ● | ● | `text` | – | ● | – |
| B2 placement | ● | ● | ● | ● | ● | ● | ● | ● | ● | ● | ● | ● | ● | ● |
| B3 `style.color` | ● | ● | ● | ● | ● | ● | ● | ● | ● | ● | ● | – | – | ● |
| B3 style variant keys | `fillOrigin` | – | ● | ● | – | – | – | `align` | ● | ● | `align` | ● | ● | – |
| B4 `style.font` | ● | ● | ● | ● | ● | ● | – | ● | ● | ● | ● | – | ● | ● |
| B4 `style.icon` | – | – | – | ● | – | ● | – | – | – | – | – | – | – | – |
| B5 `style.showValue` | ● | ● | ● | – | ● | ● | – | – | – | ● | – | – | – | – |
| B5 `decimals`, `unit` | ● | ● | ● | – | ● | – | – | ● | – | ● | – | – | – | – |
| B6 `displayMin`, `displayMax` | ● | ● | ● | – | per axis | – | – | ● | – | ● | – | – | – | – |
| B7 `defaultValue` | ● | ● | ● | ● | per axis | – | – | ● | ● | ● | – | – | – | – |
| B8 `sensitivity` | ● | ● | ● | – | ● | – | – | – | – | – | – | – | – | – |
| B9 `invert` | ● | ● | ● | – | per axis | – | – | – | – | ● | – | – | – | – |
| B10 `curve` | ● | – | ● | – | ● | – | – | – | – | ● | – | – | – | – |
| B11 `steps` | ● | ● | ● | – | ● | – | – | – | – | – | – | – | – | – |
| B12 `touchMode` | ● | – | ● | – | ● | – | – | – | – | – | – | – | – | – |
| B12 binding `relative` | ● | ● | ● | – | ● | – | – | – | – | – | – | – | – | – |
| B13 `behavior` | – | – | – | ● | – | – | – | – | – | – | – | – | – | – |
| B14 `bindings` | ● | ● | ● | ● | ● | ● | ● | in | in | in | – | – | – | – |
| B15 `inputPort`, `outputPort` | ● | ● | ● | ● | ● | ● | ● | input | input | input | – | – | – | – |

"in" / "input": bindings of display-only types must have `direction: "in"` (S).

### 4.1a Value scales (fast track)

`scale` decides how a knob or fader shows its value; the sent MIDI is unchanged, except for `steps`, which quantizes the position before it is sent. `steps` is a fast-track control behaviour in `controls` and is separate from the V1 `steps` property and its quantization `Q` in the value pipeline (§2.1): if V1 `steps` is added, a control must not use both. `custom` is `displayMin`..`displayMax` with `decimals` and `unit`. The others ignore those keys except where stated. `v` is the sent 7-bit value: with `invert` on the position is mirrored first, then `round(min + position × (max − min))` of the first `value` binding that sends (not `in`-only) when it is a CC, channel-pressure, note or program-change binding with a `range`, else `round(position × 127)`.

| `scale` | Shows |
|---|---|
| `percent` | `round(position × 100)` + " %" |
| `liveVolume` | Ableton Live's Volume dB for CC `v` (128-entry table, `-inf dB`, `-13.8 dB`, `0.0 dB`, `+6.0 dB`) |
| `liveSend` | the same curve at `x = v/127 × 0.85` (127 is 0 dB); unverified, FAST_TRACK.md debts |
| `pan` | `p = 2v/127 − 1`, `n = round(|p| × 50)`: "C", "12L", "50R" |
| `hz`, `ms` | logarithmic `min × (max/min)^position` over `displayMin`..`displayMax` (both > 0; else 20..20000 Hz, 1..10000 ms): "440 Hz", "2.5 kHz", "120 ms", "1.5 s" |
| `semitones` | `displayMin`..`displayMax` rounded, signed: "+3 st" |
| `note` | `v` as a note name (as the keyboard readout) |
| `steps` | the label of the current step from `stepLabels`; the position is quantized to `i/(N−1)` (MIDI_SPEC.md §8.1) |

Enum properties carry a display label next to each id (`arpMode`: Up, Down, Up-Down, As played, Random); the inspector shows labels, the file keeps ids.

### 4.2 `knob` — MVP (REQ-CTRL-001)

Rotary control with end stops. Channels: `value` (`continuous`, 0–1).

| Key | JSON type | Default | Constraints | Rel. | Brief |
|---|---|---|---|---|---|
| `label` | string | `""` | 0–64 chars | MVP | B1 |
| `displayMin` | number | `0` | ±1 000 000; ≠ `displayMax` | MVP | B6 |
| `displayMax` | number | `127` | ±1 000 000 | MVP | B6 |
| `decimals` | integer | `0` | 0–4 | MVP | B5 |
| `unit` | string | `""` | 0–8 chars | MVP | B5 |
| `scale` | string | `"custom"` | `custom` \| `percent` \| `liveVolume` \| `liveSend` \| `pan` \| `hz` \| `ms` \| `semitones` \| `note` \| `steps` (fast track, §4.1a) | fast track | — |
| `stepLabels` | string | `""` | 0–256 chars; with `steps`, 2–16 comma-separated labels (fewer: as `custom`) | fast track | — |
| `defaultValue` | number | `0` | 0–1 | MVP | B7 |
| `sensitivity` | number | `1` | 0.1–10 | MVP | B8 |
| `touchMode` | string | `"relative"` | `absolute` \| `relative` | MVP | B12 |
| `invert` | boolean | `false` | | MVP | B9 |
| `doubleTapReset` | boolean | `true` | double-tap returns to `defaultValue` (UX-CTL-08) | MVP | B7 |
| `springReturn` | boolean | `false` | "Return on release": when the gesture ends (lift or cancel) the value jumps to `defaultValue` and is sent (UX-CTL-08a; fast track) | fast track | — |
| `curve` | string | `"linear"` | curve set | V1 | B10 |
| `steps` | integer | `0` | 0 or 2–1024 | V1 | B11 |

Style: `color`, `showValue` (default `true`), `font`, `fillOrigin` (`start` \| `center`, V1).

### 4.3 `encoder` — V1 (REQ-CTRL-002)

Endless rotary control without end stops. Channels: `value` (`continuous`, 0–1; clamped at 0 and 1 even though the marker turns freely, DESIGN_SYSTEM.md §11.2). An encoder is always operated relatively; it has no `touchMode`. A binding with `relative` (§5.4) sends increments instead of absolute values.

| Key | JSON type | Default | Constraints | Rel. | Brief |
|---|---|---|---|---|---|
| `label` | string | `""` | 0–64 chars | V1 | B1 |
| `displayMin` | number | `0` | ±1 000 000; ≠ `displayMax` | V1 | B6 |
| `displayMax` | number | `127` | ±1 000 000 | V1 | B6 |
| `decimals` | integer | `0` | 0–4 | V1 | B5 |
| `unit` | string | `""` | 0–8 chars | V1 | B5 |
| `defaultValue` | number | `0` | 0–1 | V1 | B7 |
| `sensitivity` | number | `1` | 0.1–10 | V1 | B8 |
| `invert` | boolean | `false` | | V1 | B9 |
| `steps` | integer | `0` | 0 or 2–1024 | V1 | B11 |

Style: `color`, `showValue` (default `true`), `font`.

### 4.4 `fader` — MVP (REQ-CTRL-003, REQ-CTRL-004)

Linear control; vertical and horizontal faders are one type. Channels: `value` (`continuous`, 0–1).

| Key | JSON type | Default | Constraints | Rel. | Brief |
|---|---|---|---|---|---|
| `label` | string | `""` | 0–64 chars | MVP | B1 |
| `orientation` | string | `"vertical"` | `vertical` \| `horizontal` | MVP | — (REQ-CTRL-003/004) |
| `displayMin` | number | `0` | ±1 000 000; ≠ `displayMax` | MVP | B6 |
| `displayMax` | number | `127` | ±1 000 000 | MVP | B6 |
| `decimals` | integer | `0` | 0–4 | MVP | B5 |
| `unit` | string | `""` | 0–8 chars | MVP | B5 |
| `scale` | string | `"custom"` | `custom` \| `percent` \| `liveVolume` \| `liveSend` \| `pan` \| `hz` \| `ms` \| `semitones` \| `note` \| `steps` (fast track, §4.1a) | fast track | — |
| `stepLabels` | string | `""` | 0–256 chars; with `steps`, 2–16 comma-separated labels (fewer: as `custom`) | fast track | — |
| `defaultValue` | number | `0` | 0–1 | MVP | B7 |
| `sensitivity` | number | `1` | 0.1–10 | MVP | B8 |
| `touchMode` | string | `"absolute"` | `absolute` \| `relative` | MVP | B12 |
| `invert` | boolean | `false` | | MVP | B9 |
| `doubleTapReset` | boolean | `false` | double-tap returns to `defaultValue` (UX-CTL-08) | MVP | B7 |
| `springReturn` | boolean | `false` | "Return on release": when the gesture ends (lift or cancel) the value jumps to `defaultValue` and is sent (UX-CTL-08a; fast track); a bipolar fader returns to its centre | fast track | — |
| `curve` | string | `"linear"` | curve set | V1 | B10 |
| `steps` | integer | `0` | 0 or 2–1024 | V1 | B11 |

Style: `color`, `showValue` (default `true`), `font`, `variant` (`cap`, the default and only look since Night Desk; the earlier `bar` value is read and drawn as `cap`). The minimum size depends on `orientation` (DESIGN_SYSTEM.md §7.5).

### 4.5 `button` — MVP (REQ-CTRL-005, REQ-CTRL-006)

Button and toggle switch are one type with a behaviour. Channels: `value` (`binary`).

| Key | JSON type | Default | Constraints | Rel. | Brief |
|---|---|---|---|---|---|
| `label` | string | `""` | 0–64 chars | MVP | B1 |
| `behavior` | string | `"momentary"` | `momentary` (1 while touched), `toggle` (each press flips), `trigger` (each press sets 1, then 0 follows automatically) | MVP | B13 |
| `defaultValue` | integer | `0` | `0` \| `1`; used by `toggle` only | MVP | B7 |

Style: `color`, `font`, `icon` (V1), `variant` (`button` \| `switch`, V1; `switch` requires `behavior: "toggle"`, else `E_PROP_CONSTRAINT`). The timing of trigger's automatic 0 is defined in MIDI_SPEC.md.

### 4.6 `xyPad` — MVP (REQ-CTRL-007)

Two-dimensional pad. Channels: `x` (`continuous`, 0 = left, 1 = right), `y` (`continuous`, 0 = bottom, 1 = top).

| Key | JSON type | Default | Constraints | Rel. | Brief |
|---|---|---|---|---|---|
| `label` | string | `""` | 0–64 chars | MVP | B1 |
| `displayMinX`, `displayMaxX` | number | `0`, `127` | ±1 000 000; not equal | MVP | B6 |
| `displayMinY`, `displayMaxY` | number | `0`, `127` | ±1 000 000; not equal | MVP | B6 |
| `decimals` | integer | `0` | 0–4 (both axes) | MVP | B5 |
| `unit` | string | `""` | 0–8 chars (both axes) | MVP | B5 |
| `defaultX`, `defaultY` | number | `0.5`, `0.5` | 0–1 | MVP | B7 |
| `sensitivity` | number | `1` | 0.1–10 | MVP | B8 |
| `touchMode` | string | `"absolute"` | `absolute` \| `relative` | MVP | B12 |
| `invertX`, `invertY` | boolean | `false` | | MVP | B9 |
| `doubleTapReset` | boolean | `true` | double-tap returns to `defaultX`, `defaultY` (UX-CTL-08) | MVP | B7 |
| `springReturn` | boolean | `false` | "Return on release": when the gesture ends both axes jump to `defaultX`, `defaultY` and are sent (UX-CTL-08a; fast track) | fast track | — |
| `curve` | string | `"linear"` | curve set; both axes | V1 | B10 |
| `steps` | integer | `0` | 0 or 2–1024; both axes | V1 | B11 |

Style: `color`, `showValue` (default `true`; the readout), `font`.

### 4.7 `drumPad` — MVP (REQ-CTRL-008)

Pad that sends a note on touch and releases it on lift. Channels: `value` (`gate`). A touch sets the channel to 1 and a lift to 0; incoming feedback may set any intensity (DESIGN_SYSTEM.md §11.6 draws it). With a `note` binding, 1 maps to `range.max` as the note-on velocity, so the velocity of a pad is set by its binding (default `range` 0–127 gives velocity 127).

| Key | JSON type | Default | Constraints | Rel. | Brief |
|---|---|---|---|---|---|
| `label` | string | `""` | 0–64 chars | MVP | B1 |

Style: `color`, `showValue` (default `false`; last velocity), `font`, `icon` (V1).

### 4.8 `keyboard` — V1 (REQ-CTRL-009; built on the fast track)

Playable keyboard; several keys may be held. − and + buttons in the frame shift the played notes by an octave; the shift is per control runtime state (§9.1), never written to the project file. A HOLD cell at the right end of the octave row latches released notes (MIDI_SPEC.md §8.3); it is session state, also not stored. An ARP cell left of HOLD (arpeggiator, MIDI_SPEC.md §8.3) is session state too. The octave row is − (44 pt), readout, + (44 pt), ARP (56 pt), HOLD (56 pt); the minimum size is 288 × 120. It has no `label` property: keys carry octave labels, and the editor and monitor identify it by `name`. Channels: `notes` (`noteEvents`). Its bindings use the keyboard binding form (§5.2): `message` is `{ "type": "note" }` with an optional `channel` and no `note` field, because the note number comes from the key; `range` is the velocity range (on-velocity `range.max`). Note numbering: 60 is labelled C3 (DESIGN_SYSTEM.md §11.7 "C3 to C5").

| Key | JSON type | Default | Constraints | Rel. | Brief |
|---|---|---|---|---|---|
| `lowNote` | integer | `60` | 0–127; a white key (`E_PROP_CONSTRAINT`) | V1 | — (REQ-CTRL-009) |
| `highNote` | integer | `72` | 0–127; a white key; `> lowNote` | V1 | — (REQ-CTRL-009) |
| `arpMode` | enum | `up` | `up`, `down`, `upDown`, `asPlayed`, `random` (labels Up, Down, Up-Down, As played, Random) | fast track | "Arp mode" |
| `arpRate` | enum | `1/16` | `1/4`, `1/8`, `1/8T`, `1/16`, `1/16T`, `1/32` | fast track | "Arp rate" |
| `arpOctaves` | integer | `1` | 1–4 | fast track | "Arp octaves" |
| `arpGate` | integer | `50` | 10–100 (percent of a step) | fast track | "Arp gate" |

Style: `color`. White-key width (placement width ÷ white keys) below 36 pt is `W_PLACEMENT_BELOW_MINIMUM`.

### 4.8a `padGrid` — fast track (owner's request, 2026-12-21)

"Drum grid 4×4": one control with 16 pads. Channels: `notes` (`noteEvents`); bindings use the keyboard binding form (§5.2), `range.max` is the velocity. Pad notes are `baseNote` … `baseNote + 15`, bottom-left pad = `baseNote`, left to right then upward (MPC layout). Every pad is independent: note on at touch-down, note off at lift; a touch stays on the pad it went down on (no glissando). Incoming notes light their pads. A row on top (− left, readout of the visible range such as `C1–D#2`, + right, as the keyboard's octave row) shifts the whole grid by one bank of 16 notes per step (36–51 → 52–67 …), clamped so every pad stays within 0–127; the shift is runtime state (§9, `octaves`), not a property.

| Key | JSON type | Default | Constraints | Rel. | Brief |
|---|---|---|---|---|---|
| `baseNote` | integer | `36` | 0–112 | fast track | — |

Style: `color`. Default size 272 × 272, minimum 232 × 224 (the 32 pt bank row of − readout +, below it the 56 pt beat-repeat strip on the right and 4 × 4 pads of at least 44 pt on the left). Beat repeat state is session state, not in the file.

### 4.8b `sceneMorph` — fast track (owner's scenes)

A row of scene slots with a crossfader below. A scene is a preset of `Project::presets` (§8); slot k is the preset id `preset-k`. Channel: `crossfader` (`continuous`, default 0, bindable like a fader; MIDI learn works the same), which `Engine::snapshot` leaves out (`ValueChannelDecl::inScene` is false), so a scene never contains its own crossfader. The slot row on top and the crossfader row below (44 pt, a 44 pt scene picker at each end); a drag that starts on the track moves the crossfader like an absolute horizontal fader, a pointer that starts in the slot row does not (the UI routes slot and end taps to the facade).

| Key | JSON type | Default | Constraints | Rel. | Brief |
|---|---|---|---|---|---|
| `slots` | integer | `8` | 2–16 | fast track | — |
| `sceneA` | string | `"preset-1"` | empty or a preset id (`^[A-Za-z0-9_-]{0,32}$`, `E_PATTERN`); a well-formed id with no preset behind it counts as empty; the scene at the left end of the crossfader; set by the app, not in the inspector | fast track | — |
| `sceneB` | string | `"preset-2"` | as `sceneA`, the right end | fast track | — |
| `selected` | string | `""` | as `sceneA`; the one scene being edited (auto-saved), empty: none; at most one per control; hidden | fast track | — |

Style: `color`, `font`. Default size 360 × 120, minimum 220 × 100 (slots at least 44 pt tall). Slot width (placement width ÷ `slots`) below 44 pt is `W_PLACEMENT_BELOW_MINIMUM`, as for narrow keyboard keys (not built yet, FAST_TRACK debt). The crossfader also answers the scroll wheel like a fader (sensitivity 1). The thumb travels between the end pickers, inset by half its width at both ends. `Engine::recall` skips a `crossfader` entry of a preset. No `schemaVersion` change: optional additions, as for `keyboard` and `padGrid`.

### 4.9 `valueDisplay` — V1 (REQ-CTRL-010)

Shows the received value as text; no touch. Channels: `value` (`continuous`), input only.

| Key | JSON type | Default | Constraints | Rel. | Brief |
|---|---|---|---|---|---|
| `label` | string | `""` | 0–64 chars (caption) | V1 | B1 |
| `displayMin` | number | `0` | ±1 000 000; ≠ `displayMax` | V1 | B6 |
| `displayMax` | number | `127` | ±1 000 000 | V1 | B6 |
| `decimals` | integer | `0` | 0–4 | V1 | B5 |
| `unit` | string | `""` | 0–8 chars | V1 | B5 |
| `defaultValue` | number | `0` | 0–1 | V1 | B7 |

Style: `color`, `font`, `align` (`center` \| `right`, V1). The value is always shown; there is no `showValue`.

### 4.10 `led` — V1 (REQ-CTRL-011)

Light state of the received value; no touch. Channels: `value` (`continuous`), input only. Lit when `v ≥ 0.5`.

| Key | JSON type | Default | Constraints | Rel. | Brief |
|---|---|---|---|---|---|
| `label` | string | `""` | 0–64 chars | V1 | B1 |
| `defaultValue` | number | `0` | 0–1 | V1 | B7 |

Style: `color`, `font`, `variant` (`round` \| `square`), `dimmable` (boolean, default `false`: lamp brightness follows `v`).

### 4.11 `meter` — V1 (REQ-CTRL-012)

Level of the received value; no touch. Channels: `value` (`continuous`), input only. Orientation follows the placement's aspect ratio.

| Key | JSON type | Default | Constraints | Rel. | Brief |
|---|---|---|---|---|---|
| `label` | string | `""` | 0–64 chars | V1 | B1 |
| `displayMin` | number | `0` | ±1 000 000; ≠ `displayMax` | V1 | B6 |
| `displayMax` | number | `127` | ±1 000 000 | V1 | B6 |
| `decimals` | integer | `0` | 0–4 | V1 | B5 |
| `unit` | string | `""` | 0–8 chars | V1 | B5 |
| `defaultValue` | number | `0` | 0–1 | V1 | B7 |
| `invert` | boolean | `false` | | V1 | B9 |
| `curve` | string | `"linear"` | curve set | V1 | B10 |

Style: `color`, `showValue` (default `false`), `font`, `variant` (`continuous` \| `segmented`), `colorMode` (`single` \| `zones`).

### 4.12 `label` — MVP (REQ-CTRL-013)

Static text. No channels, no bindings.

| Key | JSON type | Default | Constraints | Rel. | Brief |
|---|---|---|---|---|---|
| `text` | string | `"Label"` | 0–1000 chars; `\n` breaks lines | MVP | B1 |

Style: `color` (absent = `color.text.primary`), `font` (MVP for this type, REQ-CFG-025; default `type.size.md`, `type.weight.medium`), `align` (`left` \| `center` \| `right`, default `left`, MVP, REQ-CFG-025).

### 4.13 `divider` — V1 (REQ-CTRL-014)

Separator line, horizontal when the placement is at least as wide as it is tall. No channels, no props, no bindings. Style: `variant` (`hairline` \| `heavy`).

### 4.14 `group` — MVP (REQ-CTRL-015)

Container. No channels, no bindings. Holds `children` (§6.3). Moving or deleting a group moves or deletes its children.

| Key | JSON type | Default | Constraints | Rel. | Brief |
|---|---|---|---|---|---|
| `label` | string | `""` | 0–64 chars; the group title | MVP | B1 |

Style: `font`, `variant` (`filled` MVP default; `outlined`, `plain` V1).

### 4.15 `pageSelector` — V1 (REQ-CTRL-016)

Row or column of tabs, one per page of the project in `pages` order; tapping a tab switches page. No channels, no props, no bindings. Style: `color`, `font`.

---

## 5. Binding and message reference

A binding connects one value channel of a control to one MIDI message definition (PRD glossary). A control may have any number of bindings, and a channel may have several (REQ-MAP-006). The JSON fields below are the contract; MIDI_SPEC.md defines the wire encoding, value conversion, rounding, deduplication, feedback and learn behaviour for each message type.

### 5.1 Binding object

| Key | Type | Req. | Default | Constraints | Meaning | Rel. |
|---|---|---|---|---|---|---|
| `id` | id | yes | — | unique within the control | Binding identity; runtime send state and the monitor refer to it. | MVP |
| `source` | string | yes | — | a value channel of the control type (S per type; `E_SOURCE_UNKNOWN`) | Which value channel the binding carries. Not called "channel": that word means the MIDI channel. | MVP |
| `direction` | string | yes | — | `out` \| `in` \| `inout` (S); display-only types: `in` (S per type; `E_DIRECTION_INVALID`); `sysex` messages: `out` (S); event messages: `out` (`E_DIRECTION_INVALID`) | `out` sends changes; `in` applies matching incoming messages (feedback); `inout` both (REQ-MAP-002). | MVP |
| `outputPort` | id | no | `defaults.port` | a declared port (`E_REF_PORT`); not allowed with `direction: "in"` (S) | Logical port the message is sent to (REQ-CFG-024). | V1 (absent in MVP files) |
| `inputPort` | id | no | `defaults.port` | a declared port; not allowed with `direction: "out"` (S) | Logical port incoming messages must arrive on (REQ-CFG-023). | V1 (absent in MVP files) |
| `message` | object §5.3 | yes | — | discriminated on `message.type` (S) | The MIDI message definition. | MVP |
| `range` | object | no | full range of the message (§5.3) | `min`, `max` integers, both required (S); within the message resolution (S for 7-bit types; `E_RANGE_RESOLUTION`); not allowed for event messages or with `relative` (S, `E_RANGE_NOT_ALLOWED`) | Raw MIDI values for `v = 0` (`min`) and `v = 1` (`max`) (REQ-MAP-007). `min > max` reverses the mapping. | MVP |
| `relative` | object §5.4 | no | absent | message type `cc` only (S); `continuous` sources of touch-operable controls only (`E_RELATIVE_INVALID`) | Relative encoder mode (REQ-MAP-005). | V1 |
| `maxRate` | integer | no | absent (unlimited) | 1–1000 (S); not with `direction: "in"` (S); not on a `note` message or an event message (`programChange` with `program`, `sysex` without placeholders, `realtime`) (S, `E_NOT_ALLOWED`): note messages are never delayed or merged (MIDI_SPEC.md), and an event message is sent once per press | Maximum messages per second for this binding (REQ-MAP-009). | V1 |

**Port resolution.** The effective output port is `outputPort` or else `defaults.port`; the effective input port is `inputPort` or else `defaults.port`. **Channel resolution.** The effective MIDI channel is `message.channel` or else `defaults.channel`. Both resolutions happen when `mapping` compiles the project; changing a default re-targets every binding that relies on it.

### 5.2 Keyboard binding form

Bindings of a `keyboard` or `padGrid` control (source `notes`) are restricted by the schema to:

| Key | Allowed |
|---|---|
| `id`, `direction`, `outputPort`, `inputPort` | As §5.1 |
| `source` | const `"notes"` |
| `message` | `{ "type": "note", "channel"?: 1–16 }` — no `note` field |
| `range` | Velocity range, `min` and `max` 0–127 |
| `relative`, `maxRate` | Not allowed |

### 5.3 Message types

`message.type` selects the shape. Every message object is closed. `channel` is optional in every channel message and defaults to `defaults.channel`.

| `type` | Fields (all integers unless stated) | Default `range` | Value or event | Rel. | Req. |
|---|---|---|---|---|---|
| `note` | `channel` 1–16 (opt.), `note` 0–127 (req.) | 0–127 | value: note on with the mapped value as velocity when the source leaves 0, note off when it returns to 0 | MVP | REQ-MIDI-004 |
| `cc` | `channel` (opt.), `controller` 0–127 (req.) | 0–127 | value | MVP | REQ-MIDI-002 |
| `cc14` | `channel` (opt.), `controller` 0–31 (req.; MSB controller, LSB is `controller + 32`) | 0–16383 | value | V1 | REQ-MIDI-003 |
| `programChange` | `channel` (opt.), `program` 0–127 (opt.) | 0–127 | without `program`: value (program = mapped value); with `program`: event (that program is sent) | MVP | REQ-MIDI-005 |
| `pitchBend` | `channel` (opt.) | 0–16383 (8192 = centre) | value | MVP | REQ-MIDI-006 |
| `channelPressure` | `channel` (opt.) | 0–127 | value | MVP | REQ-MIDI-007 |
| `polyPressure` | `channel` (opt.), `note` 0–127 (req.) | 0–127 | value | V1 | REQ-MIDI-008 |
| `nrpn` | `channel` (opt.), `parameter` 0–16383 (req.), `resolution` `7` \| `14` (opt., default `14`) | 0–127 or 0–16383 per `resolution` | value | V1 | REQ-MIDI-009 |
| `rpn` | `channel` (opt.), `parameter` 0–16383 (req.), `resolution` `7` \| `14` (opt., default `14`) | as `nrpn` | value | V1 | REQ-MIDI-010 |
| `sysex` | `data`: array of 1–512 items, each an integer 0–127 or a placeholder string `"value"`, `"valueMsb"`, `"valueLsb"` (req.) | 0–127 with `value`; 0–16383 with `valueMsb` + `valueLsb` | value if `data` has placeholders, else event; `direction` `out` only | V1 | REQ-MIDI-011 |
| `realtime` | `command`: `start` \| `continue` \| `stop` (req.) | — (`range` not allowed) | event | V1 | REQ-MIDI-013 |

**Value and event messages.** A value message carries the mapped value of `source`. An event message carries none: it is sent when the source changes from 0 to a value above 0 (a press), never on release. Event messages require `direction: "out"`.

**SysEx `data`.** The bytes between `F0` and `F7`, manufacturer id included; the encoder adds `F0` and `F7`. Placeholder rules (`E_SYSEX_TEMPLATE`): either no placeholder, or exactly one `"value"`, or exactly one `"valueMsb"` and exactly one `"valueLsb"`. Example: `[67, 16, 76, 2, 1, 0, "value"]`. A `sysex` binding is output only (`direction: "out"`, S); received SysEx is shown in the monitor and never sets a control value (REQ-MIDI-012).

**Note on and note off.** A `note` binding sends note on when the source value leaves 0, with the mapped value as velocity (at least 1), and note off when the source value returns to 0, whatever `range` says. `range` maps the velocity only; a reversed range reverses the velocity mapping. Incoming note off, or note on with velocity 0, sets the value to 0; note on with a velocity above 0 sets the inverse-mapped value (MIDI_SPEC.md §6.1).

**Range and resolution** (`E_RANGE_RESOLUTION`): `note`, `cc`, `programChange`, `channelPressure`, `polyPressure`, `nrpn`/`rpn` with `resolution: 7`, and SysEx with `"value"`: 0–127. `cc14`, `pitchBend`, `nrpn`/`rpn` with `resolution: 14`, and SysEx with `"valueMsb"`/`"valueLsb"`: 0–16383.

**Compatibility of source kinds and messages** (`E_MESSAGE_INCOMPATIBLE`):

| Source kind | Allowed message types |
|---|---|
| `continuous`, `binary`, `gate` | All except the keyboard form |
| `noteEvents` | Keyboard form of `note` only (§5.2) |

### 5.4 Relative mode — V1

Present only on `cc` bindings of `continuous` sources of knob, encoder, fader and `xyPad` (REQ-MAP-005). The binding then sends and receives increments instead of absolute values; `range` is not allowed.

| Key | Type | Req. | Default | Constraints | Meaning |
|---|---|---|---|---|---|
| `mode` | string | yes | — | `twosComplement` \| `signMagnitude` \| `binaryOffset` | Encoding of the increment in the 7-bit data byte; bit patterns are defined in MIDI_SPEC.md. |
| `stepsPerRange` | integer | no | `128` | 1–16384 | Number of unit increments that move `v` across its full range. |

### 5.5 Binding examples

```json
{ "id": "volume", "source": "value", "direction": "inout",
  "message": { "type": "cc", "channel": 2, "controller": 7 } }

{ "id": "kick", "source": "value", "direction": "out",
  "message": { "type": "note", "channel": 10, "note": 36 }, "range": { "min": 0, "max": 100 } }

{ "id": "preset-5", "source": "value", "direction": "out",
  "message": { "type": "programChange", "program": 5 } }

{ "id": "cutoff-hr", "source": "value", "direction": "inout", "outputPort": "synth", "inputPort": "synth",
  "message": { "type": "nrpn", "parameter": 1029, "resolution": 14 }, "range": { "min": 0, "max": 16383 } }

{ "id": "jog", "source": "value", "direction": "inout",
  "message": { "type": "cc", "controller": 60 }, "relative": { "mode": "twosComplement", "stepsPerRange": 256 } }
```

---

## 6. Layout variants and placements

### 6.1 `layoutVariants[]`

A layout variant is a named canvas declared once per project; every page stores its placements for it (PRD glossary, plan K5). MVP files have exactly one variant; V1 adds variants for phone, tablet and desktop (REQ-LAYOUT-014, REQ-LAYOUT-015).

| Key | Type | Req. | Default | Constraints | Meaning | Rel. |
|---|---|---|---|---|---|---|
| `id` | id | yes | — | unique among variants | Key of `pages[].layouts`. | MVP |
| `name` | string | yes | — | 1–100 chars | Shown in the editor's variant switcher. | MVP |
| `canvas.width`, `canvas.height` | integer | yes | — | 64–16384 (S) | Canvas size in logical points (REQ-LAYOUT-013). | MVP |
| `fit` | string | no | `"contain"` | `contain` \| `stretch` (S) | `contain`: uniform scale `min(sx, sy)`, centred, remaining area in `color.surface.base` (REQ-LAYOUT-004). `stretch`: each axis scaled independently (REQ-LAYOUT-005). | MVP |
| `grid.size` | integer | no | `8` | `4` \| `8` \| `16` \| `24` (S; DESIGN_SYSTEM.md `editor.grid.stepOptions`) | Editor grid spacing in pt (REQ-EDIT-005). With one variant this is the per-project grid. | MVP |
| `grid.snap` | boolean | no | `true` | | Snap to the grid while moving and resizing (REQ-EDIT-006). | MVP |
| `match.deviceClass` | array of string | no | any | unique items of `phone`, `tablet`, `desktop` | Device classes this variant is meant for. | V1 |
| `match.orientation` | array of string | no | any | unique items of `portrait`, `landscape` | Orientations this variant is meant for. | V1 |

`grid` is all-or-nothing: if present, both `size` and `snap` are required.

**Variant selection** (`layout`, V1): the first variant in array order whose `match` accepts the current device class and orientation (an absent list accepts any value); if none matches, the first variant. Selection is re-evaluated on orientation change and window resize. In Edit Mode the user may pick any variant to edit.

### 6.2 `pages[].layouts` and placements

```
"layouts": {
  "<variantId>": {
    "placements": {
      "<controlId>": { "x": 16, "y": 64, "width": 88, "height": 106 }
    }
  }
}
```

| Object | Key | Type | Req. | Constraints | Meaning | Rel. |
|---|---|---|---|---|---|---|
| layout | `placements` | object | yes | keys are control ids of this page, including nested children (`E_REF_CONTROL`) | Placement per control. | MVP |
| placement | `x`, `y` | integer | yes | 0–16384 (S) | Top-left corner in pt, relative to the canvas, or to the container for a child. | MVP |
| placement | `width`, `height` | integer | yes | 1–16384 (S) | Size in pt (REQ-CFG-004). | MVP |

Rules:

| Rule | Behaviour | Code |
|---|---|---|
| Missing placement | A control without a placement in a variant is not shown, not hit-tested and sends nothing from touch in that variant. Its bindings still receive feedback and its value is kept. | `W_CONTROL_UNPLACED` if it has no placement in any variant |
| Bounds | A top-level placement lies inside the canvas: `x + width ≤ canvas.width`, `y + height ≤ canvas.height`. A child lies inside its container's placement size. | `E_PLACEMENT_OUT_OF_BOUNDS` |
| Container missing | A child may be placed in a variant only if its container is placed in that variant. | `E_PLACEMENT_PARENT_MISSING` |
| Minimum size | A placement smaller than the type's minimum (DESIGN_SYSTEM.md §7.5) loads, and the editor marks it (REQ-LAYOUT-012). | `W_PLACEMENT_BELOW_MINIMUM` |
| Overlap | Allowed. Draw order is array order; the hit test takes the topmost control. | — |
| Missing layout | A page without a key for a variant has no placements in it. | `W_PAGE_LAYOUT_MISSING` |

### 6.3 Containers

- Only `group` has `children`. Groups may nest up to depth 8 (a top-level control has depth 1).
- A child's placement is relative to the container's top-left corner, in the same variant. Moving a group moves its children without changing their placements.
- Draw order: the group, then its children in array order, then the next sibling of the group. Hit testing runs in reverse.
- Placements of all controls of a page, nested or not, live in the one flat `placements` map of that page and variant, which works because control ids are project-unique.
- Deleting a group deletes its children, their placements in every variant, their preset entries and their runtime values (REQ-CTRL-015).

---

## 7. Theme and style

All token names and values are owned by DESIGN_SYSTEM.md; this section fixes only the JSON keys.

### 7.1 `theme`

| Key | Type | Req. | Default | Constraints | Meaning | Rel. |
|---|---|---|---|---|---|---|
| `baseTheme` | string | yes | — | const `"builtin.dark"` (S) | Theme the overrides apply to (DESIGN_SYSTEM.md §13). | MVP |
| `id` | id | no | absent | | Identity of a custom theme when copied between projects. | V1 |
| `name` | string | no | absent | 1–100 chars | Custom theme name. | V1 |
| `colors` | object | no | `{}` | keys: `color.*` token names (pattern S); values `#RRGGBB` or `#RRGGBBAA` (S) | Overrides of semantic colour tokens (DESIGN_SYSTEM.md §5.1). A well-formed but unknown token is ignored (`W_THEME_UNKNOWN_TOKEN`). | V1 |
| `palette` | object | no | `{}` | keys: palette slot names (S); values `#RRGGBB` (S) | Overrides of slot base colours; `dim`, `bright`, `onColor` are derived (DESIGN_SYSTEM.md §5.3). | V1 |
| `typeface` | string | no | `"system"` | 1–100 chars | Family name or `system`. Missing family falls back to the system typeface with an editor warning. | V1 |

Primitives, geometry, spacing, motion and component tokens cannot be overridden; the schema has no key for them.

Palette slots: `red`, `orange`, `amber`, `yellow`, `lime`, `green`, `teal`, `cyan`, `blue`, `indigo`, `violet`, `magenta`, `white`, `gray`.

### 7.2 `style`

| Key | Type | Default | Values | Rel. | Types |
|---|---|---|---|---|---|
| `color` | string | `"palette.amber"` (`label`: `color.text.primary`) | `palette.<slot>` (MVP) or `#RRGGBB` (V1) | MVP / V1 | all except `divider`, `group` |
| `showValue` | boolean | per type (§4) | | MVP | knob, encoder, fader, xyPad, drumPad, meter |
| `font` | object | per control size class (DESIGN_SYSTEM.md §6.4) | `size`: `type.size.2xs` … `type.size.3xl`; `weight`: `type.weight.regular` \| `type.weight.medium` \| `type.weight.semibold`; `family`: string or `system`. All optional. | V1 (MVP for `label`, REQ-CFG-025) | all except keyboard, divider |
| `icon` | string | absent | icon ids of DESIGN_SYSTEM.md §10.3 | V1 | button, drumPad |
| `variant` | string | first value | fader `cap` (default; `bar` read as `cap`); button `button` \| `switch`; led `round` \| `square`; meter `continuous` \| `segmented`; divider `hairline` \| `heavy`; group `ruled` \| `filled` \| `outlined` \| `plain` | V1 (group `ruled` and `filled` MVP) | listed types |
| `fillOrigin` | string | `"start"` | `start` \| `center` | fader, knob (bipolar; built on the fast track) | fader, knob |
| `align` | string | label `"left"`, valueDisplay `"center"` | label `left` \| `center` \| `right`; valueDisplay `center` \| `right` | label MVP (REQ-CFG-025), valueDisplay V1 | label, valueDisplay |
| `colorMode` | string | `"single"` | `single` \| `zones` | V1 | meter |
| `dimmable` | boolean | `false` | | V1 | led |

The schema gives each control type its own closed `style` object. A key that no control type defines is `E_UNKNOWN_KEY` in stage 1, because `model::Style` has no member for it. The app checks the remaining keys in stage 2b against the type's descriptors: a key the type does not declare is `E_UNKNOWN_KEY`, a value outside the declared values is `E_ENUM` or `E_PATTERN` (§11).

---

## 8. Presets — V1

A preset is a named snapshot of control values stored in the project (REQ-DATA-009, REQ-DATA-010). MVP files have `"presets": []` or no `presets` key; an MVP build keeps presets it reads, does not offer them, and writes them back unchanged (§10.4).

| Key | Type | Req. | Constraints | Meaning |
|---|---|---|---|---|
| `id` | id | yes | unique among presets | Preset identity. |
| `name` | string | yes | 1–100 chars | Shown in the preset list. |
| `values` | object | yes | keys: control ids of the project (`E_REF_CONTROL`); values: objects mapping a source name to a number 0–1, at least one entry (S) | Stored channel positions per control (before `invert`, see below). |

Rules:

- A preset may cover any subset of controls; recall sets exactly the covered channels and leaves the others unchanged. Whether and how recall sends MIDI is defined in MIDI_SPEC.md.
- Only **persistent channels** may appear (`E_PRESET_SOURCE`): `value` of knob, encoder and fader; `x` and `y` of `xyPad`; `value` of a button whose `behavior` is `toggle`. Gate and note-event channels and display-only controls are excluded.
- A `binary` channel's value is exactly 0 or 1 (`E_PRESET_VALUE`). Preset values are `double`; the app writes them with a fraction (`0.0`, `1.0`), and a file may write `0` or `1`.
- Scenes are presets: the slots of a `sceneMorph` control (§4.8b) store and read the ids `preset-1` to `preset-16`, named "Scene A" to "Scene P" (the slot letter); other ids stay as the editor or a file wrote them.
- Storing a preset writes the current values of all continuous persistent channels of all controls (`Engine::snapshot`); toggle buttons are left out by owner decision for now (FAST_TRACK debts); the editor may remove entries afterwards.
- Preset values are the stored channel positions, before `invert` (as the engine's value store holds them), not the post-invert `v`; turning `invert` on later mirrors a recalled scene.
- Deleting a control (or its page) removes its preset entries (`model::withoutControl`, `DeletePageCommand`). Presets are written by `StorePresetCommand` and `DeletePresetCommand` (`editing`); `Engine::recall` applies a preset and `Engine::snapshot` captures the values to store. `StorePresetCommand` rejects an id outside `^[A-Za-z0-9_-]{1,64}$` (`E_PATTERN`), an entry without channels (`E_TYPE`) and a control listed twice (`E_DUPLICATE_ID`).

```json
"presets": [
  { "id": "unity", "name": "Unity",
    "values": { "vol-1": { "value": 0.787 }, "mute-1": { "value": 0.0 }, "filter-xy": { "x": 1.0, "y": 0.0 } } }
]
```

---

## 9. Runtime state file and device-local settings

Neither file has a published JSON Schema. Both are closed JSON objects in UTF-8 with the conventions of §1, written atomically (temporary file, then rename; REQ-DATA-015) on the `Scheduler` background worker, never on the MIDI input thread. Both are read and written by `storage`: the runtime state file through the `RuntimeStateStore` port (`FileRuntimeStateStore`), the settings file through the `SettingsStore` port (`FileSettingsStore`, `std::filesystem` plus the JSON library), with the value type `storage::DeviceSettings`. The rename protects a file against termination of the process during a write; durability across sudden power loss is not guaranteed (RISKS.md U29). `storage` persists the settings as data and does not interpret endpoints; `application` loads them through `SettingsStore` and turns them into the port map for `routing`.

### 9.1 Runtime state file — MVP

One file per project per device: `<AppPaths::stateDirectory()>/<projectId>.state.json` (REQ-DATA-024).

```json
{
  "format": "midisurface.state",
  "schemaVersion": 1,
  "projectId": "example-mixer",
  "savedAt": "2026-12-20T20:15:03Z",
  "currentPage": "mixer",
  "values": {
    "vol-1": { "value": 0.787 },
    "mute-1": { "value": 1 },
    "filter-xy": { "x": 0.25, "y": 0.9 }
  }
}
```

| Key | Type | Req. | Meaning |
|---|---|---|---|
| `format` | string | yes | const `"midisurface.state"` |
| `schemaVersion` | integer | yes | `1` |
| `projectId` | id | yes | Must equal the project's `id`; otherwise the file is ignored. |
| `savedAt` | string | yes | RFC 3339 date-time. |
| `currentPage` | id | no | Last page shown. Unknown id → first page. |
| `values` | object | yes | Channel values `v` of persistent channels (§8), keyed by control id then source. |

**Written:** at most 2 s after the last value change while values keep changing, on page switch, when the project is closed and before the app is suspended. A fader move therefore never touches the project file.

**Read:** when the project is opened, after the project is loaded and validated. The state file is a cache, not a document: any problem (unreadable, invalid JSON, other `format`, newer or older `schemaVersion`, wrong `projectId`) discards the whole file with a log entry and the defaults of §4 are used; it never blocks opening the project. Entries for unknown controls or sources and values for non-persistent channels are ignored and dropped at the next write. Values outside [0, 1] are clamped; binary values are rounded to 0 or 1.

`octaves` (optional, fast track): object, control id → integer octave shift of a `keyboard` or bank shift of a `padGrid` (−10 to 10, clamped further so every key or pad stays within 0–127); only non-zero shifts are written. A build without this key discards a file that has it (the file is a cache).

**Precedence of initial values:** runtime state, else the control's `defaultValue` (`defaultX`/`defaultY`), else 0. Gate and note-event channels always start at 0 / no notes.

**Lifecycle:** deleted with the project; not copied by duplicate (REQ-DATA-018); not exported or imported.

### 9.2 Device-local settings — MVP

One file per device: `<settings directory>/settings.json`. The settings directory comes from the `AppPaths` port; the composition root (`app`) passes it to `FileSettingsStore` when constructing it.

```json
{
  "format": "midisurface.settings",
  "schemaVersion": 1,
  "defaultEndpoints": {
    "input":  { "identifier": "1234567", "name": "IAC Driver Bus 1" },
    "output": { "identifier": "1234568", "name": "IAC Driver Bus 1" }
  },
  "projects": {
    "example-mixer": {
      "ports": {
        "main": {
          "input":  { "identifier": "-998877", "name": "USB MIDI Interface" },
          "output": null
        }
      }
    }
  },
  "preferences": { "networkSessionEnabled": false, "haptics": true, "repeatTempo": 120 }
}
```

| Key | Type | Req. | Meaning | Rel. |
|---|---|---|---|---|
| `format` | string | yes | const `"midisurface.settings"` | MVP |
| `schemaVersion` | integer | yes | `1` | MVP |
| `defaultEndpoints.input`, `.output` | endpoint ref or `null` | yes | Endpoints assigned to a logical port that has no mapping on this device yet (first open of an imported project, every new project). `null` means All devices (MIDI_SPEC.md §12.6). | MVP |
| `projects` | object | yes | Keyed by project id. | MVP |
| `projects.<id>.ports` | object | yes | Keyed by logical port id; value `{ "input": ref \| null, "output": ref \| null }` (REQ-CONN-011, REQ-CONN-012). | MVP |
| `preferences` | object | yes | Application preferences; the keys below (UI_UX_SPEC.md §9.4). It is optional and takes its default when absent; any other key makes the file invalid. New keys are added only with a settings `schemaVersion` bump. | MVP |
| `preferences.seededProjects` | array of strings | no (absent: not recorded yet) | Ids of the built-in projects already seeded into the library (`"midi-mixer"`, `"live-set"`, `"reason"`; UX-LIB-18); each is seeded once ever, so a deleted one does not return. Absent: a library that has projects counts as having `"midi-mixer"`. Fast track. | MVP |
| `preferences.networkSessionEnabled` | boolean | no (default `false`) | The network MIDI session is enabled at launch and re-asserted on resume. Ignored on platforms where the network session is unavailable; the value is kept. | MVP |
| `preferences.haptics` | boolean | no (default `true`) | Haptic feedback on (iPhone only; the Settings switch is shown where the port is available). Fast track (perform round 2). | MVP |
| `preferences.repeatTempo` | integer | no (default `120`) | Tempo in BPM of the drum-grid beat repeat when no MIDI clock arrives; the facade clamps to 20–300. Fast track (perform round 2). | MVP |

**All devices** is the endpoint ref `{ "identifier": "*", "name": "All devices" }` (MIDI_SPEC.md §12.6); in `projects.<id>.ports` a `null` still means None. The schema is unchanged (no new key, `schemaVersion` stays 1, no migration): an older build reads the ref as an endpoint that is never listed. The last network peer (MIDI_SPEC.md §12.7) is not part of this file; the Apple adapter keeps it in the platform's user defaults.

**Endpoint ref:** `{ "identifier": string, "name": string }`. `identifier` is the system identifier as text (on CoreMIDI the decimal `kMIDIPropertyUniqueID`); `name` is the display name at the time of mapping. Re-matching when an endpoint appears: first by identifier, then by name (REQ-CONN-016, plan K4); a match by name updates the stored identifier. A port whose endpoint is missing stays mapped and is shown as disconnected (REQ-CONN-017).

**Written:** immediately after the user changes a mapping, the default endpoints or a preference, and when re-matching by name updates an identifier. **Read:** at start-up. The file is invalid if it is not well-formed JSON, has another `format` or a newer `schemaVersion`, contains a key not listed above, or has a value of the wrong type (for example a non-boolean `networkSessionEnabled`). An unreadable or invalid file is renamed to `settings.invalid.json`, the user is told once, and empty settings are used. Entries for a deleted project are removed. Duplicating a project copies its `ports` entry under the new id.

### 9.3 Exchange folder and ledger — AUv3 mode (fast track)

On iOS the app and its AUv3 plugin cannot see each other's sandbox, so the library has two replicas
kept equal by a sync run by the app (`storage::syncExchange`; design `auv3-design.md` §4). No project
JSON field changes.

```
<App Group container>/Exchange/
    Projects/<projectId>.midisurface    the plugin's library (E): same file format as the app's
    .lock                               flock file; held only for one sync pass or one plugin save
<App Group container>/Plugin/
    Settings/settings.json              plugin settings (same format as 9.2), shared by all instances, last writer wins; `seededProjects` lists the built-ins as already seeded because the app seeds them
    State/                              runtime values per project id (same format as 9.1), not synced; instances of one project share the values last saved
    Projects/, Logs/                    created by `JuceAppPaths(root)`, unused in shared mode (the library is Exchange/Projects)
Documents/MidiSurface/State/exchange-ledger.json    the ledger (L), app side only
```

When the App Group container is unavailable (the path is empty) the plugin keeps its library, settings and
state in its own appex container with the built-ins seeded there, nothing is synced, and Settings shows
"Library not shared with the app".

**Ledger** `exchange-ledger.json`: `{ "version": 1, "hashes": { "<projectId>": "<hex>" } }`. The value
is the FNV-1a 64-bit hash of the project file's bytes (lower-case hex, no leading zeros) as it was on
both sides after the last sync. An id that is not listed was missing on both sides. A side counts as
changed when its file's hash differs from the listed one (a missing file counts as "not listed").
It is written last in a pass, through a temp file and a rename. A missing, unreadable or invalid
ledger is read as empty: equal files merge, differing files become a conflict copy, and no deletion
propagates in that pass.

**Merge** per id, first matching row: both sides equal → only the ledger is set; one side changed →
it overwrites the other (a deletion included); both changed → A keeps the id and E's version is
written to both sides under a new id with the name `"<name> (AUM)"`; a deletion against an edit
restores the edit. A project open in the app is skipped until it is closed.

**Guards.** A replica that looks reset (a folder missing or unlistable, or empty while the ledger lists two
or more projects) makes the pass behave like a lost ledger: copies and merges, no deletions. An unreadable file
is skipped and reported. A conflict whose E file cannot be decoded is skipped and retried every pass.
Plugin writes go through `GuardedProjectRepository` under the lock: a save whose base no longer matches the file
writes a copy named `"<name> (AUM)"` under a new id; a missing file is re-created under its id; a stale remove is
refused (`storage.exchange.remove_stale`).

### 9.4 AUv3 session blob (fast track)

Each plugin instance stores its state in the host session (`getStateInformation`). The blob is binary,
little-endian, with a 24-byte header, then the project JSON:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | magic `MSAU` |
| 4 | 4 | `version` (u32, 1) |
| 8 | 4 | `page` (u32, index of the current page) |
| 12 | 4 | `flags` (u32; bit 0: `base` is present) |
| 16 | 8 | `base` (u64: FNV-1a-64 of the project's file in the exchange folder as this instance last loaded or saved it) |
| 24 | rest | canonical project JSON (`ProjectCodec::encode`, §3.8); empty: the library was shown |

Restore decodes and validates the project first, then `noteBase(id, base)`, then opens it in Performance Mode and
sets the page; it never writes to the library, so a session plays its embedded copy until the user edits it (a
deleted project comes back under its old id, a changed one is saved as an "(AUM)" copy). After a guarded save
redirected into a copy, the blob carries the copy's id and name. A blob that cannot be read (wrong magic, a
future version, truncated or invalid JSON) is kept byte for byte in the host session. No project JSON field changes.

---

## 10. Versioning and migration

### 10.1 Load pipeline

```
bytes -> UTF-8 / size check -> JSON parse (duplicate keys rejected)                      stage 0, storage
      -> read "format" and "schemaVersion"
      -> version > supported?  -> E_VERSION_NEWER (file untouched, REQ-DATA-023)
      -> version < supported?  -> Migrator: v -> v+1 -> ... -> current   (pure JSON functions)
      -> structural check, type-independent (current version)                           stage 1, storage
      -> model factories build the typed Project (Project::create)                      stage 2a, model
      -> registry::validate(project, registry): every per-type rule                     stage 2b, registry
```
```

Migration runs on JSON before the typed model exists (plan K3), so the model and codec only ever know the current version. A migrated project is written back in the current version by the next autosave; the original file is first copied to `<projectId>.v<old>.bak` beside it (§1), so an upgrade is never destructive (REQ-DATA-022).

### 10.2 Migrations

- A migration is a pure function `JSON(vN) → Result<JSON(vN+1), Error>` inside `storage`, registered in an ordered table indexed by `N`. It has no I/O and does not consult the registry or the clock.
- Migrations are total: every file valid against schema vN produces a file valid against schema vN+1, or a specific `E_MIGRATION_FAILED` error naming the path that cannot be converted.
- Each migration has fixture tests: input files of version N and the expected output; and the whole chain is tested from every historical version to the current one (TESTING.md).
- A migration that drops information adds a warning (`W_MIGRATION_LOSSY`) naming the path.

### 10.3 Compatibility rules for future schema changes

1. **Every change to the project format increments `schemaVersion`.** Because unknown keys are errors, even an added optional key would make older builds reject newer files, so there are no "minor" changes.
2. An older build refuses a newer file (`E_VERSION_NEWER`); there is no forward compatibility and no partial loading.
3. A newer build opens every older version through the migration chain; no migration is ever removed.
4. A key, enum value or id that has been released is never reused with another meaning. A renamed key is migrated, not aliased.
5. A changed default is a format change: the migration writes the old default explicitly where the key was absent.
6. A new control type, message type, property, style key or enum value is a format change that needs a schema version bump, a new schema file and an empty or trivial migration.
7. Each version's schema is published at `docs/schema/` with `$id` `https://midisurface.app/schema/project/<N>`; the file for version N never changes after release.
8. The app writes only the current version; it does not export to older versions.
9. Design tokens renamed in DESIGN_SYSTEM.md stay valid for one schema version and are rewritten by the next migration (DESIGN_SYSTEM.md §3.2).
10. The runtime state and settings files have their own `schemaVersion`. The state file is discarded on any version mismatch; the settings file is migrated version by version by `FileSettingsStore`, following rules 3–5.

### 10.4 Release labels and older builds

The schema covers V1 features from version 1. Rule: **a build opens a file only if it implements everything the file uses.** Ignoring a property would make the surface behave differently from what its author built, and preserving fields the typed model cannot represent would need a second, untyped data path. An MVP build therefore behaves as follows:

| Content | MVP build behaviour |
|---|---|
| Control type its registry does not contain (e.g. `encoder`) | `E_TYPE_NOT_SUPPORTED` (stage 2b, `registry::validate`); the file is not opened. |
| Message type it does not implement (e.g. `cc14`) | `E_MESSAGE_NOT_SUPPORTED` (stage 1, `storage::ProjectCodec`, because the build's `model` has no `BindingTarget` alternative for it); the file is not opened. |
| Binding field its `model` has no member for: `outputPort`, `inputPort`, `relative`, `maxRate` (all labelled V1, §5.1) | `E_FEATURE_NOT_SUPPORTED` (stage 1, `storage::ProjectCodec`), path names the key; the file is not opened. |
| Property or style key its descriptors do not declare (e.g. `steps`, `curve`, `style.font` outside `label`, `style.icon`, `style.fillOrigin` on a type that does not declare it (fader does), fader `variant`) | `E_UNKNOWN_KEY` (stage 2b, `registry::validate`), the same code as a misspelt key: no build tells a key of a later release from a misspelt one. The file is not opened. |
| Property or style value its descriptors do not allow (e.g. group `variant` `outlined`, a custom `#RRGGBB` colour, curve `exponential`) | `E_ENUM` or `E_PATTERN` (stage 2b, `registry::validate`); the file is not opened. |
| Several logical ports | Loaded and preserved. The connection screen shows and maps only `defaults.port`; MVP bindings all use it. The other ports are not shown and are written back unchanged. No issue. |
| Several layout variants | Loaded and preserved. The MVP build displays and edits the first variant in `layoutVariants` order, always; the others are written back unchanged. No issue. |
| Presets | Loaded and preserved; not listed or recallable in MVP. No issue. |
| Theme keys other than `baseTheme` (`id`, `name`, `colors`, `palette`, `typeface`) | Represented by `design::Theme` and applied (DESIGN_SYSTEM.md §13: MVP structure, V1 editing); not editable in MVP. No issue. |

### 10.5 Worked example: a hypothetical migration from version 1 to 2

Suppose version 2 replaces the boolean `style.showValue` with `style.valueText` (`"hidden"` | `"inside"` | `"below"`), keeping version-1 behaviour.

Version 1 input:

```json
{ "id": "pan-1", "type": "knob", "name": "Pan 1",
  "style": { "color": "palette.cyan", "showValue": false } }
```

Version 2 output:

```json
{ "id": "pan-1", "type": "knob", "name": "Pan 1",
  "style": { "color": "palette.cyan", "valueText": "hidden" } }
```

Migration `migrate_1_to_2` (outline; JSON access through the library that `storage` keeps private):

```
migrate_1_to_2(doc):
  require doc.schemaVersion == 1
  for page in doc.pages:
    for control in depthFirst(page.controls):          // includes children
      if "showValue" in control.style:
        control.style.valueText = control.style.showValue ? "inside" : "hidden"
        erase control.style.showValue
      // absent stays absent: the v2 default of valueText per type equals the v1 default of showValue
  doc.schemaVersion = 2
  return doc
```

Tests: a fixture per control type with `showValue` true, false and absent; the mixer example migrated and validated against `project.schema.json` version 2; the chain test from version 1.

---

## 11. Validation

### 11.1 Stages

| Stage | Input | Checks | Implemented by |
|---|---|---|---|
| 0 Read | bytes | size, UTF-8, JSON syntax, duplicate keys, `format`, `schemaVersion`, migration | `storage` |
| 1 Structural | JSON of the current version | The type-independent part of `project.schema.json`: types, required keys, closed objects, enums, ranges, patterns, lengths and conditional rules of the top level, pages, layouts, presets, theme and bindings; for a control only the common keys and their JSON types (`id`, `type` as a string matching `^[a-z][A-Za-z0-9]{0,31}$`, `name`, `props` object, `style` object, `bindings` array with every binding and message checked in full, `children` array). `storage` has no table of control types and never inspects the content of `props`. It maps `style` onto the typed `model::Style`, whose keys are the union of the style keys of all control types (§7.2); any other `style` key is `E_UNKNOWN_KEY` here, while whether a key is allowed for the control's type is a stage-2b rule. Plus `E_MESSAGE_NOT_SUPPORTED` when `message.type` is valid in the format but this build's `model` has no `BindingTarget` alternative for it, and `E_FEATURE_NOT_SUPPORTED` for binding fields the build's `model` has no member for (§10.4) | `storage`, hand-written checks equivalent to that part of the schema (no JSON Schema library is linked, REQ-DEV-007) |
| 2a Document invariants | model values being constructed | Registry-independent rules: ids unique in their scope; references resolve (ports, layout variants, placements to controls, preset values to controls); placement bounds and container placement; nesting depth and control count; range within the message resolution; event messages, `range` and `relative` consistent with the message; SysEx placeholders | `model` factories: value-type factories for local invariants, one project-level factory for cross-references (§12.2) |
| 2b Registry rules | a `model::Project` plus the `ControlTypeRegistry` | Every per-type rule: the type is registered (whether or not the format defines it); `props` and `style` keys and values against the type's descriptors (curve ids against the registered curves); `bindings` only on types with value channels; `children` only on container types; `source` exists for the type; message and `relative` compatible with the source kind; direction allowed for the type; preset channels persistent; minimum sizes | `registry`: one function `validate(const model::Project&, const ControlTypeRegistry&)` (§12.4) |

Every rule is implemented once. `storage` runs stages 0 and 1 on JSON, decodes into model values through the `model` factories (stage 2a), then calls the `registry` validation (stage 2b); a file is accepted only if all stages report no error. `editing` commands build the new document through the same factories and call the same `registry` validation before `DocumentHistory` accepts it. An invalid document therefore cannot exist in memory.

Validation collects all issues (up to 100) instead of stopping at the first; a factory reports every violation it finds, not only the first. Any error rejects the file without loading any part of it (REQ-DATA-026); warnings never block loading. Issues are `foundation::ValidationIssue` values (ARCHITECTURE.md). Every refusal catalogued in §11.2 is a `foundation::Error` of category `validation` whose issue list carries the `E_*` codes; a file of a newer format version is the single issue `E_VERSION_NEWER`. Dotted `Error.code` ids are only for failures outside this catalogue, such as I/O.

**Issue format.** Every issue carries:

| Field | Meaning |
|---|---|
| `severity` | `error` or `warning` |
| `code` | Stable code from §11.2; never renamed or reused. |
| `path` | JSON Pointer (RFC 6901) into the validated document, e.g. `/pages/0/controls/1/children/2/bindings/0/message/controller`. Map keys appear literally: `/pages/1/layouts/tablet/placements/pad-3/width`. For a migrated file the path refers to the migrated document, and the message says so. |
| `message` | English sentence naming the problem and the expected value, e.g. "controller must be 0–127, got 128". |

Model values mirror the JSON structure (pages, controls, children, bindings, maps keyed by id), so `model` factories and the `registry` validation compute the same JSON Pointer paths as stages 0 and 1, without access to the JSON text.

### 11.2 Error and warning codes

| Code | Sev. | Stage | Condition |
|---|---|---|---|
| `E_FILE_UNREADABLE` | error | 0 | The file cannot be read. |
| `E_FILE_TOO_LARGE` | error | 0 | Larger than 16 MiB. |
| `E_ENCODING` | error | 0 | Not valid UTF-8. |
| `E_JSON_SYNTAX` | error | 0 | Not well-formed JSON. |
| `E_DUPLICATE_KEY` | error | 0 | A key appears twice in one object. |
| `E_NOT_A_PROJECT` | error | 0 | `format` missing or not `"midisurface.project"`. |
| `E_VERSION_INVALID` | error | 0 | `schemaVersion` missing or not a positive integer. |
| `E_VERSION_NEWER` | error | 0 | `schemaVersion` greater than this build supports. |
| `E_MIGRATION_FAILED` | error | 0 | A migration step cannot convert the document. |
| `E_TYPE` | error | 1 / 2b `registry` | Wrong JSON type (including a fraction in an integer field). |
| `E_REQUIRED` | error | 1 | Required key missing. |
| `E_UNKNOWN_KEY` | error | 1 / 2b `registry` | Key not defined for this object. In stage 1 also a `style` key outside the union of all types' style keys (§7.2). In stage 2b: a `props` key, or a `style` key of that union, that the type's descriptors do not declare (a misspelt key and a key of a later release alike), `bindings` on a type without value channels, `children` on a type that is not a container. |
| `E_ENUM` | error | 1 / 2b `registry` | Value not among the allowed values or constant (in stage 2b: of a property or style descriptor, including unregistered curve ids). |
| `E_RANGE` | error | 1 / 2b `registry` | Number outside its minimum or maximum. |
| `E_PATTERN` | error | 1 / 2b `registry` | String does not match its pattern (ids, colours, dates, token names). |
| `E_LENGTH` | error | 1 / 2b `registry` | String length or array item count outside its limits. |
| `E_UNIQUE` | error | 1 | Duplicate item in an array that must have unique items. |
| `E_NOT_ALLOWED` | error | 1 | Key forbidden by a conditional rule (e.g. `inputPort` with `direction: "out"`, `maxRate` on a `note` or event message). |
| `E_UNKNOWN_MESSAGE_TYPE` | error | 1 | `message.type` is not one of the 11 message types. |
| `E_DUPLICATE_ID` | error | 2a `model` | Id repeated within its scope (§1). Path points at the second occurrence. |
| `E_REF_PORT` | error | 2a `model` | `defaults.port`, `outputPort` or `inputPort` names no declared port. |
| `E_REF_VARIANT` | error | 2a `model` | A `layouts` key names no layout variant. |
| `E_REF_CONTROL` | error | 2a `model` | A placement key is not a control of that page, or a preset key is not a control of the project. |
| `E_PLACEMENT_OUT_OF_BOUNDS` | error | 2a `model` | Placement extends outside the canvas or its container. |
| `E_PLACEMENT_PARENT_MISSING` | error | 2a `model` | Child placed in a variant where its container is not placed. |
| `E_NESTING_TOO_DEEP` | error | 2a `model` | Group nesting deeper than 8. |
| `E_TOO_MANY_CONTROLS` | error | 2a `model` | More than 1000 controls on one page, children included. |
| `E_TYPE_NOT_SUPPORTED` | error | 2b `registry` | Control type not registered in this build, whether or not the format defines it. |
| `E_MESSAGE_NOT_SUPPORTED` | error | 1 `storage` | Message type valid in the format but without a `BindingTarget` alternative in this build's `model` (an MVP build has only the MVP message types). The editor cannot create such a binding, so `editing` has no such rule. |
| `E_FEATURE_NOT_SUPPORTED` | error | 1 `storage` | Binding field valid in the format but without a member in this build's `model` (an MVP build: `outputPort`, `inputPort`, `relative`, `maxRate`; §10.4); path names the key. |
| `E_PROP_CONSTRAINT` | error | 2b `registry` | A property or style value violates a rule that relates it to another key (`displayMin` = `displayMax`, keyboard notes, `variant: "switch"` without `behavior: "toggle"`). |
| `E_SOURCE_UNKNOWN` | error | 2b `registry` | `source` is not a value channel of the control type. |
| `E_DIRECTION_INVALID` | error | 2a `model` / 2b `registry` | Event message with `in`/`inout` (model), or display-only control with `out`/`inout` (registry). |
| `E_MESSAGE_INCOMPATIBLE` | error | 2b `registry` | The binding's `model::BindingValueKind` is not accepted by the source's channel (§5.3, §12.4). |
| `E_RANGE_RESOLUTION` | error | 2a `model` | `range.min` or `range.max` exceeds the message resolution. |
| `E_RANGE_NOT_ALLOWED` | error | 2a `model` | `range` on an event message or on a relative binding. |
| `E_RELATIVE_INVALID` | error | 2a `model` / 2b `registry` | `relative` on a non-`cc` message (model), or on a source that is not `continuous` or a display-only control (registry). |
| `E_SYSEX_TEMPLATE` | error | 2a `model` | SysEx placeholders violate §5.3. |
| `E_PRESET_SOURCE` | error | 2b `registry` | Preset entry for an unknown or non-persistent channel. |
| `E_PRESET_VALUE` | error | 2b `registry` | Preset value of a binary channel is not 0 or 1. |
| `W_THEME_UNKNOWN_TOKEN` | warning | 2a `model` via `design` | `theme.colors` key is well formed but not a token of DESIGN_SYSTEM.md; ignored. |
| `W_PAGE_LAYOUT_MISSING` | warning | 2a `model` | A page has no `layouts` entry for a variant. |
| `W_CONTROL_UNPLACED` | warning | 2a `model` | A control has no placement in any variant. |
| `W_PLACEMENT_BELOW_MINIMUM` | warning | 2b `registry` | Placement smaller than the type's minimum size, or keyboard keys narrower than allowed. |
| `W_MIGRATION_LOSSY` | warning | 0 | A migration dropped information. |

`ajv` reports structural failures by JSON Schema keyword; the mapping to codes is `type` → `E_TYPE`, `required` → `E_REQUIRED`, `additionalProperties` → `E_UNKNOWN_KEY`, `enum`/`const` → `E_ENUM`, `minimum`/`maximum` → `E_RANGE`, `pattern`/`propertyNames` → `E_PATTERN`, `minLength`/`maxLength`/`minItems`/`maxItems`/`minProperties` → `E_LENGTH`, `uniqueItems` → `E_UNIQUE`, `not` → `E_NOT_ALLOWED`. The same mapping applies to the stage-2b issues that `registry::validate` reports for the per-type parts of the schema (`props`, `style`, `bindings`, `children`, `source`). The "Stage" column names the stage and, for stage 2, the module that implements the rule. The stage-1 checks in `storage` must agree with the type-independent part of the schema, and the registry with its per-type part; §12.4 states how that is tested.

---

## 12. Typed model outline

The `model` module holds the project as an immutable typed value (plan K3, REQ-ARCH-011, REQ-ARCH-021). Every type below is a value: copyable, comparable with `==`, never mutated after construction. "With-" operations return a new value that shares every unchanged part with the old one. Outlines show fields and invariants, not implementations.

### 12.1 Building blocks

| Type | Definition | Invariants |
|---|---|---|
| `ProjectId`, `PageId`, `ControlId`, `BindingId`, `LogicalPortId`, `LayoutVariantId`, `PresetId` | Instances of the strong id type from `foundation`, one tag type per id declared in `model` | Text matches `^[A-Za-z0-9_-]{1,64}$`; distinct C++ types, no implicit conversion between them |
| `ControlType` (type id), `ValueChannelName`, `PropertyKey` | Strong string types in `model` | `ControlType` and `ValueChannelName` match `^[a-z][A-Za-z0-9]{0,31}$` |
| `List<T>` | Immutable sequence; holds `std::shared_ptr<const T>` elements in a shared, immutable block | `withAppended`, `withInserted`, `withReplaced`, `withRemoved` copy only the block of element pointers; elements are shared |
| `Map<K, V>` | Immutable insertion-ordered map with the same sharing scheme | Keys unique; preserves the order read from or written to JSON |
| `MidiChannel` | `std::uint8_t` | 1–16 |
| `PropertyValue` | Tagged value: `std::variant<bool, std::int64_t, double, std::string>` with `kind()` and checked accessors | Holds the JSON type the descriptor declares (`integer` → `std::int64_t`, `number` → `double`, `string` and enumerations → `std::string`) |
| `PropertyBag` | `Map<PropertyKey, PropertyValue>` | Contains only keys explicitly set; defaults come from the registry |

### 12.2 Document types

```
Project        { ProjectId id; ProjectMeta meta; List<LogicalPortDecl> ports; ProjectDefaults defaults;
                 design::Theme theme; List<LayoutVariant> layoutVariants; List<Page> pages;
                 List<Preset> presets; }
ProjectMeta    { std::string name, description, author;
                 std::optional<std::string> createdAt, modifiedAt; }        // RFC 3339 text
LogicalPortDecl{ LogicalPortId id; std::string name; }
ProjectDefaults{ LogicalPortId port; MidiChannel channel; }
LayoutVariant  { LayoutVariantId id; std::string name; CanvasSize canvas; FitMode fit; GridSpec grid;
                 std::optional<VariantMatch> match; }
CanvasSize     { std::int32_t width, height; }
FitMode        enum { contain, stretch }
GridSpec       { std::int32_t size; bool snap; }
VariantMatch   { std::vector<DeviceClass> deviceClasses; std::vector<Orientation> orientations; }  // empty list = any
Page           { PageId id; std::string name; List<Control> controls; Map<LayoutVariantId, PageLayout> layouts; }
PageLayout     { Map<ControlId, Placement> placements; }
Placement      { std::int32_t x, y, width, height; }
Control        { ControlId id; ControlType type; std::string name; PropertyBag props; Style style;
                 List<Binding> bindings; List<Control> children; }
Style          { std::optional<ColorRef> color; std::optional<bool> showValue;   // closed: union of §7.2 over all types
                 std::optional<FontSpec> font;
                 std::optional<std::string> icon, variant, fillOrigin, align, colorMode;
                 std::optional<bool> dimmable; }
ColorRef       std::variant<PaletteSlotRef /* design::TokenId "palette.<slot>" */, design::Rgba>
FontSpec       { std::optional<design::TokenId> size, weight; std::optional<std::string> family; }
Binding        { BindingId id; ValueChannelName source; Direction direction;
                 std::optional<LogicalPortId> outputPort, inputPort; BindingTarget message;
                 std::optional<RawRange> range;
                 std::optional<RelativeSpec> relative; std::optional<std::uint16_t> maxRate; }  // maxRate never on note or event messages
Direction      enum { out, in, inout }
BindingValueKind enum { value, event, noteStream }   // Binding::valueKind(): value message, event message, keyboard binding form (§5.3)
RawRange       { std::uint16_t min, max; }                                   // 0-16383
RelativeSpec   { RelativeMode mode; std::uint16_t stepsPerRange; }
BindingTarget  std::variant<NoteSpec, CcSpec, Cc14Spec, ProgramChangeSpec, PitchBendSpec,
                          ChannelPressureSpec, PolyPressureSpec, NrpnSpec, RpnSpec, SysexSpec, RealtimeSpec>
NoteSpec       { std::optional<MidiChannel> channel; std::optional<std::uint8_t> note; }  // note absent only for keyboard
CcSpec         { std::optional<MidiChannel> channel; std::uint8_t controller; }        // 0-127
Cc14Spec       { std::optional<MidiChannel> channel; std::uint8_t controller; }        // 0-31
ProgramChangeSpec { std::optional<MidiChannel> channel; std::optional<std::uint8_t> program; }
PitchBendSpec, ChannelPressureSpec { std::optional<MidiChannel> channel; }
PolyPressureSpec  { std::optional<MidiChannel> channel; std::uint8_t note; }
NrpnSpec, RpnSpec { std::optional<MidiChannel> channel; std::uint16_t parameter; Resolution resolution; }
SysexSpec      { std::vector<SysexItem> data; }   // SysexItem = std::variant<std::uint8_t, SysexPlaceholder>
RealtimeSpec   { RealtimeCommand command; }       // start, continue, stop
Preset         { PresetId id; std::string name; Map<ControlId, Map<ValueChannelName, double>> values; }  // written as doubles: 0.0, 1.0
```

`design::Theme`, `design::TokenId` and `design::Rgba` are the `design` types of DESIGN_SYSTEM.md §15.1; `model` may depend on `design` and `midi` (ARCHITECTURE.md). The `mapping` module turns `BindingTarget` and the resolved channel and port into `midi` types when it compiles the `CompiledSurface`.

**Factories and invariants** (stage 2a, §11.1). Every type with an invariant has a factory returning `Result<T, foundation::Error>`; on failure the error carries every violation found, as `foundation::ValidationIssue` values with JSON Pointer paths relative to the value, which the enclosing factory prefixes. Local invariants are checked by the value-type factories: binding ids unique per control; message fields, `RawRange` and SysEx placeholders within the message's resolution and rules; `range`, `relative`, `maxRate` and `direction` consistent with the message type; placement size positive. Cross-references are checked by one project-level factory, `Project::create(...)`: ids unique in their scopes; `defaults.port` and every binding port resolve; every `layouts` key is a variant; every placement key is a control of the page; placements lie within canvas or container; a child is placed only where its container is; nesting depth ≤ 8 and at most 1000 controls per page; preset keys name controls; the warnings `W_PAGE_LAYOUT_MISSING`, `W_CONTROL_UNPLACED` and `W_THEME_UNKNOWN_TOKEN` (theme colour keys checked against `design`'s token list; `model` may depend on `design`, `registry` may not), returned beside the successful value. `model` has no enumeration of curves: a `curve` property is a `PropertyValue` string, and whether it names a registered curve is a stage-2b check. Registry-dependent rules are not model invariants, because `model` does not depend on `registry`; they are stage 2b (§12.4).

**Queries and with-operations** (examples, not exhaustive): `Project::page(PageId)`, `Project::findControl(ControlId) -> std::optional<ControlPath>` (page index plus child index path), `Page::placementOf(LayoutVariantId, ControlId)`, `Project::withPage(Page)`, `Page::withControlReplaced(ControlPath, Control)`, `Page::withPlacement(LayoutVariantId, ControlId, Placement)`, `Control::withProps(PropertyBag)`. Each returns `Result` when an invariant could break. Editing commands (`editing`) are composed of these; undo keeps previous `Project` values (ARCHITECTURE.md ADR-04).

### 12.3 JSON to model mapping

| JSON | Model | Notes |
|---|---|---|
| top-level object | `Project` via `Project::create` | `format` and `schemaVersion` are consumed by `storage` and not stored; every nested value is built through its factory, so decoding performs stage 2a |
| `meta` | `ProjectMeta` | absent strings become empty |
| `ports[]`, `defaults` | `List<LogicalPortDecl>`, `ProjectDefaults` | |
| `theme` | `design::Theme` | absent → `builtin.dark` with no overrides |
| `layoutVariants[]` | `List<LayoutVariant>` | absent `fit` and `grid` become their defaults and are written back explicitly; absent `match` stays absent (`std::optional`) and is not written |
| `pages[].layouts` | `Map<LayoutVariantId, PageLayout>` | |
| control | `Control` | `props` → `PropertyBag` without consulting descriptors (see below); `style` → `Style`: a closed set of keys, the union over all control types; `storage` reports any other key as `E_UNKNOWN_KEY` (stage 1); whether a key suits the type is stage 2b |
| binding | `Binding` | message object → `BindingTarget` alternative by `type` |
| `presets[]` | `List<Preset>` | absent → empty |

`storage::ProjectCodec` owns both directions: `decode` (bytes → stages 0 and 1 on JSON → model factories → `registry::validate`; returns the `Project` or the issues of §11.1 as `foundation::ValidationIssue { IssueSeverity severity; std::string code; std::string path; std::string message; }` values). The codec converts `props` into a `PropertyBag` without consulting descriptors: `true`/`false` → `bool`, a number written without fraction or exponent → `std::int64_t`, any other number → `double`, a string → `std::string`; whether key and value suit the control type is judged in stage 2b (an integer descriptor also accepts a `double` with an integral value). `encode(const Project&) -> std::string` writes the canonical form (§3.8); a `double` keeps its decimal point, so `7.0` is written back as `7.0`. Round trip: `decode(encode(p)) == p` for every valid `p`, and `encode(decode(f)) == f` for every canonical file `f`. The runtime state file is handled by `storage::RuntimeStateStore` with the value type `storage::RuntimeState { ProjectId projectId; std::optional<PageId> currentPage; Map<ControlId, Map<ValueChannelName, double>> values; }`. The settings file is handled by `storage::SettingsStore` (`FileSettingsStore`) with these value types:

```
DeviceSettings   { EndpointPair defaultEndpoints; Map<ProjectId, ProjectPortMap> projects; Preferences preferences; }
EndpointPair     { std::optional<StoredEndpointRef> input, output; }
StoredEndpointRef{ std::string identifier, name; }        // opaque data; storage never interprets it
ProjectPortMap   { Map<LogicalPortId, EndpointPair> ports; }
Preferences      { bool networkSessionEnabled = false; std::optional<bool> haptics; std::optional<int> repeatTempo; }
SettingsStore    { load() -> Result<DeviceSettings>; save(const DeviceSettings&) -> Result<void>; }  // io-worker, atomic
```

### 12.4 What `registry` contributes

`registry` holds the control type definitions as data plus the stage-2b validation over them. `controls` registers one `ControlTypeDefinition` per type at start-up; `storage`, `editing`, `mapping`, `presentation` read it.

```
ControlTypeDefinition { ControlType id; ControlCategory category;          // input, display, decoration, container, navigation
                        List<ValueChannelDecl> channels;
                        List<PropertyDescriptor> properties;
                        List<StyleKeySpec> styleKeys;
                        SizeRule defaultSize, minimumSize;                // DESIGN_SYSTEM.md §7.5; fader per orientation
                        Capabilities capabilities; }                      // touch, container, acceptsBindings
ValueChannelDecl      { ValueChannelName name; ChannelKind kind;          // continuous, binary, gate, noteEvents
                        std::vector<model::BindingValueKind> accepts;     // noteEvents: noteStream; others: value, event
                        bool inputOnly; Persistence persistence; }        // always, never, whenProperty{key, value}
PropertyDescriptor    { PropertyKey key; PropertyType type;               // boolean, integer, number, string, enumeration
                        PropertyValue defaultValue; PropertyConstraint constraint;  // min, max, maxLength, allowedValues,
                                                                          // step rule, registered curve ids
                        std::string_view briefItem; }                     // B1-B15
StyleKeySpec          { std::string key; PropertyType type; std::vector<std::string> allowedValues;
                        std::optional<PropertyValue> defaultValue; }
ControlTypeRegistry   { Result<void, Error> add(ControlTypeDefinition);
                        const ControlTypeDefinition* find(ControlType) const;
                        std::span<const ControlTypeDefinition> all() const; }
```

Descriptors carry no release label: a build's registry contains exactly what the build implements, and "not supported" means "not registered". The curve registry and the way the `curve` descriptor learns the registered curve ids are specified in ARCHITECTURE.md §5.5 and §14.3.

Free functions in `registry`: `effectiveProperty(def, bag, key) -> PropertyValue` (bag value or default); `isPersistent(def, control, channel) -> bool` (button `value` is persistent only when `behavior` is `toggle`); and `validate(const model::Project&, const ControlTypeRegistry&) -> std::vector<foundation::ValidationIssue>`, the only implementation of the registry-dependent rules (stage 2b, §11.1). It checks whether the control type is registered (`E_TYPE_NOT_SUPPORTED`); `props` and `style` keys and values against the descriptors (an undeclared key is `E_UNKNOWN_KEY` whatever its release; curve ids against the registered curves); `bindings` only on types with value channels and `children` only on container types (both `E_UNKNOWN_KEY` at the key); sources; message and `relative` against the source kind; direction for display-only types; preset channels; minimum sizes. `storage` has no table of control types, so this is the only place where per-type knowledge is checked.

`registry` never names `midi` types. Message-versus-source compatibility (`E_MESSAGE_INCOMPATIBLE`) uses the model vocabulary `model::BindingValueKind`, returned by `Binding::valueKind()`: `value` for value messages, `event` for event messages, `noteStream` for the keyboard binding form (§5.3). Each `ValueChannelDecl` lists the kinds it accepts: `noteEvents` channels accept `noteStream` only; `continuous`, `binary` and `gate` channels accept `value` and `event`.

An integration test in `tests/integration/` (`SchemaMatchesRegistry`) loads `docs/schema/project.schema.json` and the registry of the build and checks that, for every registered control type, the schema defines the same `props` keys, value types, defaults and constraints, the same `style` keys and the same binding sources. The schema is the complete published format and may define types and keys that the build does not register. Adding a control type therefore needs the format step of §10.3 rule 6 (schema file, this document, `kCurrentSchemaVersion` and a trivial migration) before the test passes.

---

## 13. Guide for external generators

### 13.1 Rules

1. Produce UTF-8 JSON with `"format": "midisurface.project"` and `"schemaVersion": 1`. Name the file `*.midisurface` (`.json` is accepted on import).
2. Use only the keys in this document. Every object is closed.
3. Make ids human-readable and stable (`"vol-1"`, `"pad-kick"`); keep control ids unique across all pages.
4. Declare at least one logical port and point `defaults.port` at it. Never write device or endpoint names in the project.
5. Declare one layout variant with a canvas that matches the target screen in points (for example 1180 × 820 for an 11-inch iPad in landscape, 1280 × 800 for a laptop window).
6. Put every control's rectangle in `pages[].layouts[<variantId>].placements[<controlId>]`, in whole points, inside the canvas. Children are placed relative to their group.
7. Use the type's minimum and default sizes from DESIGN_SYSTEM.md §7.5 (this document does not repeat them); touch-operable controls must be at least 44 × 44 pt.
8. Write MIDI channels 1–16. Omit `channel` to use `defaults.channel`.
9. Choose `source` from the type's value channels: `value`, or `x`/`y` for `xyPad`, or `notes` for `keyboard`.
10. Omit optional keys you do not need; defaults apply. The app writes some of them back explicitly on its first save (`theme`, `fit`, `grid`, `props`, `style`, `presets`; §3.8), so expect that diff. Do not write current values; use `presets` for named snapshots.
    - Behaviour and geometry options are `props`, not `style`: for example `orientation` (fader), `behavior` (button) and `touchMode` are properties of §4; `style` holds only the visual keys of §7.2.
    - Check each property's JSON type in its type's table: a `button`'s `defaultValue` is the integer `0` or `1`, while every other type's `defaultValue` is a number 0–1.
11. A build opens a file only if it implements everything the file uses (§10.4). To target an MVP build, emit none of the following, each of which makes an MVP build refuse the file:
    - a V1 control type: `encoder`, `keyboard`, `valueDisplay`, `led`, `meter`, `divider`, `pageSelector` (`E_TYPE_NOT_SUPPORTED`);
    - a V1 message type: `cc14`, `polyPressure`, `nrpn`, `rpn`, `sysex`, `realtime` (`E_MESSAGE_NOT_SUPPORTED`);
    - a V1 binding field: `outputPort`, `inputPort`, `relative`, `maxRate` (`E_FEATURE_NOT_SUPPORTED`);
    - a V1 property: `curve` or `steps` on `knob`, `fader` or `xyPad` (`E_UNKNOWN_KEY`);
    - a V1 style key or value: `font` outside `label`, `icon`, `fillOrigin` outside `fader` and `knob`, `colorMode`, `dimmable`, any `variant` other than `"filled"` on `group`, a custom `#RRGGBB` colour (`E_UNKNOWN_KEY`, `E_ENUM` or `E_PATTERN`).

    An MVP build loads, preserves and writes back unchanged: several logical ports (only `defaults.port` is shown and mapped), several layout variants (only the first is shown and edited), presets (not listed or recalled), and theme keys other than `baseTheme` (applied, not editable).

### 13.2 Checklist

- [ ] `format`, `schemaVersion`, `id`, `meta.name`, `ports`, `defaults`, `layoutVariants`, `pages` present.
- [ ] Every id matches `^[A-Za-z0-9_-]{1,64}$` and is unique in its scope.
- [ ] Every `type` is one of the 14 canonical ids; only `group` has `children`.
- [ ] Every binding has `id`, `source`, `direction`, `message`; display-only controls use `"direction": "in"`.
- [ ] Every 7-bit message's `range` stays within 0–127.
- [ ] Every page has a `layouts` entry for every variant, and every control has a placement inside its canvas or group.
- [ ] Every `style.color` is `palette.<slot>`.
- [ ] The file validates:

```
tmp=$(mktemp -d)
for f in docs/examples/*.midisurface; do cp "$f" "$tmp/$(basename "$f" .midisurface).json"; done
npx --yes ajv-cli@5.0.0 validate --spec=draft2020 -s docs/schema/project.schema.json -d "$tmp/*.json"
```

Run the three lines from the repository root; replace `docs/examples/*.midisurface` with the files to check. The version is pinned exactly (ARCHITECTURE.md ADR-07). ajv-cli chooses its parser from the file extension and cannot read `.midisurface` directly, hence the copy to `.json`. This is the documented check that TESTING.md adopts for documentation and CI. Schema validation covers stage 1 and the per-type rules of stage 2b; the app additionally runs the other checks of §11.

### 13.3 Common mistakes

| Mistake | Correct form | Caught by |
|---|---|---|
| `x`, `y`, `width`, `height` on the control | Placement in `pages[].layouts[variant].placements[controlId]` | schema (`E_UNKNOWN_KEY`) |
| `"value": 0.5` on a control | `props.defaultValue` or a preset | schema |
| `"source": "channel"` or MIDI channel in the binding root | `source` is the value channel; MIDI channel is `message.channel` | schema |
| MIDI channel 0–15 | 1–16 | schema (`E_RANGE`) |
| `"range": { "min": 0, "max": 16383 }` on `cc` | 0–127, or use `cc14` | schema |
| `"type": "toggle"` or `"verticalFader"` | `button` with `behavior: "toggle"`; `fader` with `orientation` | schema; the app reports `E_TYPE_NOT_SUPPORTED` |
| `"color": "amber"` or `"#FFB224"` in MVP | `"palette.amber"` (custom hex is V1) | schema / an MVP build's registry (`E_PATTERN`) |
| `"min"`, `"max"` in `props` | `displayMin`, `displayMax` | schema |
| `children` on a non-group | Wrap in a `group` | schema; the app reports `E_UNKNOWN_KEY` |
| `"direction": "out"` on meter, LED or value display | `"in"` | schema |
| `note` field in a keyboard binding | Omit; the key supplies the note | schema |
| Child coordinates in page space | Relative to the group | `E_PLACEMENT_OUT_OF_BOUNDS` |
| Placement key naming a control of another page | Place each control on its own page's layout | `E_REF_CONTROL` |
| `maxRate` on a drum pad or keyboard binding | Omit; note messages are never rate-limited | schema (`E_NOT_ALLOWED`, `E_UNKNOWN_KEY`) |
| Same control id on two pages | Project-unique ids | `E_DUPLICATE_ID` |
| `schemaVersion` as a string `"1"` | Integer `1` | schema |

---

## 14. Open questions

Both questions are also tracked for the owner in RISKS.md §6 (questions 14 and 15). DESIGN_SYSTEM.md marks the disabled state as reserved.

| # | Question | Current decision in this draft |
|---|---|---|
| Q1 | DESIGN_SYSTEM.md §11.0 defines a disabled state, but no brief item asks for disabling a control, so the format has no `enabled` property. Should a project be able to disable a control (and why)? | No property; the disabled state is unused until the owner decides. |
| Q2 | Should drum pads and keyboard keys be velocity-sensitive (touch position within the pad or key, or pressure where available)? The brief does not ask for it. | Fixed velocity per binding (`range.max`). Adding sensitivity later is a new property and a schema version bump. |
