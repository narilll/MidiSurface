# MidiSurface Design System

| | |
|---|---|
| Purpose | Defines the visual language of MidiSurface: design tokens, the built-in dark theme, typography, spacing, motion, iconography, the anatomy and states of every control type, the app chrome, theming and accessibility. Coding agents build every pixel from this document without making design decisions of their own. |
| Status | Draft 1 — proposal; visual identity awaits owner review, brief §10 |
| Owner of token names | This document. `DATA_MODEL.md` and `UI_UX_SPEC.md` reuse the dotted token names verbatim. |
| Related documents | `PRD.md` (requirements, release labels), `UI_UX_SPEC.md` (screens, interactions, gestures), `DATA_MODEL.md` (JSON keys of `style` and `theme`), `ARCHITECTURE.md` (modules `ms_design`, `ms_presentation`, `ms_ui_juce`), `TESTING.md` (golden images, frame-time measurement, gate G2) |

Release labels: **MVP**, **V1**, **FUT**. A section marked with one label applies wholly to that release unless a row says otherwise. All sizes are in logical points (pt); 1 pt = 1 px at 1x, 2 px on Retina iPad and iPhone, 3 px on 3x iPhones. Colours are sRGB hex; `#RRGGBBAA` carries alpha.

---

## 1. Design principles — MVP

Each principle is tied to a line of brief §10 and has a consequence a reviewer can check.

| # | Principle | Brief §10 line | Consequence |
|---|---|---|---|
| P1 | **Instrument, not form.** Controls look like the faces of modern hardware: flat, dark, lit by colour where there is a value. | "Vizuální styl by měl připomínat moderní profesionální hudební hardware a software, nikoliv běžnou formulářovou aplikaci." | No system form widgets (sliders, switches, steppers) on the surface. Every surface control is drawn by `ms_ui_juce` from the anatomy in §11. No skeuomorphic textures, bevels or photographic knobs. |
| P2 | **Value first.** At arm's length, the current value of every control must be readable in under a second. | "Přehledná vizualizace hodnot." | Every continuous control shows its value as a coloured fill or arc with at least 3:1 contrast against its track. The value fill is the brightest element of a control. Decoration never competes with it (no coloured bodies brighter than the value fill). |
| P3 | **Dark, quiet, legible.** Neutral dark surfaces carry colour only where it means something. | "Moderní dark mode." / "Vysoká čitelnost." | Surfaces are neutral greys with no hue. Text contrast guarantees in §5.4 are tested. Minimum on-surface text is 11 pt. |
| P4 | **The finger wins.** What is under a finger follows it on the next frame; nothing is eased, delayed or smoothed. | "Dobrá ergonomie při živém ovládání." / "Plynulé animace." | Values are never tweened (§9). MIDI output never waits for a frame or an animation. Minimum touch target 44 × 44 pt for interactive controls (§7.5). |
| P5 | **One system, tokens only.** Every colour, size, duration and font size comes from a named token. | "Konzistentní design system." / "Uživatelsky konfigurovatelné barvy." / "Vlastní vizuální témata." | No literal colour or dimension in `ms_ui_juce` drawing code; a lint rule (`AGENTS.md`) greps for hex literals and fails. Per-control colour is a palette slot reference. Themes change colours, never geometry. |
| P6 | **Space belongs to the performer.** | "Maximální využití dostupného prostoru." / "Čisté a minimalistické rozhraní." | Performance Mode chrome is one strip of 44 pt, the minimum touch target (§7.5). Control bodies have at most 8 pt inner padding; labels sit in a single 18 pt row. No ornamental frames around the canvas. |
| P7 | **Smooth by budget, not by effects.** Smoothness comes from holding 60 fps (120 fps on ProMotion), not from animation. | "Plynulé animace." | The rendering rules in §2 apply to every control and are checked in review and by the G2 benchmark. |

---

## 2. Rendering budget rules — MVP

Rendering runs on the CPU through CoreGraphics (plan K10, gate G2). Gate G2: 64 knobs, 16 meters and 8 XY pads updating at once, 99 % of frames within 16.7 ms (8.3 ms on 120 Hz). Every rule below is binding for every control type; each can be checked by reading the code or by the benchmark.

| Rule | Statement |
|---|---|
| R1 Two layers | Every control view draws exactly two layers: a **static layer** and a **dynamic layer**. The anatomy table of each control (§11) assigns every part to one of them. |
| R2 Static cache | The static layer is rendered once into a `juce::Image` at physical pixel size (logical size × display scale) and blitted with an identity transform (no scaling, no rotation). |
| R3 Invalidation | The static cache is invalidated only by: size change, display-scale change, theme change, `style` change, label text change, enabled/disabled change, editor/performance mode change. A value change, a touch, MIDI feedback, learn arming or selection never invalidates it. |
| R4 Dynamic primitives | The dynamic layer may use only: solid fills of rectangles, rounded rectangles and ellipses; strokes of lines and circular arcs (at most 4 path segments per control); blits of pre-rendered images (icons, glyph strips); one text run of at most 12 glyphs using a cached `juce::Font`. |
| R5 Forbidden | Anywhere in a control, both layers: drop shadows, blur, glow, `juce::ImageEffectFilter`, `Component::setAlpha` (it creates a transparency layer), gradients, path clipping. In the dynamic layer additionally: new `juce::Path` construction from SVG data, font creation, text layout of more than one run. |
| R6 Translucency | At most two translucent flat fills per control per frame (for example the XY crosshair). |
| R7 Repaint region | A value change repaints only the dynamic bounds of that control (`repaint(Rectangle)`), never the parent, page or canvas. |
| R8 Frame coalescing | Repaints are requested at most once per control per display frame, from the vblank-driven update (plan K8). Incoming MIDI never triggers a repaint directly. |
| R9 Opaque controls | Control components are opaque (`setOpaque(true)`). The static layer begins with a fill of the backdrop colour beneath the control (`color.surface.base` or the enclosing group's fill). Where two control frames overlap, the upper one is marked non-opaque by the presentation model; this is allowed but slower. |
| R10 String caching | The value string is regenerated only when the formatted string changes (string comparison); its glyph arrangement is cached per string. |
| R11 Idle means no work | No control runs a timer while nothing changes. An animation (§9) registers with a shared animator only while it runs. |
| R12 Overlays separate | Editor overlays (selection, handles, guides, grid, learn outline, disconnected badge) are drawn in a separate overlay component above the controls and never touch control caches. |
| R13 Per-control budget | Provisional: median dynamic-layer paint ≤ 0.08 ms per control on the G2 iPad, measured by the `TESTING.md` harness. The final number is fixed after G2. |

---

## 3. Token architecture — MVP

### 3.1 Tiers

| Tier | Prefix | Contains | Overridable by a theme | Referenced by |
|---|---|---|---|---|
| Primitive | `primitive.` | Raw values with no meaning: the neutral ramp, hue values, the black used for scrims. | No | Semantic tokens only |
| Semantic | `color.`, `palette.`, `type.`, `space.`, `size.`, `radius.`, `stroke.`, `motion.`, `editor.` | Values with a role: "base surface", "secondary text", "fast duration". | Colour tokens and `palette.*` slot bases (V1); typeface family (V1). Geometry and motion: no. | Component tokens, chrome code, control `style` |
| Component | `component.<controlType>.` | Values specific to one control type: knob sweep angle, fader thumb thickness. | No | `ms_presentation` geometry and `ms_ui_juce` drawing of that control |

Geometry and motion are never themeable, so a project looks the same size and moves the same way in every theme (P5, WYSIWYG).

### 3.2 Naming convention

- Format: `<group>.<role>[.<variant>][.<state>]`. Segments are lowerCamelCase ASCII; dots separate segments. Examples: `color.surface.base`, `color.text.onColor`, `palette.amber.dim`, `component.knob.sweepDegrees`.
- Control type ids inside component tokens are the canonical ids: `knob`, `encoder`, `fader`, `button`, `xyPad`, `drumPad`, `keyboard`, `valueDisplay`, `led`, `meter`, `label`, `divider`, `group`, `pageSelector`.
- A token name, once released, is never renamed. A replaced token stays as an alias for one schema version and is migrated by `ms_storage`.

### 3.3 How a theme overrides tokens

A theme is a sparse map from semantic token name to value plus palette slot bases (§13). Resolution in `ms_design`: built-in theme `builtin.dark` → overrides from the project theme → derived colours (§5.3) recomputed from the resolved `color.surface.raised` and palette bases. Unknown token names in a theme are reported as validation warnings and ignored.

### 3.4 How a control's `style` refers to tokens

The JSON keys are owned by `DATA_MODEL.md`; the referenced values are defined here.

| `style` field (proposed) | Allowed values | Default | Rel. |
|---|---|---|---|
| `color` | A palette slot reference `palette.<slot>` (e.g. `palette.amber`) | `palette.amber` | MVP |
| `color` | A custom colour `#RRGGBB`; dim, bright and on-colour are derived by the algorithm in §5.3 | — | V1 |
| `showValue` | `true` / `false` (brief §6 "Zobrazení aktuální hodnoty") | per control, §11 | MVP |
| `variant` | Control-specific variant id listed in §11 | first listed variant | V1 (MVP uses the default variant only, except `button.behavior`-driven looks) |
| `icon` | Icon id from §10.3 | none | V1 |
| `font` | `type.size.*` step and `type.weight.*` for label/value text | per control | V1; for the `label` control type size, weight and alignment are MVP (REQ-CFG-025) |

New controls get `palette.amber`. Warm controls on cool cyan editor tooling keep content and tooling apart at a glance.

---

## 4. Primitive tokens — MVP

| Token | Hex | Token | Hex |
|---|---|---|---|
| `primitive.neutral.0` | `#0A0B0D` | `primitive.neutral.8` | `#545964` |
| `primitive.neutral.1` | `#0E0F12` | `primitive.neutral.9` | `#626875` |
| `primitive.neutral.2` | `#14161A` | `primitive.neutral.10` | `#8A909B` |
| `primitive.neutral.3` | `#1A1C21` | `primitive.neutral.11` | `#A9AEB8` |
| `primitive.neutral.4` | `#24272E` | `primitive.neutral.12` | `#E6E8EC` |
| `primitive.neutral.5` | `#2C3038` | `primitive.neutral.13` | `#ECEEF2` |
| `primitive.neutral.6` | `#353943` | `primitive.neutral.14` | `#FFFFFF` |
| `primitive.neutral.7` | `#4C515D` | `primitive.black` | `#000000` |

Hue primitives `primitive.hue.<slot>` carry the base values of the palette in §5.2 (same names, same hex).

---

## 5. Colour

### 5.1 Default dark theme `builtin.dark` — MVP

**Surfaces**

| Token | Hex | Primitive | Use |
|---|---|---|---|
| `color.surface.sunken` | `#0A0B0D` | neutral.0 | Area outside the canvas in Edit Mode; text input wells |
| `color.surface.base` | `#0E0F12` | neutral.1 | Canvas background (both modes), app background |
| `color.surface.chrome` | `#14161A` | neutral.2 | Toolbar, palette, inspector, Performance strip, `group` fill |
| `color.surface.raised` | `#1A1C21` | neutral.3 | Control bodies, XY field, value display, list cards |
| `color.surface.overlay` | `#24272E` | neutral.4 | Popovers, dialogs, menus, toasts |
| `color.surface.pressed` | `#2C3038` | neutral.5 | Pressed or toggled chrome button background |
| `color.surface.scrim` | `#0000008C` | black @ 55 % | Behind modal dialogs |

**Text**

| Token | Hex | Use |
|---|---|---|
| `color.text.primary` | `#ECEEF2` | Values, labels, titles |
| `color.text.secondary` | `#A9AEB8` | Inspector field labels, idle tab labels, XY readout |
| `color.text.tertiary` | `#8A909B` | Hints, placeholders, units |
| `color.text.disabled` | `#545964` | Disabled text (exempt from contrast minimums) |
| `color.text.onColor` | `#0E0F12` | Text and icons on palette, accent and state fills |
| `color.text.onKey` | `#4C515D` | Octave labels on white keys |

**Borders and control parts**

| Token | Hex | Use |
|---|---|---|
| `color.border.subtle` | `#24272E` | Separators on base/chrome, group outline, XY grid lines |
| `color.border.default` | `#353943` | Panel and dialog borders, canvas bounds, divider |
| `color.border.strong` | `#4C515D` | Popover border, editor hover outline |
| `color.border.control` | `#626875` | Boundaries that identify an interactive element (≥ 3:1 on base, chrome, raised) |
| `color.control.track` | `#2C3038` | Unfilled part of arcs, fader bars, meters, switch track |
| `color.control.tick` | `#353943` | Scale ticks, encoder tick ring |
| `color.control.keyWhite` | `#E6E8EC` | White keys |
| `color.control.keyBlack` | `#14161A` | Black keys |
| `color.control.disabledFill` | `#353943` | Replaces every palette colour of a disabled control |

**Accent and states**

| Token | Hex | Use |
|---|---|---|
| `color.accent.default` | `#38C8F0` | App accent: active tool, focus ring, primary button, active page tab underline |
| `color.accent.bright` | `#6AD6F4` | Pressed primary button |
| `color.accent.dim` | `#1C3D49` | Selected list row, selected palette tile background |
| `color.state.active` | `#38C8F0` | Active or toggled chrome element (alias of accent) |
| `color.state.pressed` | `#2C3038` | Chrome pressed background (alias of `color.surface.pressed`) |
| `color.state.disabled` | `#545964` | Disabled chrome icons and text (alias of `color.text.disabled`) |
| `color.state.selected` | `#38C8F0` | Editor selection outline and handle borders |
| `color.state.learnArmed` | `#B98CFF` | MIDI-learn armed outline and badge |
| `color.state.learnCaptured` | `#3DD68C` | Learn completed confirmation |
| `color.state.feedback` | `#ECEEF2` | Incoming-MIDI feedback tick |
| `color.state.disconnected` | `#8A909B` | Port not connected (indicator, editor badge) |
| `color.state.error` | `#FF5A5F` | Errors, destructive buttons |
| `color.state.warning` | `#FFB224` | Warnings, partial connection |
| `color.state.success` | `#3DD68C` | Connected, saved |

**Editor overlay** (Edit Mode only)

| Token | Hex | Use |
|---|---|---|
| `color.editor.gridMinor` | `#1A1C21` | Minor grid lines |
| `color.editor.gridMajor` | `#24272E` | Major grid lines (every 4th) |
| `color.editor.guide` | `#F06BD0` | Alignment guides and distance labels |
| `color.editor.handleFill` | `#ECEEF2` | Resize handle fill |
| `color.editor.hover` | `#4C515D` | Pointer hover outline (macOS) |

### 5.2 User accent palette — MVP

Fourteen named slots, chosen in the inspector per control. Every base value has at least 3:1 contrast against `color.surface.raised` and `color.control.track` (WCAG 1.4.11 for graphical objects), and its dim variant differs from the base by at least 3.7:1 so on/off is legible without hue. Contrast values are computed.

| Slot | `palette.<slot>.base` | `.dim` | `.bright` | `.onColor` | base : raised | base : track | base : dim |
|---|---|---|---|---|---|---|---|
| `red` | `#FF5A5F` | `#4C2A2F` | `#FF8387` | `#0E0F12` | 5.58 | 4.34 | 4.10 |
| `orange` | `#FF8A3D` | `#4C3427` | `#FFA76E` | `#0E0F12` | 7.27 | 5.64 | 4.90 |
| `amber` | `#FFB224` | `#4C3D22` | `#FFC55B` | `#0E0F12` | 9.45 | 7.34 | 5.83 |
| `yellow` | `#F2DA3A` | `#4A4627` | `#F5E36B` | `#0E0F12` | 12.07 | 9.37 | 6.77 |
| `lime` | `#A6E34A` | `#39482A` | `#BCEA77` | `#0E0F12` | 11.13 | 8.64 | 6.42 |
| `green` | `#3DD68C` | `#224539` | `#6EE0A9` | `#0E0F12` | 9.09 | 7.05 | 5.66 |
| `teal` | `#2BD3C0` | `#1E4444` | `#60DED0` | `#0E0F12` | 9.08 | 7.05 | 5.69 |
| `cyan` | `#38C8F0` | `#21424F` | `#6AD6F4` | `#0E0F12` | 8.68 | 6.73 | 5.46 |
| `blue` | `#5B9BFF` | `#283852` | `#84B4FF` | `#0E0F12` | 6.15 | 4.77 | 4.26 |
| `indigo` | `#8B8CFF` | `#333552` | `#A8A9FF` | `#0E0F12` | 5.92 | 4.60 | 4.12 |
| `violet` | `#B98CFF` | `#3D3552` | `#CBA9FF` | `#0E0F12` | 6.70 | 5.20 | 4.51 |
| `magenta` | `#F06BD0` | `#492D48` | `#F490DC` | `#0E0F12` | 6.27 | 4.86 | 4.41 |
| `white` | `#E6E8EC` | `#47494E` | `#ECEEF1` | `#0E0F12` | 13.90 | 10.79 | 7.34 |
| `gray` | `#8A909B` | `#33363C` | `#A7ACB4` | `#0E0F12` | 5.31 | 4.12 | 3.77 |

Slot roles inside a control: **base** = value fill, active state, lit LED; **dim** = idle body of pads, buttons and LEDs (off); **bright** = pressed highlight and drum-pad hit peak; **onColor** = text and icons on a base or bright fill.

### 5.3 Derived colour algorithm — MVP (custom input V1)

Implemented once in `ms_design`; used for the built-in slots (the table above is its output) and for custom `#RRGGBB` colours (V1). Channel arithmetic is on 8-bit sRGB values, `mix(a, b, t) = a·t + b·(1−t)`, rounded to nearest with ties away from zero.

1. `dim = mix(base, color.surface.raised, 0.22)`
2. `bright = mix(base, #FFFFFF, 0.75)`
3. `onColor = color.text.onColor` if `contrast(base, color.text.onColor) ≥ contrast(base, #FFFFFF)`, else `#FFFFFF`.
4. V1: if a custom base has contrast below 3:1 against `color.surface.raised`, the inspector shows the warning "Low contrast: the value may be hard to read" with a `warning` icon. The colour is still accepted.

### 5.4 Contrast guarantees — MVP

| Element | Guaranteed minimum |
|---|---|
| Body text and values (`text.primary`, `text.secondary`) on any surface | 4.5:1 (`text.primary` reaches 7:1 everywhere) |
| `text.tertiary` on base, chrome, raised, overlay | 4.5:1 |
| Palette base vs raised surface and vs track | 3:1 |
| Palette base vs its dim (on/off, pressed/idle) | 3.7:1 |
| `onColor` text on every built-in palette base | 4.5:1 |
| Interactive boundaries (`border.control`) on base, chrome, raised | 3:1 |
| Disabled content | none (WCAG exemption) |

Computed ratios for the main pairs (WCAG 2.x relative luminance):

| Foreground | base `#0E0F12` | chrome `#14161A` | raised `#1A1C21` | overlay `#24272E` |
|---|---|---|---|---|
| `text.primary` `#ECEEF2` | 16.50 | 15.59 | 14.67 | 12.87 |
| `text.secondary` `#A9AEB8` | 8.61 | 8.14 | 7.66 | 6.72 |
| `text.tertiary` `#8A909B` | 5.97 | 5.64 | 5.31 | 4.66 |
| `text.disabled` `#545964` | 2.73 | 2.58 | 2.43 | 2.13 |
| `border.control` `#626875` | 3.43 | 3.24 | 3.05 | 2.67 |
| `accent.default` `#38C8F0` | 9.75 | 9.22 | 8.68 | 7.61 |
| `state.error` `#FF5A5F` | 6.28 | 5.93 | 5.58 | 4.90 |
| `state.learnArmed` `#B98CFF` | 7.54 | 7.12 | 6.70 | 5.88 |
| `editor.guide` `#F06BD0` | 7.04 | — | — | — |

Other pairs: `text.onColor` on accent 9.75; `text.onKey` on white key 6.48; white key vs black key 14.76; `text.primary` on any palette dim ≥ 7.76.

### 5.5 State is never hue alone — MVP

Every state differs from its neighbour by at least one non-hue cue: luminance step (dim ↔ base ≥ 3.7:1), shape (filled vs hollow, dashed vs solid outline), position (switch thumb), a text badge (`LEARN`) or an icon (connection states). §11 lists the cue per control; golden tests render each state in greyscale as well (§15).

---

## 6. Typography — MVP

### 6.1 Typeface strategy

- **Default: the platform system UI typeface** — SF Pro on iPadOS, iOS and macOS (Segoe UI on Windows and Roboto on Android, FUT). It is tuned for small sizes on these screens, has optical sizes, costs no bundle size or licence, and matches the platform chrome.
- `ms_ui_juce` obtains it through JUCE's default sans-serif typeface. PoC check (task in `BACKLOG.md`): the resolved family is SF Pro, not Helvetica. If it is not, bundling a typeface would be a fourth external dependency and needs an ADR and the owner's approval (candidate: Inter 4, SIL Open Font License).
- **Tabular figures without font features.** Values must not jitter as digits change. `ms_ui_juce` draws value strings with a fixed digit cell: each digit 0–9 is centred in a cell as wide as the widest digit of that font and size (measured once per font). This works with any typeface, including custom fonts in V1.
- Per-control font choice (family from the system list, size, weight) is V1. Custom theme typeface is V1.

### 6.2 Size scale (pt)

| Token | Size | Line height | Typical use |
|---|---|---|---|
| `type.size.2xs` | 11 | 14 | Badges, captions, compact labels, octave labels |
| `type.size.xs` | 12 | 16 | Control labels, compact values |
| `type.size.sm` | 13 | 18 | Inspector field labels, tab labels, section headers |
| `type.size.md` | 15 | 20 | Chrome body, inspector values, regular control values, toasts |
| `type.size.lg` | 17 | 22 | Toolbar title, dialog title, large control values |
| `type.size.xl` | 22 | 28 | `valueDisplay` (medium), large knob values |
| `type.size.2xl` | 28 | 34 | `valueDisplay` (large), `label` headline |
| `type.size.3xl` | 34 | 41 | `valueDisplay` (extra large) |

### 6.3 Weights and tracking

| Token | Value | Use |
|---|---|---|
| `type.weight.regular` | 400 | Chrome body text, inspector values |
| `type.weight.medium` | 500 | Control labels, buttons, tab labels |
| `type.weight.semibold` | 600 | Values, titles, active tab, badges |
| `type.tracking.caps` | +0.06 em | All-caps text (group titles, badges) |
| `type.tracking.default` | 0 | Everything else |

### 6.4 Text inside controls

Control text size depends on the control's **size class**, computed from the smaller side of its body (the frame minus the label row):

| Size class | Body short side | Label | Value |
|---|---|---|---|
| `compact` | < 72 pt | `2xs` 11 medium | `xs` 12 semibold |
| `regular` | 72–159 pt | `xs` 12 medium | `md` 15 semibold |
| `large` | ≥ 160 pt | `sm` 13 medium | `lg` 17 semibold |

Rules: labels are single-line, truncated with "…"; values are at most 12 glyphs. If a value does not fit, the unit is dropped first, then the value is drawn one size step smaller, then truncated. **Minimum on-surface text size is 11 pt in both modes**; nothing on the canvas is drawn smaller. Text on the surface does not follow system text scaling (the layout is fixed, plan K5); chrome text does (§14.4).

---

## 7. Space, size and shape — MVP

### 7.1 Spacing

Base unit **4 pt**. All padding, gaps and offsets come from this scale.

| Token | pt | Token | pt |
|---|---|---|---|
| `space.0` | 0 | `space.4` | 16 |
| `space.half` | 2 | `space.6` | 24 |
| `space.1` | 4 | `space.8` | 32 |
| `space.2` | 8 | `space.12` | 48 |
| `space.3` | 12 | | |

### 7.2 Radii

| Token | pt | Use |
|---|---|---|
| `radius.none` | 0 | Divider, keys' top corners |
| `radius.sm` | 4 | Fader bar, meter, key bottom corners, chrome buttons, handles |
| `radius.md` | 8 | Buttons, drum pads, value display, inputs, toasts |
| `radius.lg` | 12 | Groups, XY pad, dialogs, popovers, panels |
| `radius.full` | half of short side | Switch track, badges, LEDs |

### 7.3 Strokes

| Token | pt | Use |
|---|---|---|
| `stroke.hairline` | 1 | Borders, grid, divider default, crosshair |
| `stroke.regular` | 1.5 | Icons, tick marks |
| `stroke.emphasis` | 2 | Selection outline, focus ring, learn outline, divider heavy variant |
| `stroke.arc.min` / `stroke.arc.max` | 3 / 8 | Knob arc width = clamp(0.08 × dial diameter, 3, 8) |

### 7.4 Canvas grid

| Token | Value | Rel. |
|---|---|---|
| `editor.grid.step` (default) | 8 pt | MVP |
| `editor.grid.stepOptions` | 4, 8, 16, 24 pt | MVP |
| `editor.grid.majorEvery` | 4 steps | MVP |
| `editor.grid.hideBelow` | Minor lines hidden when one step is < 6 pt on screen | MVP |

Snapping follows the grid step; positions and sizes are stored in whole points. Default control sizes below are multiples of 8 pt (and of 4 pt for minimums).

### 7.5 Touch targets and control sizes

- **Minimum touch target 44 × 44 pt** for every interactive surface element and every chrome element on touch platforms. On macOS chrome elements may be 28 pt (pointer), surface controls stay at 44 pt so a project behaves identically on iPad.
- Single documented exception: `keyboard` keys (white ≥ 36 pt wide, black ≥ 22 pt wide), so that an octave fits on iPhone; keys are at least 88 pt tall.
- Editor handles are drawn small but hit-tested at 44 pt (touch) or 16 pt (pointer).
- Non-interactive controls (`valueDisplay`, `led`, `meter`, `label`, `divider`, `group`) have no touch minimum.

Frame sizes include the label row (18 pt; 20 pt in `large` size class) where the control has one. The editor enforces the minimum.

| Control | Min (w × h) | Default (w × h) | Rel. |
|---|---|---|---|
| `knob` | 56 × 74 | 88 × 106 | MVP |
| `encoder` | 56 × 74 | 88 × 106 | V1 |
| `fader` vertical | 44 × 140 | 64 × 240 | MVP |
| `fader` horizontal | 140 × 44 | 240 × 64 | MVP |
| `button` (variant button) | 44 × 44 | 88 × 56 | MVP |
| `button` (variant switch) | 64 × 62 | 88 × 80 | V1 |
| `xyPad` | 120 × 138 | 240 × 258 | MVP |
| `drumPad` | 56 × 56 | 96 × 96 | MVP |
| `keyboard` | 252 × 88 | 576 × 160 | V1 |
| `valueDisplay` | 64 × 32 | 96 × 56 | V1 |
| `led` | 16 × 16 | 24 × 42 | V1 |
| `meter` (vertical) | 12 × 64 | 24 × 160 | V1 |
| `label` | 24 × 16 | 120 × 24 | MVP |
| `divider` | 16 × 8 | 240 × 8 | V1 |
| `group` | 64 × 64 | 320 × 240 | MVP |
| `pageSelector` | 88 × 44 | 352 × 44 | V1 |

Keyboard sizing: the minimum 252 × 88 pt is one octave of 7 white keys at 36 pt. The default 576 × 160 pt is two octaves plus the top C, 15 white keys at 38.4 pt. White-key width = frame width ÷ white-key count and must stay ≥ 36 pt; the key range itself is a control property (`DATA_MODEL.md`).

---

## 8. Depth and surfaces — MVP

There are no shadows, no blur and no translucency effects (R5). Depth is expressed by three means only:

1. **Tonal steps.** Higher layers are lighter: `sunken` (#0A0B0D) < `base` (#0E0F12) < `chrome` (#14161A) < `raised` (#1A1C21) < `overlay` (#24272E). A layer is always at least one step above what is under it.
2. **Hairline borders.** Every floating element (popover, dialog, toast, menu) has a 1 pt border: `border.strong` for popovers and menus, `border.default` for dialogs and toasts. Panels (toolbar, inspector, palette) are separated from the canvas by a 1 pt `border.subtle` edge.
3. **Scrim.** Modal dialogs dim everything behind them with `color.surface.scrim` (#000000 at 55 %), a single flat fill.

On the canvas: controls sit on `surface.base` or on a group's `surface.chrome` fill; control bodies are `surface.raised`. The canvas has no border in Performance Mode; in Edit Mode its bounds are a 1 pt `border.default` line and the outside is `surface.sunken`.

---

## 9. Motion — MVP

### 9.1 Tokens

| Token | Value | Use |
|---|---|---|
| `motion.duration.instant` | 0 ms | Default for everything not listed |
| `motion.duration.release` | 120 ms | Fade of press highlight after release (momentary/trigger button, drum pad hold end) |
| `motion.duration.triggerMin` | 120 ms | Minimum visible flash of a `trigger` button |
| `motion.duration.padDecay` | 180 ms | Drum-pad hit flash decay |
| `motion.duration.feedbackHold` | 200 ms | Feedback tick stays visible after the last incoming value |
| `motion.duration.activity` | 100 ms | MIDI in/out activity indicator |
| `motion.duration.chrome` | 160 ms | Popover, sheet, panel and toast enter |
| `motion.duration.chromeExit` | 120 ms | Popover, sheet, panel and toast exit |
| `motion.duration.learnPulse` | 1000 ms | One full period of the learn-armed outline pulse |
| `motion.duration.learnCaptured` | 600 ms | Learn confirmation outline |
| `motion.duration.holdConfirm` | 1000 ms | Hold-to-confirm ring (leaving Performance Mode; duration owned by `UI_UX_SPEC.md`, this is its default) |
| `motion.duration.toast` | 3000 ms info, 5000 ms warning; error toasts stay until dismissed | Toast visibility |
| `motion.easing.standard` | cubic-bezier(0.2, 0.0, 0.0, 1.0) | Enter transitions |
| `motion.easing.exit` | cubic-bezier(0.4, 0.0, 1.0, 1.0) | Exit transitions, decays |
| `motion.easing.linear` | linear | Pulses, hold-to-confirm ring |

### 9.2 What animates and what never does

**Animates (decoration only):** release fade of press highlights; drum-pad hit decay; feedback tick disappearance (instant off after hold, no fade); learn pulse and capture confirmation; chrome popovers, sheets, panels and toasts; hold-to-confirm ring; MIDI activity indicator.

**Never animates:**

- **A control under a finger.** Its value is drawn at the touch position on the next frame. No smoothing, inertia, overshoot or easing.
- **Any value.** Values received from MIDI feedback, preset recall or undo are drawn at their new value on the next frame, never tweened. A tween would show a value that was never sent or received.
- **Discrete state changes:** toggle on/off, switch thumb position, LED on/off, page change, Edit ↔ Performance mode change, selection.
- **Layout:** control positions and sizes, canvas zoom steps, orientation change re-layout.

**MIDI output never waits for animation.** Gesture → value → MIDI send happens on the input path (plan K8, gate G3); drawing reads the value later. No animation completion callback ever sends MIDI or changes a value.

### 9.3 Incoming MIDI feedback

1. The value is written to the `ValueStore`; on the next vblank the control's dynamic layer is redrawn at the new value.
2. If the control has a feedback binding, a **feedback tick** appears: a 4 pt filled circle in `color.state.feedback`, inset 4 pt from the top-right corner of the body, visible while values arrive and for `motion.duration.feedbackHold` (200 ms) after the last one, then removed without a fade.
3. While the control is touched, incoming values are ignored (plan K9) and no tick is shown.

### 9.4 Reduced motion

Following the operating system's "Reduce Motion" setting is `FUT (owner decision)`: no requirement asks for it and no port carries the setting (RISKS.md section 6, question 13). Until then every duration is the token value of §9.1.

---

## 10. Iconography

### 10.1 Style rules — MVP

- Grid 24 × 24 pt with 2 pt padding (live area 20 pt). Drawn at 16, 20, 24 or 28 pt.
- Stroke icons, `stroke.regular` (1.5 pt at 24 pt, scaled proportionally), round caps and joins; filled shapes only for status dots and the `play`/`stop`/`record` glyphs.
- Geometric, no perspective, no text inside icons.
- One colour per icon, from a text or state token.
- Stored as SVG path strings in `ms_design` (pure data); parsed once by `ms_ui_juce` into `juce::Path`; rendered into cached images per (icon, size, colour, scale). On controls, icons live in the static layer or are blitted as cached images (R4).

### 10.2 Built-in set for the app chrome — MVP

`add`, `delete`, `duplicate`, `copy`, `paste`, `undo`, `redo`, `edit`, `perform` (play triangle), `lock`, `unlock`, `settings`, `library`, `import`, `export`, `pageAdd`, `grid`, `snap`, `midiPort`, `learn` (target), `monitor` (waveform), `connected`, `disconnected`, `info`, `warning`, `error`, `check`, `close`, `chevronLeft`, `chevronRight`, `chevronDown`, `more`, `search`.

V1 additions for chrome: `alignLeft`, `alignCenterH`, `alignRight`, `alignTop`, `alignMiddle`, `alignBottom`, `distributeH`, `distributeV`, `groupItems`, `ungroupItems`, `preset`.

Control palette icons, one per control type: `ctl.knob`, `ctl.fader`, `ctl.button`, `ctl.xyPad`, `ctl.drumPad`, `ctl.label`, `ctl.group` (MVP); `ctl.encoder`, `ctl.keyboard`, `ctl.valueDisplay`, `ctl.led`, `ctl.meter`, `ctl.divider`, `ctl.pageSelector`, `ctl.switch` (V1).

### 10.3 Per-control icons — V1

Selectable in the inspector for `button` and `drumPad` (brief §6 "Font a ikonu"): `play`, `stop`, `record`, `pause`, `loop`, `rewind`, `fastForward`, `previous`, `next`, `metronome`, `mute`, `solo`, `arm`, `power`, `plus`, `minus`, `up`, `down`, `left`, `right`, `star`, `mic`, `headphones`, `speaker`, `waveSine`, `waveSquare`, `waveSaw`, `waveTriangle`, `filter`, `light`, `camera`, `scene`, `tap`. Icon above label when the body height ≥ 56 pt, else the icon replaces the label. Size: 20 pt (compact), 24 pt (regular), 28 pt (large).

---

## 11. Control anatomy and states

### 11.0 Common state treatments

Every control implements six visual states. Rows in the per-control tables add only what differs.

| State | Treatment | Layer | Non-hue cue |
|---|---|---|---|
| idle | As described per control | static + dynamic | — |
| touched | Control-specific highlight listed per control; shown on the first frame after touch-down, removed on the first frame after touch-up (except the fades in §9) | dynamic | shape or luminance change |
| disabled | All palette colours replaced by `color.control.disabledFill`, text by `color.text.disabled`; no touch response; value still shown | static re-render (R3) | luminance |
| updating from MIDI feedback | Value redrawn next frame; feedback tick (§9.3) | dynamic | tick shape |
| learn-armed | Overlay: 2 pt dashed outline (dash 6, gap 4) in `state.learnArmed`, offset 3 pt outside the frame, alpha pulsing 1.0 → 0.4 → 1.0 per `learnPulse`; badge "LEARN" (`2xs` semibold caps, `text.onColor` on `state.learnArmed`, `radius.full`, height 18, padding 6) centred on the top edge. On capture: solid outline in `state.learnCaptured` with `check` badge for 600 ms | overlay | dashed outline + text badge |
| selected in editor | Overlay: 2 pt solid `state.selected` outline offset 2 pt; 8 handles (corners and edge midpoints) 8 × 8 pt, `editor.handleFill` with 1.5 pt `state.selected` border, `radius.sm`/2. Multi-selection: outlines without handles plus a 1 pt dashed `state.selected` bounding box with handles. Hover (pointer): 1 pt `editor.hover` outline | overlay | outline + handles |

The **disabled** state is reserved. No requirement in `PRD.md` lets the user or the app disable a control, and `DATA_MODEL.md` has no property for it, so MVP and V1 do not implement it for controls and golden tests omit it. Its tokens are used by disabled chrome elements (for example Undo with an empty history).

Disconnected (Edit Mode only, overlay): a control whose bindings use a logical port with no connected endpoint shows a 16 pt circular badge with the `disconnected` icon in `text.onColor` on `state.disconnected`, centred on the top-right corner of the frame. In Performance Mode the connection state appears only in the chrome indicator (§12.8).

The label row is drawn only when the label is non-empty and the frame is tall enough (body minimum + label row); otherwise the label is hidden, never shrunk below 11 pt.

### 11.1 `knob` — MVP

```
     .-~~~~~-.        track arc 270°, gap at bottom
   /  .-----.  \      value arc from start (or centre) to value
  |  |  64   |  o <-- cap dot at value end
   \  '-----'  /
     '-.   .-'
       Cutoff         label row
```

| Aspect | Specification |
|---|---|
| Parts | Body disc, track arc, value arc, cap dot, value text (centre), label row |
| Static | Body disc (`surface.raised`, diameter = dial − 2 × (arc width + 4 pt)), track arc (`control.track`), label |
| Dynamic | Value arc (`palette.<slot>.base`, round caps), cap dot (diameter arc width + 4 pt, `text.primary`), value text |
| Geometry | `component.knob.sweepDegrees` = 270; start angle −135°, end +135° (0° = 12 o'clock); arc width = clamp(0.08 × dial, 3, 8) pt; dial = frame width |
| Value | Arc length proportional to normalised value; centre value text when `showValue` (default true) |
| Label/value | Value centred in the disc; label in the row below, centred |
| Touched | Cap dot diameter × 1.5; value arc uses `.bright` |
| Variants (V1) | `fillOrigin`: `start` (default) or `center` (arc grows both ways from 12 o'clock, for bipolar parameters) |
| Tokens | `color.surface.raised`, `color.control.track`, `palette.*`, `color.text.primary`, `type.size.*`, `component.knob.*` |

### 11.2 `encoder` — V1

| Aspect | Specification |
|---|---|
| Parts | Body disc, tick ring, position marker, value text, label row |
| Static | Body disc, ring of `component.encoder.tickCount` = 32 ticks (`control.tick`, 1.5 pt, 4 pt long) around the full 360°, label |
| Dynamic | Position marker: 6 pt dot in `palette.base` on the tick ring at the accumulated rotation angle (wraps, no stops); value text |
| Value | If a value is known (absolute mode or feedback received), centre text shows it; otherwise the centre is empty. The full 360° tick ring without a gap distinguishes it from a knob at a glance |
| Touched | Marker 9 pt and `.bright`; the two ticks either side of the marker drawn in `palette.dim` |
| Variants | none |
| Tokens | as knob plus `color.control.tick`, `component.encoder.tickCount` |

### 11.3 `fader` — MVP

```
 vertical          horizontal
  [ 96 ]           Volume          -6.0 dB
  |    |           [=============|------]
  |    |
  |====|  <- value line
  |####|  fill
  |####|
  Volume
```

| Aspect | Specification |
|---|---|
| Parts | Value row, bar track, fill, value line, label row |
| Static | Bar track (`control.track`, `radius.sm`), label |
| Dynamic | Fill from the minimum end to the value (`palette.base`, `radius.sm`), value line (4 pt thick, full bar width + 4 pt overhang each side, `text.primary`), value text |
| Geometry | Vertical: bar width = min(frame width − 16, 40) pt, centred; value row on top (18 pt), label row at bottom. Horizontal: one 18 pt row on top with label left-aligned and value right-aligned; bar height = min(frame height − 26, 40) pt |
| Value | Fill length proportional to value; value line marks the exact position |
| Touched | Fill uses `.bright`; value line 6 pt thick |
| Variants (V1) | `bar` (default); `cap`: 6 pt track, 28 × 16 pt hardware-style cap in `surface.raised` with `border.control` and a 2 pt `palette.base` centre line, fill 6 pt wide |
| Tokens | `color.control.track`, `palette.*`, `color.text.primary`, `radius.sm`, `component.fader.*` |

### 11.4 `button` — MVP (variant `switch` V1)

| Aspect | Variant `button` | Variant `switch` |
|---|---|---|
| Parts | Body, label (and icon, V1) | Track pill, thumb, label row |
| Static | Nothing state-dependent except label geometry | Label |
| Dynamic | Body fill, label colour | Track fill, thumb position |
| Off / idle | Body `palette.dim`, 1 pt `palette.base` border, label `text.primary` | Track `control.track` with 1 pt `border.control`, thumb `text.secondary` at left |
| On / pressed | Body `palette.base`, no border, label `palette.onColor` | Track `palette.base`, thumb `palette.onColor` at right |
| Geometry | Body = frame, `radius.md`; label centred, size class rules | Pill height = clamp(0.6 × (frame height − 18), 24, 36), width 1.75 × height, centred; thumb diameter = height − 6 |
| Behaviour visuals | **momentary**: on while held, release fades over `release`. **toggle**: on/off instant. **trigger**: on for at least `triggerMin` (120 ms), then fades over `release` | toggle only; momentary and trigger use variant `button` |
| Non-hue cue | Fill luminance (dim → base ≥ 3.7:1) and label colour inversion | Thumb position and filled vs hollow track |
| Value text | Not shown | Not shown |
| Tokens | `palette.*`, `color.text.primary`, `radius.md`, `motion.duration.release`, `motion.duration.triggerMin` | plus `color.control.track`, `color.border.control`, `radius.full` |

### 11.5 `xyPad` — MVP

```
 +--------------------------+
 | X 64  Y 100              |
 |       :                  |
 |.......O..................|  crosshair + puck
 |       :                  |
 +--------------------------+
  Filter XY
```

| Aspect | Specification |
|---|---|
| Parts | Field, quarter grid, crosshair, puck, readout, label row |
| Static | Field (`surface.raised`, `radius.lg`, 1 pt `border.default`), grid lines at 25/50/75 % (`border.subtle`, 1 pt), label |
| Dynamic | Crosshair: two 1 pt lines through the puck in `palette.base` at 60 % alpha (alpha byte `99`); puck: 28 pt circle `palette.base`; readout |
| Value | Puck centre = (x, y), y = 1 at top |
| Label/value | Readout top-left inside the field, inset 8 pt, `2xs`/`xs` tabular in `text.secondary`, format "X 64  Y 100"; label row below the field |
| Touched | Puck gets a 2 pt `text.primary` ring; crosshair opaque |
| Variants | none |
| Tokens | `color.surface.raised`, `color.border.*`, `palette.*`, `color.text.secondary`, `radius.lg` |

### 11.6 `drumPad` — MVP

| Aspect | Specification |
|---|---|
| Parts | Body, label, optional velocity text, (icon, V1) |
| Static | Nothing beyond geometry; label position cached |
| Dynamic | Body fill, label colour, velocity text |
| Idle | Body `palette.dim`, `radius.md`; label top-left inset 8 pt, `text.primary` |
| Hit / held | Body = mix(`palette.dim`, `palette.bright`, 0.4 + 0.6 × velocity) instantly; label `palette.onColor`. Held: stays. On release: decays to dim over `padDecay` (180 ms, `easing.exit`) |
| Incoming note feedback | Same as hit with the received velocity, decays immediately |
| Value | `showValue` default false; when true, last velocity (0–127) bottom-right inset 8 pt |
| Non-hue cue | Luminance (dim ↔ hit ≥ 3.7:1) |
| Tokens | `palette.*`, `radius.md`, `motion.duration.padDecay` |

### 11.7 `keyboard` — V1

| Aspect | Specification |
|---|---|
| Parts | White keys, black keys, octave labels, pressed overlays |
| Static | White keys `control.keyWhite` with 1 pt gaps (backdrop shows through), bottom corners `radius.sm`; black keys `control.keyBlack`, 60 % of key height, width 0.6 × white key; octave label "C3" on each C, `2xs` medium `text.onKey`, bottom-centred |
| Dynamic | Each sounding key (touch or incoming note) fills with `palette.base` plus a 4 pt bar of `color.text.onColor` inset 4 pt from the key's bottom; only that key's rectangle is repainted |
| Non-hue cue | The bottom bar (needed because light slots such as `yellow` are close in luminance to white keys) |
| Label | Control label hidden on the surface (keys carry octave labels); available to VoiceOver |
| Tokens | `color.control.keyWhite`, `color.control.keyBlack`, `color.text.onKey`, `palette.base`, `component.keyboard.*` |

### 11.8 `valueDisplay` — V1

| Aspect | Specification |
|---|---|
| Parts | Body, caption (label), value text, unit |
| Static | Body `surface.raised`, `radius.md`, 1 pt `border.subtle`; caption top-left inset 8 pt, `2xs` medium `text.secondary` |
| Dynamic | Value text, tabular, semibold, in `palette.base`; unit `text.tertiary`, one step smaller |
| Value size | Largest of `xs`/`md`/`lg`/`xl`/`2xl`/`3xl` whose line height ≤ 0.6 × body height |
| Variants | `align`: `center` (default), `right` |
| Tokens | `color.surface.raised`, `color.border.subtle`, `palette.base`, `color.text.*`, `type.size.*` |

### 11.9 `led` — V1

| Aspect | Specification |
|---|---|
| Parts | Lamp, label row |
| Static | Lamp outline 1 pt `border.default`, label |
| Dynamic | Off: lamp `palette.dim`. On (value ≥ 0.5): lamp `palette.base` plus a centre dot of 30 % diameter in `palette.bright` |
| Variants | `round` (default), `square` (`radius.sm`); `dimmable`: lamp = mix(dim, base, value) and dot shown when value ≥ 0.5 |
| Non-hue cue | Luminance and centre dot |
| Tokens | `palette.*`, `color.border.default` |

### 11.10 `meter` — V1

| Aspect | Specification |
|---|---|
| Parts | Track, fill, segment separators, label row |
| Static | Track `control.track`, `radius.sm`; for `segmented`, the separators are part of a static mask image (2 pt gaps in backdrop colour, segment length 4 pt) drawn over the fill as an image blit |
| Dynamic | Fill from the bottom (left, if horizontal) to the value |
| Colour modes | `single` (default): `palette.base`. `zones`: `palette.green` below 0.70, `palette.amber` 0.70–0.90, `palette.red` above 0.90 (`component.meter.zoneMid` = 0.70, `component.meter.zoneHigh` = 0.90) |
| Variants | `continuous` (default), `segmented`; orientation by frame aspect (taller than wide → vertical) |
| Value text | `showValue` default false |
| Tokens | `color.control.track`, `palette.*`, `component.meter.*` |

### 11.11 `label` — MVP

Static only; never repainted except on R3 events. Text in `text.primary` by default or any palette base; size from `type.size.2xs`–`2xl` (default `md`), weight (default `medium`), alignment left/centre/right (default left), vertically centred. Multi-line allowed with `type` line heights; overflow truncated with "…". No touch response. Tokens: `color.text.*`, `palette.*`, `type.*`.

### 11.12 `divider` — V1

Static only. A line centred across the frame's short side; horizontal when width ≥ height. Stroke `stroke.hairline` (default) or `stroke.emphasis` (variant `heavy`), colour `border.default`, square caps. Tokens: `color.border.default`, `stroke.*`.

### 11.13 `group` — MVP

| Aspect | Specification |
|---|---|
| Parts | Background, outline, title |
| Static | Everything; children draw above it and use the group fill as their backdrop (R9) |
| Variants | `filled` (default): `surface.chrome` fill, 1 pt `border.subtle`, `radius.lg`. `outlined` (V1): no fill, 1 pt `border.default`. `plain` (V1): nothing drawn |
| Title | Optional; top-left, inset 12 pt, `2xs` semibold caps, `type.tracking.caps`, `text.secondary`; title row 24 pt |
| States | No touch, no value; disabled not applicable; selection and learn overlays as §11.0 |
| Tokens | `color.surface.chrome`, `color.border.*`, `radius.lg`, `type.*` |

### 11.14 `pageSelector` — V1

| Aspect | Specification |
|---|---|
| Parts | Container, tabs (one per page), active indicator |
| Static | Container `surface.raised`, `radius.md`; tab labels; separators 1 pt `border.subtle` |
| Dynamic | Active tab fill `palette.base` inset 2 pt with `radius.sm`, label `palette.onColor` semibold; inactive labels `text.secondary` medium. Re-rendered only on page change |
| Geometry | Tabs share the length equally, each ≥ 44 × 44 pt; orientation by frame aspect; labels truncate |
| Non-hue cue | Fill and weight change |
| Tokens | `color.surface.raised`, `palette.*`, `color.text.secondary`, `radius.*` |

---

## 12. Application chrome — MVP unless marked

Chrome uses the app theme (`builtin.dark`), never the project theme (§13).

| # | Element | Specification |
|---|---|---|
| 12.1 | Toolbar | Height 52 pt (iPad, macOS), 44 pt (iPhone, V1). `surface.chrome`, bottom 1 pt `border.subtle`. Icon buttons 44 × 44 pt (28 × 28 on macOS), icon 22 pt `text.secondary`; toggled: icon `state.active` on `surface.pressed`, `radius.sm`. Title `lg` semibold `text.primary`. Horizontal padding `space.3` |
| 12.2 | Control palette | Side panel 280 pt wide (iPad, macOS); bottom sheet at 50 % height on iPhone (V1). Tiles 76 × 76 pt in a grid, gap `space.2`; `ctl.*` icon 28 pt `text.secondary`, caption `2xs` `text.secondary`; pressed tile `surface.pressed`. Drag preview: the control at default size with a 2 pt `state.selected` outline (editor chrome, outside the §2 budget) |
| 12.3 | Inspector | Side panel 320 pt (iPad, macOS), sheet on iPhone (V1). Section header `sm` semibold caps `text.secondary`, 32 pt tall. Rows 44 pt: field label `sm` `text.secondary`, value `md` `text.primary`. Inputs: `surface.sunken`, 1 pt `border.default`, `radius.md`, height 36 pt; focus 2 pt `accent.default` ring. Invalid input: 1 pt `state.error` border plus `error` icon and message `2xs` `state.error` below |
| 12.4 | Colour picker (in inspector) | 14 palette swatches, 32 pt circles in 44 pt cells, 7 per row. Selected: 2 pt `text.primary` ring with 2 pt gap and a `check` icon in `onColor`; slot name shown as text below the grid. V1: "Custom" cell opening a hex field and HSV picker |
| 12.5 | Page tabs | Height 44 pt in Edit Mode and in the Performance strip (§7.5). Tab min width 88 pt, padding `space.3`. Inactive `sm` medium `text.secondary`; active `sm` semibold `text.primary` with 2 pt `accent.default` underline. `pageAdd` button at the end (Edit only) |
| 12.6 | Canvas overlay | Grid: minor 1 pt `editor.gridMinor` lines, major 1 pt `editor.gridMajor`; Edit Mode only. Selection, handles, hover: §11.0. Alignment guides: 1 pt `editor.guide` lines extended across the canvas; distance labels `2xs` semibold `text.onColor` on `editor.guide`, `radius.full`, height 16 pt. Marquee selection: 1 pt `state.selected` border with fill `#38C8F01F`. Guides appear and disappear instantly |
| 12.7 | Dialogs, popovers, menus | Dialog: width 480 pt (iPad, macOS), screen width − 32 pt on iPhone; `surface.overlay`, 1 pt `border.default`, `radius.lg`, padding `space.6`; title `lg` semibold; body `md` `text.secondary`; buttons 44 pt tall, `radius.md`: primary `accent.default` + `text.onColor`, secondary `surface.pressed` + `text.primary`, destructive `state.error` + `text.onColor`; scrim behind. Popover/menu: max width 360 pt, `surface.overlay`, 1 pt `border.strong`, `radius.lg`, rows 44 pt, no arrow. Enter `chrome` 160 ms (opacity 0 → 1 and 8 pt slide), exit `chromeExit` 120 ms |
| 12.8 | Toasts | Bottom centre, 16 pt above the safe area; min height 44, max width 480 pt; `surface.overlay`, 1 pt `border.default`, `radius.md`, padding `space.3`; icon 18 pt in the state colour (`info` `text.secondary`, `warning`, `error`, `check` `state.success`) plus `md` `text.primary`. Never cover the canvas in Performance Mode: they appear only in Edit Mode or inside the Performance strip as a status line |
| 12.9 | Connection status indicator | 8 pt symbol + `sm` medium text (logical port summary, e.g. "main → IAC Bus 1"). Connected: filled circle `state.success`. Partial (some logical ports unmapped): half-filled circle `state.warning`. Disconnected: hollow 1.5 pt ring with a diagonal slash `state.disconnected`. None configured: hollow ring `text.tertiary`. MIDI activity: two 6 pt triangles (in ▼, out ▲) in `text.secondary`, lit `text.primary` for `activity` 100 ms. In Edit Mode a tap opens the MIDI connection screen; in Performance Mode the indicator is display-only (`UI_UX_SPEC.md`) |
| 12.10 | Performance strip | Top strip, 44 pt (§7.5), `surface.chrome`, 1 pt `border.subtle` below, inside the safe area. Contains page tabs, connection indicator and the `lock` exit button; the exit button shows a 2 pt `accent.default` progress ring filling over `holdConfirm`. Whether it is shown, hidden or collapsible is `UI_UX_SPEC.md`'s decision |

---

## 13. Theming model

| Aspect | Specification | Rel. |
|---|---|---|
| Built-in theme | `builtin.dark`: all values in §5 | MVP |
| Theme contents | `id`, `name`, `baseTheme` (always `builtin.dark` in V1), `colors` (map of `color.*` token → hex), `palette` (map of slot → base hex), `typeface` (family name or `system`) | MVP structure, V1 editing |
| What a custom theme may change | Any `color.*` semantic token, any palette slot base (derived colours are recomputed, §5.3), the typeface family | V1 |
| What it may not change | Primitives, `space.*`, `size.*`, `radius.*`, `stroke.*`, `type.size.*`, `motion.*`, component tokens, palette slot names | V1 |
| Validation | `ms_design` computes the §5.4 ratios for a custom theme and reports each failed pair as a warning (theme still usable) | V1 |
| Where the surface theme lives | In the project file, so a shared surface looks the same on every device. MVP projects reference `builtin.dark`; V1 projects may embed a custom theme | MVP / V1 |
| App chrome theme | Always the app theme `builtin.dark`; not user-changeable | MVP |
| Missing font | If a project theme names a typeface not installed on the device, the system typeface is used and the editor shows a warning | V1 |
| Built-in light or high-contrast theme | Not planned; see open question Q2 | FUT |

---

## 14. Accessibility

### 14.1 Contrast — MVP

The guarantees in §5.4 are unit-tested in `ms_design` for `builtin.dark`. Custom themes and custom colours are validated with warnings (V1).

### 14.2 Colour-blind safety — MVP

- Every state has a non-hue cue (§5.5, per-control tables).
- The palette spans lightness from `gray` (5.31:1 on raised) to `yellow` (12.07:1), so neighbouring slots are usually distinguishable by lightness. Known close pairs: `green`/`teal`/`cyan` and `red`/`magenta` for deuteranopia and protanopia; the colour picker therefore always shows the slot name as text.
- `zones` meter colours (green/amber/red) are redundant with position: the zone thresholds are fixed and the fill length carries the value.
- Golden tests render every control state also through a greyscale filter; two states that produce identical greyscale images fail (§15).

### 14.3 VoiceOver — FUT (owner decision)

No requirement in `PRD.md` asks for screen-reader support, so it is not part of MVP or V1 (see the open questions in `RISKS.md`). The mapping below is the proposal to implement if the owner adds it.

Implemented with `juce::AccessibilityHandler` in `ms_ui_juce`; strings come from the presentation model.

| Control | Role | Label | Value | Actions |
|---|---|---|---|---|
| `knob`, `fader`, `encoder` | slider (adjustable) | control `name`, else label, else "Knob 3" (type + index) | formatted display value with unit | increment/decrement by the control's step, else 5 % of range |
| `button` | button / toggle button | name | toggle: "on"/"off" | press |
| `xyPad` | group with two adjustable children "X" and "Y" | name | each child's value | increment/decrement per axis |
| `drumPad` | button | name | — | press (velocity 100) |
| `keyboard` | group | name | "C3 to C5" | keys not individually exposed (Q4) |
| `valueDisplay`, `meter`, `led` | static text / progress indicator | name | value or "on"/"off" | none |
| `label` | static text | text | — | none |
| `group`, `pageSelector` | group / tab list | title or name | current page for `pageSelector` | select page |
| `divider` | ignored | — | — | — |

Chrome: every icon-only button has a text label equal to its tooltip.

### 14.4 Text scaling for chrome — FUT (owner decision)

Not part of MVP or V1 for the same reason as §14.3; it would also need a new platform port. The proposal:

On iOS and iPadOS, `platform_apple` reports the content size category; chrome text sizes are multiplied by: XS 0.82, S 0.88, M 0.94, L 1.00 (default), XL 1.12, XXL 1.24, XXXL and all accessibility sizes 1.35 (cap, Q5). Row heights grow with text; hit targets never shrink. On macOS the scale is 1.00. Surface text never scales (§6.4).

---

## 15. Implementation mapping — MVP

### 15.1 `ms_design` (domain, pure C++20, no JUCE)

Owns the token values and the colour maths; has no knowledge of drawing. Proposed types (final signatures in `ARCHITECTURE.md`):

| Type / function | Responsibility |
|---|---|
| `Rgba` | 8-bit sRGB colour with alpha; parse/format `#RRGGBB[AA]` |
| `TokenId` | Strong type over the dotted name; validated against the §3.2 grammar |
| `TokenValue` | `std::variant<Rgba, Points, Milliseconds, CubicBezier, FontWeight, std::string>` |
| `Theme` | Sparse overrides as stored in the project (`colors`, `palette`, `typeface`) |
| `ResolvedTheme` | Every semantic and component token with a value; palette slots with `base`, `dim`, `bright`, `onColor` |
| `resolveTheme(const Theme&) -> Result<ResolvedTheme>` | §3.3 resolution, unknown tokens become warnings |
| `deriveSlotColours(Rgba base, Rgba raised) -> SlotColours` | §5.3 algorithm |
| `contrastRatio(Rgba, Rgba) -> double` | WCAG 2.x formula |
| `builtinDark() -> const ResolvedTheme&` | The values in this document |
| `IconSet` | Icon id → SVG path string |

Tests in `ms_design`: every token value in §4–§9 is asserted against a table copied from this document; every ratio in §5.4 is recomputed and checked against its guarantee; the §5.2 table is regenerated from §5.3 and must match.

### 15.2 `ms_presentation` (pure C++20)

Computes per-control geometry and state from the model, the `ValueStore` and the resolved theme: arc angles, fill rectangles, size class, value string, which overlay states apply, the backdrop colour (R9) and a static-cache key (hash of every R3 input). For every control type one pure function turns that into two display lists (`DrawList`), one for the static layer and one for the dynamic layer, made of the closed primitive set defined in `ARCHITECTURE.md` (rectangle, rounded rectangle, ellipse, arc, line, path, text in a rectangle, icon) with colours and fonts already resolved. The anatomy tables of §11 are therefore implemented here, not in the adapter. Unit-testable without JUCE; display lists are compared as text snapshots.

### 15.3 `ms_ui_juce` (adapter)

- `MsLookAndFeel` converts `ResolvedTheme` into `juce::Colour`, `juce::Font` and float values once per theme change.
- One generic `ControlView` serves every control type. It renders the static display list into the cache when the cache key changes and the dynamic display list each frame it is dirty, following §2. `DrawListRenderer` maps each primitive to a `juce::Graphics` call. A new control type adds no code here.
- `EditorOverlay` draws §11.0 overlays and §12.6; `AppChrome` draws §12.
- No literal colours or sizes: everything comes from `ResolvedTheme` (enforced by the lint rule in `AGENTS.md`).

### 15.4 Golden-image tests

Every control type has golden images for each implemented state in §11.0 (idle, touched, feedback, learn-armed, selected) and each variant, at value 0, 0.5 and 1, at minimum and default size, at 1x and 2x scale, plus greyscale copies for §14.2. Images are rendered off-screen through `DrawListRenderer` with JUCE's software renderer for determinism; the device renderer is covered by on-device frame-time measurement. Matrix, tolerance and update procedure are in `TESTING.md`.

---

## 16. Open design questions for the owner

| # | Question | Proposal in this draft |
|---|---|---|
| Q1 | Is the proposed identity right: neutral dark greys, cyan tooling accent, warm amber as default control colour, flat ring-style knobs? | As written; the owner reviews golden images of all controls before MVP UI work starts |
| Q2 | Is a built-in light or high-contrast theme wanted for daylight or outdoor stages? | Not planned (FUT); custom themes (V1) can approximate it |
| Q3 | Should incoming MIDI feedback show the feedback tick, or only move the value? | Tick shown (§9.3) |
| Q4 | Should keyboard keys be individually accessible to VoiceOver? | Not in V1 |
| Q5 | Is capping chrome text scaling at 1.35× acceptable? | Yes, to keep the editor usable on iPad |
| Q6 | Should meters get peak-hold markers? | Not included; it would be a new feature beyond brief §6 |
| Q7 | Default colour for new controls: one colour (`amber`) or rotating through the palette as controls are added? | One colour |
| Q8 | Should the app support the screen reader (§14.3) and system text scaling (§14.4)? The brief does not ask for either. | Not in MVP or V1; proposal: screen-reader labels before an App Store release |
