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
| P6 | **Space belongs to the performer.** | "Maximální využití dostupného prostoru." / "Čisté a minimalistické rozhraní." | Performance Mode chrome is one floating capsule in the top bar row (§12.10). Control bodies have at most 8 pt inner padding; labels sit in a single 18 pt row. No ornamental frames around the canvas. |
| P7 | **Smooth by budget, not by effects.** Smoothness comes from holding 60 fps (120 fps on ProMotion), not from animation. | "Plynulé animace." | The rendering rules in §2 apply to every control and are checked in review and by the G2 benchmark. |

---

## 2. Rendering budget rules — MVP

Rendering runs on the CPU through CoreGraphics (plan K10, gate G2). Gate G2: 64 knobs, 16 meters and 8 XY pads updating at once, 99 % of frames within 16.7 ms (8.3 ms on 120 Hz). Every rule below is binding for every control type; each can be checked by reading the code or by the benchmark.

| Rule | Statement |
|---|---|
| R1 Two layers | Every control view draws exactly two layers: a **static layer** and a **dynamic layer**. The anatomy table of each control (§11) assigns every part to one of them. |
| R2 Static cache | The static layer is rendered once into a `juce::Image` at physical pixel size (logical size × display scale) and blitted with an identity transform (no scaling, no rotation). |
| R3 Invalidation | The static cache is invalidated only by: size change, display-scale change, theme change, `style` change, label text change, enabled/disabled change, editor/performance mode change. A value change, a touch, MIDI feedback, learn arming or selection never invalidates it. |
| R4 Dynamic primitives | The dynamic layer may use only: solid fills of rectangles, rounded rectangles and ellipses; strokes of lines and circular arcs (at most 4 path segments per control); blits of pre-rendered images (icons, glyph strips); one text run of at most 12 glyphs using a cached `juce::Font`. **Event-driven controls** (`button`, including its `switch` variant, and `drumPad`) change their dynamic layer on press, release and inbound value change only (plus the short fade that follows, §9.5), not continuously. Their dynamic layer may in addition contain one rounded-rectangle fill, one rounded-rectangle stroke and the label as one text run up to the label limit (64 characters, `DATA_MODEL.md` §4.0), truncated to the body (§6.4). `pageSelector` (V1) is also event-driven: it changes only when the page changes, and its dynamic layer may redraw the active tab fill and every tab label, one text run per tab, each truncated to its tab. |
| R5 Forbidden | Anywhere in a control, both layers: drop shadows, blur, glow, `juce::ImageEffectFilter`, `Component::setAlpha` (it creates a transparency layer), gradients, path clipping. In the dynamic layer additionally: new `juce::Path` construction from SVG data, font creation, text layout of more than one run. |
| R6 Translucency | At most two translucent flat fills per control per frame (for example the XY crosshair). |
| R7 Repaint region | A value change repaints only the dynamic bounds of that control (`repaint(Rectangle)`), never the parent, page or canvas. |
| R8 Frame coalescing | Repaints are requested at most once per control per display frame, from the vblank-driven update (plan K8). Incoming MIDI never triggers a repaint directly. |
| R9 Opaque controls | Control components are opaque (`setOpaque(true)`). The static layer begins with a fill of the backdrop colour beneath the control (`color.surface.base` or the enclosing group's fill). Where two control frames overlap, the upper one is marked non-opaque by the presentation model; this is allowed but slower. |
| R10 String caching | The value string is regenerated only when the formatted string changes (string comparison); its glyph arrangement is cached per string. |
| R11 Idle means no work | No control runs a timer while nothing changes. An animation (§9) registers with a shared animator only while it runs. Painters hold no time or animation state: `presentation::SurfaceAnimator` (`ARCHITECTURE.md` §5.15, §7.4) computes the progress values of §9.5 once per frame from `Clock` and passes them in `DynamicPaintInput`. |
| R12 Overlays separate | Editor overlays (selection, handles, guides, grid, learn outline, disconnected badge) are drawn in a separate overlay component above the controls and never touch control caches. |
| R13 Per-control budget | Provisional: median dynamic-layer paint ≤ 0.08 ms per control on the G2 iPad, measured by the `TESTING.md` harness. The final number is fixed after G2. |

---

## 3. Token architecture — MVP

### 3.1 Tiers

| Tier | Prefix | Contains | Overridable by a theme | Referenced by |
|---|---|---|---|---|
| Primitive | `primitive.` | Raw values with no meaning: the neutral ramp, hue values, the black used for scrims. | No | Semantic tokens only |
| Semantic | `color.`, `palette.`, `type.`, `space.`, `size.`, `radius.`, `stroke.`, `motion.`, `editor.` | Values with a role: "base surface", "secondary text", "fast duration". | Colour tokens and `palette.*` slot bases (V1); typeface family (V1). Geometry and motion: no. | Component tokens, chrome code, control `style` |
| Component | `component.<controlType>.` | Values specific to one control type: knob sweep angle, fader thumb thickness; `component.control.` holds dimensions shared by every control type. Full list in §3.5. | No | `ms_presentation` geometry and `ms_ui_juce` drawing of that control |

Geometry and motion are never themeable, so a project looks the same size and moves the same way in every theme (P5, WYSIWYG).

### 3.2 Naming convention

- Format: `<group>.<role>[.<variant>][.<state>]`. Segments are lowerCamelCase ASCII; dots separate segments. Examples: `color.surface.base`, `color.text.onColor`, `palette.amber.dim`, `component.knob.sweepDegrees`.
- Control type ids inside component tokens are the canonical ids: `knob`, `encoder`, `fader`, `button`, `xyPad`, `drumPad`, `keyboard`, `valueDisplay`, `led`, `meter`, `label`, `divider`, `group`, `pageSelector`. `control` in place of a type id names a value shared by every control type.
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

New controls get `palette.amber`. Hue is reserved for controls (Night Desk, U1): the app chrome and the editor tooling are ivory on graphite, so a hue on screen always means a control. The built-in projects colour controls by function (transport green/red, macros amber, FX teal, mixer white, mute yellow, solo blue, arm red, notes orange).

### 3.5 Component tokens

Every dimension in the anatomy tables of §11 is one of these tokens. Painters take every dimension from this table, or from a semantic token that §11 names, never from a literal (P5). A value written as a semantic token is an alias and follows that token. Component tokens are not themeable (§3.1). **Rel.** follows the control type and the feature (variant, overlay) the token belongs to. Units: `pt` logical points; `deg` degrees; `ratio` a factor or a fraction 0–1; `count` a whole number.

| Token | Value | Unit | Rel. | Use |
|---|---|---|---|---|
| `component.control.labelRowHeight` | 18 | pt | MVP | Label row of every control that has one (§7.5, §11.0) |
| `component.control.labelRowHeightLarge` | 20 | pt | MVP | Label row in the `large` size class |
| `component.control.feedbackTickDiameter` | 4 | pt | MVP | Feedback tick circle (§9.3) |
| `component.control.feedbackTickInset` | 4 | pt | MVP | Feedback tick inset from the body's top-right corner |
| `component.control.learnOutlineWidth` | `stroke.emphasis` (2) | pt | MVP | Learn-armed outline (§11.0) |
| `component.control.learnOutlineDash` | 6 | pt | MVP | Learn-armed outline dash length |
| `component.control.learnOutlineGap` | 4 | pt | MVP | Learn-armed outline gap length |
| `component.control.learnOutlineOffset` | 3 | pt | MVP | Learn-armed outline offset outside the frame |
| `component.control.learnPulseMinAlpha` | 0.4 | ratio | MVP | Lowest alpha of the learn pulse |
| `component.control.learnBadgeHeight` | 18 | pt | MVP | "LEARN" badge height |
| `component.control.learnBadgePadding` | 6 | pt | MVP | "LEARN" badge horizontal padding |
| `component.control.selectionOutlineWidth` | `stroke.emphasis` (2) | pt | MVP | Selection outline |
| `component.control.selectionOutlineOffset` | 2 | pt | MVP | Selection outline offset outside the frame |
| `component.control.handleSize` | 8 | pt | MVP | Resize handle side |
| `component.control.handleBorderWidth` | `stroke.regular` (1.5) | pt | MVP | Resize handle border |
| `component.control.handleRadius` | 2 | pt | MVP | Resize handle corner radius (`radius.sm` / 2) |
| `component.control.selectionBoxWidth` | `stroke.hairline` (1) | pt | MVP | Multi-selection bounding box |
| `component.control.hoverOutlineWidth` | `stroke.hairline` (1) | pt | MVP | Pointer hover outline |
| `component.control.disconnectedBadgeDiameter` | 16 | pt | MVP | Disconnected badge (§11.0) |
| `component.knob.sweepDegrees` | 270 | deg | MVP | Track and value arc sweep |
| `component.knob.arcWidthRatio` | 0.08 | ratio | MVP | Arc width = clamp(ratio × dial, `stroke.arc.min`, `stroke.arc.max`) |
| `component.knob.bodyGap` | 4 | pt | MVP | Gap between arc and body disc |
| `component.knob.pointerWidth` | 3 | pt | MVP | Pointer line on the disc (round caps) |
| `component.knob.pointerInnerRatio` | 0.35 | ratio | MVP | Pointer starts at this × disc radius from the centre |
| `component.knob.pointerOuterRatio` | 0.9 | ratio | MVP | Pointer ends at this × disc radius |
| `component.knob.detentWidth` | 2 | pt | MVP | Centre detent mark of a bipolar knob, at 12 o'clock across the arc |
| `component.knob.valueRowHeight` | 16 | pt | MVP | Value row below the dial |
| `component.encoder.tickCount` | 32 | count | V1 | Ticks on the ring |
| `component.encoder.tickWidth` | `stroke.regular` (1.5) | pt | V1 | Tick stroke |
| `component.encoder.tickLength` | 4 | pt | V1 | Tick length |
| `component.encoder.markerDiameter` | 6 | pt | V1 | Position marker |
| `component.encoder.markerDiameterTouched` | 9 | pt | V1 | Position marker when touched |
| `component.fader.valueRowHeight` | 18 | pt | MVP | Value row (vertical); label-and-value row (horizontal) |
| `component.fader.capTrackWidth` | 8 | pt | MVP | Slot across the axis |
| `component.fader.capWidth` | 40 | pt | MVP | Cap across the axis |
| `component.fader.capHeight` | 20 | pt | MVP | Cap along the axis |
| `component.fader.capBorderWidth` | `stroke.hairline` (1) | pt | MVP | Cap border |
| `component.fader.capLineThickness` | 2 | pt | MVP | Cap centre line |
| `component.fader.capLineInset` | 4 | pt | MVP | Cap centre line inset from the cap's ends across the axis |
| `component.fader.capFillWidth` | 8 | pt | MVP | Lamp fill inside the slot |
| `component.fader.tickCount` | 5 | count | MVP | Printed scale ticks, evenly along the travel |
| `component.fader.tickLength` | 6 | pt | MVP | Tick length (the bipolar centre tick is twice as long) |
| `component.fader.tickGap` | 8 | pt | MVP | Space between the ticks and the slot |
| `component.button.borderWidth` | `stroke.hairline` (1) | pt | MVP | Off-state border |
| `component.button.labelInset` | 8 | pt | MVP | Space kept between label and body edge, left and right |
| `component.button.labelInvertAt` | 0.5 | ratio | MVP | `pressHighlight` from which the label uses `palette.onColor` |
| `component.button.lampHeight` | 4 | pt | MVP | Lamp strip at the top of the body |
| `component.button.lampInset` | 6 | pt | MVP | Lamp strip inset from the body's top edge |
| `component.button.heldRingWidth` | `stroke.emphasis` (2) | pt | MVP | Ring around a button held by a finger |
| `component.button.heldRingOffset` | 2 | pt | MVP | Gap between the held ring and the body |
| `component.button.switchHeightRatio` | 0.6 | ratio | V1 | Pill height factor |
| `component.button.switchHeightMin` | 24 | pt | V1 | Smallest pill height |
| `component.button.switchHeightMax` | 36 | pt | V1 | Largest pill height |
| `component.button.switchWidthRatio` | 1.75 | ratio | V1 | Pill width = height × this |
| `component.button.switchThumbInset` | 6 | pt | V1 | Thumb diameter = pill height − this |
| `component.button.switchBorderWidth` | `stroke.hairline` (1) | pt | V1 | Off-state track border |
| `component.xyPad.borderWidth` | `stroke.hairline` (1) | pt | MVP | Field border |
| `component.xyPad.gridDivisions` | 4 | count | MVP | Grid lines at 25, 50 and 75 % |
| `component.xyPad.gridDot` | 2 | pt | MVP | Side of a printed grid dot at the 25/50/75 % crossings |
| `component.xyPad.crosshairWidth` | `stroke.hairline` (1) | pt | MVP | Crosshair lines |
| `component.xyPad.crosshairAlpha` | 0.6 | ratio | MVP | Crosshair alpha when not touched (byte `99`) |
| `component.xyPad.puckDiameter` | 28 | pt | MVP | Puck |
| `component.xyPad.puckRingWidth` | `stroke.emphasis` (2) | pt | MVP | Puck ring |
| `component.xyPad.puckCoreDiameter` | 10 | pt | MVP | Filled puck core |
| `component.xyPad.readoutInset` | 8 | pt | MVP | Readout inset from the field's top-left corner |
| `component.drumPad.labelInset` | 8 | pt | MVP | Label inset from the body's top-left corner |
| `component.drumPad.valueInset` | 8 | pt | MVP | Velocity text inset from the body's bottom-right corner |
| `component.drumPad.hitLevelMin` | 0.4 | ratio | MVP | Hit brightness at velocity 0 (§11.6) |
| `component.drumPad.labelInvertAt` | 0.5 | ratio | MVP | `padLevel` from which the label uses `palette.onColor` |
| `component.keyboard.keyGap` | 1 | pt | V1 | Gap between white keys |
| `component.keyboard.blackKeyHeightRatio` | 0.6 | ratio | V1 | Black key height ÷ key height |
| `component.keyboard.blackKeyWidthRatio` | 0.6 | ratio | V1 | Black key width ÷ white key width |
| `component.keyboard.pressedBarHeight` | 4 | pt | V1 | Bar on a sounding key |
| `component.keyboard.pressedBarInset` | 4 | pt | V1 | Bar inset from the key's bottom |
| `component.valueDisplay.borderWidth` | `stroke.hairline` (1) | pt | V1 | Body border |
| `component.valueDisplay.captionInset` | 8 | pt | V1 | Caption inset from the body's top-left corner |
| `component.valueDisplay.valueHeightRatio` | 0.6 | ratio | V1 | Largest value line height ÷ body height |
| `component.led.outlineWidth` | `stroke.hairline` (1) | pt | V1 | Lamp outline |
| `component.led.dotRatio` | 0.3 | ratio | V1 | Centre dot diameter ÷ lamp diameter |
| `component.led.onThreshold` | 0.5 | ratio | V1 | Value from which the lamp is on |
| `component.meter.zoneMid` | 0.70 | ratio | V1 | Start of the amber zone |
| `component.meter.zoneHigh` | 0.90 | ratio | V1 | Start of the red zone |
| `component.meter.segmentGap` | 2 | pt | V1 | Gap between segments (`segmented`) |
| `component.meter.segmentLength` | 4 | pt | V1 | Segment length (`segmented`) |
| `component.divider.lineWidth` | `stroke.hairline` (1) | pt | V1 | Variant `hairline` |
| `component.divider.lineWidthHeavy` | `stroke.emphasis` (2) | pt | V1 | Variant `heavy` |
| `component.group.borderWidth` | `stroke.hairline` (1) | pt | MVP | Outline of `filled` (MVP) and `outlined` (V1) |
| `component.group.titleInset` | 12 | pt | MVP | Title inset from the top-left corner |
| `component.group.titleRowHeight` | 24 | pt | MVP | Title row |
| `component.group.ruleWidth` | `stroke.hairline` (1) | pt | MVP | Rule after the legend of a `ruled` group |
| `component.group.ruleGap` | 8 | pt | MVP | Space between the legend and its rule |
| `component.pageSelector.separatorWidth` | `stroke.hairline` (1) | pt | V1 | Tab separators |
| `component.pageSelector.activeInset` | 2 | pt | V1 | Active tab fill inset |
| `component.pageSelector.tabMinSize` | 44 | pt | V1 | Smallest tab side (§7.5) |

The `label` control has no component tokens; it uses `type.*` and `color.*` only.

---

## 4. Primitive tokens — MVP

| Token | Hex | Token | Hex |
|---|---|---|---|
| `primitive.neutral.0` | `#0A0A09` | `primitive.neutral.8` | `#57544D` |
| `primitive.neutral.1` | `#121211` | `primitive.neutral.9` | `#6E6A61` |
| `primitive.neutral.2` | `#161615` | `primitive.neutral.10` | `#938E83` |
| `primitive.neutral.3` | `#1C1C1A` | `primitive.neutral.11` | `#ABA699` |
| `primitive.neutral.4` | `#252522` | `primitive.neutral.12` | `#E6E2D6` |
| `primitive.neutral.5` | `#2E2D29` | `primitive.neutral.13` | `#ECE8DC` |
| `primitive.neutral.6` | `#36352F` | `primitive.neutral.14` | `#FFFFFF` |
| `primitive.neutral.7` | `#4A4842` | `primitive.black` | `#000000` |

Night Desk neutrals are warm graphite (a little red and green over blue) with ivory text, so the screen reads as a lit instrument panel rather than a cool app. `#2A2A27` (track) and `#262624` (subtle border) sit between steps 4 and 5.

Hue primitives `primitive.hue.<slot>` carry the base values of the palette in §5.2 (same names, same hex).

---

## 5. Colour

### 5.1 Default dark theme `builtin.dark` — MVP

**Surfaces**

| Token | Hex | Primitive | Use |
|---|---|---|---|
| `color.surface.sunken` | `#0A0A09` | neutral.0 | Area outside the canvas in Edit Mode; text input wells; XY pad well |
| `color.surface.base` | `#121211` | neutral.1 | Canvas background (both modes), app background |
| `color.surface.chrome` | `#161615` | neutral.2 | Toolbar group, palette, inspector, Performance capsule, page capsule, `filled` group fill |
| `color.surface.raised` | `#1C1C1A` | neutral.3 | Control bodies (knob disc, button off), value display, list cards |
| `color.surface.overlay` | `#252522` | neutral.4 | Popovers, dialogs, menus, toasts |
| `color.surface.pressed` | `#2E2D29` | neutral.5 | Pressed or toggled chrome button background |
| `color.surface.scrim` | `#0000008C` | black @ 55 % | Behind modal dialogs |

**Text**

| Token | Hex | Use |
|---|---|---|
| `color.text.primary` | `#ECE8DC` | Touched values, legends, titles, knob pointer |
| `color.text.secondary` | `#ABA699` | Inspector field labels, idle tab labels, XY readout, group legends |
| `color.text.tertiary` | `#938E83` | Hints, placeholders, units, control values at rest |
| `color.text.disabled` | `#57544D` | Disabled text (exempt from contrast minimums) |
| `color.text.onColor` | `#121211` | Text and icons on palette, accent and state fills |
| `color.text.onKey` | `#5A564D` | Octave labels on white keys |

**Borders and control parts**

| Token | Hex | Use |
|---|---|---|
| `color.border.subtle` | `#262624` | Separators on base/chrome, `filled` group outline |
| `color.border.default` | `#36352F` | Panel and dialog borders, canvas bounds, divider, knob disc ring, button off border, XY well, group rule |
| `color.border.strong` | `#4A4842` | Popover border, editor hover outline |
| `color.border.control` | `#6E6A61` | Boundaries that identify an interactive element (≥ 3:1 on base, chrome, raised); fader cap border |
| `color.control.track` | `#2A2A27` | Unfilled part of arcs, fader slots, meters, switch track |
| `color.control.tick` | `#4A4842` | Printed fader ticks, encoder tick ring |
| `color.control.cap` | `#2E2D29` | Fader cap body |
| `color.control.keyWhite` | `#E6E2D6` | White keys |
| `color.control.keyBlack` | `#161615` | Black keys |
| `color.control.disabledFill` | `#36352F` | Replaces every palette colour of a disabled control |

**Accent and states**

| Token | Hex | Use |
|---|---|---|
| `color.accent.default` | `#ECE8DC` | App accent, ivory (no hue in the chrome, U1): active tool, focus ring, primary button, active page tab underline |
| `color.accent.bright` | `#FFFFFF` | Pressed primary button |
| `color.accent.dim` | `#2E2D29` | Selected list row, selected palette tile background |
| `color.state.active` | `#ECE8DC` | Active or toggled chrome element (alias of accent) |
| `color.state.pressed` | `#2E2D29` | Chrome pressed background (alias of `color.surface.pressed`) |
| `color.state.disabled` | `#57544D` | Disabled chrome icons and text (alias of `color.text.disabled`) |
| `color.state.selected` | `#ECE8DC` | Editor selection outline and handle borders |
| `color.state.learnArmed` | `#B98CFF` | MIDI-learn armed outline and badge |
| `color.state.learnCaptured` | `#3DD68C` | Learn completed confirmation |
| `color.state.feedback` | `#ECE8DC` | Incoming-MIDI feedback tick |
| `color.state.disconnected` | `#938E83` | Port not connected (indicator, editor badge) |
| `color.state.error` | `#F55555` | Errors, destructive buttons |
| `color.state.warning` | `#FFB224` | Warnings, partial connection |
| `color.state.success` | `#3DD68C` | Connected, saved |

**Editor overlay** (Edit Mode only)

| Token | Hex | Use |
|---|---|---|
| `color.editor.gridMinor` | `#1C1C1A` | Minor grid lines |
| `color.editor.gridMajor` | `#252522` | Major grid lines (every 4th) |
| `color.editor.guide` | `#F06BD0` | Alignment guides and distance labels |
| `color.editor.handleFill` | `#ECE8DC` | Resize handle fill |
| `color.editor.hover` | `#4A4842` | Pointer hover outline (macOS) |

### 5.2 User accent palette — MVP

Fourteen named slots, chosen in the inspector per control. Every base value has at least 3:1 contrast against `color.surface.raised` and `color.control.track` (WCAG 1.4.11 for graphical objects), and its dim variant differs from the base by at least 3.7:1 so on/off is legible without hue. Contrast values are computed.

| Slot | `palette.<slot>.base` | `.dim` | `.bright` | `.onColor` | base : raised | base : track | base : dim |
|---|---|---|---|---|---|---|---|
| `red` | `#F55555` | `#4C2927` | `#F88080` | `#121211` | 5.13 | 4.33 | 3.82 |
| `orange` | `#FF8A3D` | `#4E3422` | `#FFA76E` | `#121211` | 7.28 | 6.14 | 4.87 |
| `amber` | `#FFB224` | `#4E3D1C` | `#FFC55B` | `#121211` | 9.46 | 7.98 | 5.80 |
| `yellow` | `#F2C230` | `#4B411F` | `#F5D164` | `#121211` | 10.19 | 8.59 | 6.04 |
| `lime` | `#A6E34A` | `#3A4825` | `#BCEA77` | `#121211` | 11.14 | 9.40 | 6.42 |
| `green` | `#3DD68C` | `#234533` | `#6EE0A9` | `#121211` | 9.10 | 7.67 | 5.68 |
| `teal` | `#2BD3C0` | `#1F443F` | `#60DED0` | `#121211` | 9.09 | 7.66 | 5.71 |
| `cyan` | `#38C8F0` | `#224249` | `#6AD6F4` | `#121211` | 8.69 | 7.33 | 5.50 |
| `blue` | `#5AB4FF` | `#2A3D4C` | `#83C7FF` | `#121211` | 7.65 | 6.45 | 5.03 |
| `indigo` | `#8B8CFF` | `#34354C` | `#A8A9FF` | `#121211` | 5.93 | 5.00 | 4.14 |
| `violet` | `#B98CFF` | `#3F354C` | `#CBA9FF` | `#121211` | 6.71 | 5.66 | 4.53 |
| `magenta` | `#F06BD0` | `#4B2D42` | `#F490DC` | `#121211` | 6.27 | 5.29 | 4.40 |
| `white` | `#E6E2D6` | `#484843` | `#ECE9E0` | `#121211` | 13.18 | 11.11 | 7.10 |
| `gray` | `#8A909B` | `#343636` | `#A7ACB4` | `#121211` | 5.32 | 4.48 | 3.79 |

Night Desk retuned `red` (less pink), `yellow` (warmer, away from `amber` less), `blue` (lighter, apart from `cyan` and `indigo`) and `white` (ivory). `ms_design` stores only the bases and derives the other three columns with §5.3.

Slot roles inside a control: **base** = value fill, active state, lit LED, lit button body; **dim** = idle body of pads and LEDs (off), unlit button lamp strip; **bright** = pressed highlight and drum-pad hit peak; **onColor** = text and icons on a base or bright fill.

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

| Foreground | base `#121211` | chrome `#161615` | raised `#1C1C1A` | overlay `#252522` |
|---|---|---|---|---|
| `text.primary` `#ECE8DC` | 15.30 | 14.78 | 13.93 | 12.55 |
| `text.secondary` `#ABA699` | 7.72 | 7.46 | 7.03 | 6.33 |
| `text.tertiary` `#938E83` | 5.75 | 5.55 | 5.23 | 4.71 |
| `text.disabled` `#57544D` | 2.48 | 2.40 | 2.26 | 2.03 |
| `border.control` `#6E6A61` | 3.48 | 3.36 | 3.17 | 2.85 |
| `accent.default` `#ECE8DC` | 15.30 | 14.78 | 13.93 | 12.55 |
| `state.error` `#F55555` | 5.63 | 5.44 | 5.13 | 4.62 |
| `state.learnArmed` `#B98CFF` | 7.37 | 7.12 | 6.71 | 6.04 |
| `editor.guide` `#F06BD0` | 6.89 | — | — | — |

Other pairs: `text.onColor` on accent 15.30; `text.onKey` on white key 5.64; white key vs black key 13.98; `text.primary` on any palette dim ≥ 7.51. The fader cap (`control.cap`) is told from the slot by its `border.control` outline and its position, not by its fill.

### 5.5 State is never hue alone — MVP

Every state differs from its neighbour by at least one non-hue cue: luminance step (dim ↔ base ≥ 3.7:1), shape (filled vs hollow, dashed vs solid outline), position (switch thumb), a text badge (`LEARN`) or an icon (connection states). §11 lists the cue per control; golden tests render each state in greyscale as well (§15).

---

## 6. Typography — MVP

### 6.1 Typeface strategy

Night Desk sets words like the printed legends of a hardware panel and numbers like a readout (ADR-20):

| Token | Family | Faces bundled | Used for |
|---|---|---|---|
| `type.family.legend` | Barlow Semi Condensed | Medium (500), SemiBold (600) | Every word: control legends, group legends, chrome labels, buttons, dialogs |
| `type.family.value` | JetBrains Mono | Medium (500), Bold (700, drawn for `semibold`) | Every number: control values, XY readout, note names, keyboard readout |

- Both are SIL Open Font License 1.1, embedded in the app binary (`app/resources/fonts`, BinaryData target `ms_fonts`) and loaded once at startup on macOS and iOS. `ms_ui_juce`'s look-and-feel resolves the default sans-serif to the legend family and the name `JetBrains Mono` to the value family; weight ≥ semibold picks the heavier face. Other platforms (FUT) do the same.
- A draw-list text run carries its family (`FontSpec::family`: `legend` or `value`); `toText` writes `mono` for the value family.
- **Tabular figures.** JetBrains Mono is monospaced, so values do not jitter as digits change; no digit-cell layout is needed.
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
| `type.weight.medium` | 500 | Tab labels, control values, `label` controls |
| `type.weight.semibold` | 600 | Control legends (caps), titles, active tab, badges |
| `type.tracking.caps` | +0.08 em | All-caps legends (control labels, group legends, badges) |
| `type.tracking.default` | 0 | Everything else |

### 6.4 Text inside controls

Control text size depends on the control's **size class**, computed from the smaller side of its body (the frame minus the label row):

| Size class | Body short side | Label | Value |
|---|---|---|---|
| `compact` | < 72 pt | `2xs` 11 semibold caps (button 12) | `xs` 12 medium, value face |
| `regular` | 72–159 pt | `xs` 12 semibold caps (button 13) | `sm` 13 medium, value face |
| `large` | ≥ 160 pt | `sm` 13 semibold caps (button 15) | `md` 15 medium, value face |

Legends are printed caps: the label text is drawn upper-cased in the legend family with `type.tracking.caps`. Values are in the value family; at rest in `text.tertiary`, while touched in `text.primary` (the value lights up under the finger, U4). Button legends are one step larger (12/13/15 pt, `xs`/`sm`/`md` of the type scale) because a button has nothing else to read.

In Edit Mode the canvas draws every control at its canvas size and scales the whole drawing to the zoom (`SceneRequest::scaleDrawing`, `SurfaceScene::drawScale`), so legends shrink with their controls instead of being cut to fit; Performance Mode draws at the fitted size.

Number format of the value text: the displayed value (`DATA_MODEL.md` §4.0) is rounded to `decimals` places, half away from zero, and written with exactly `decimals` digits after a "." decimal separator, no thousands separator, a leading "-" when negative (a value that rounds to zero has no sign); a non-empty `unit` follows after one space.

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
| `radius.sm` | 2 | Fader slot and cap, meter, key bottom corners, chrome buttons, handles |
| `radius.md` | 3 | Buttons, drum pads, pad-grid pads, XY well, value display, inputs, toasts |
| `radius.lg` | 6 | `filled` groups, dialogs, popovers, panels |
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

1. **Tonal steps.** Higher layers are lighter: `sunken` (#0A0A09) < `base` (#121211) < `chrome` (#161615) < `raised` (#1C1C1A) < `overlay` (#252522). A layer is always at least one step above what is under it.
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
2. If the control has a feedback binding, a **feedback tick** appears: a filled circle of `component.control.feedbackTickDiameter` (4 pt) in `color.state.feedback`, inset `component.control.feedbackTickInset` (4 pt) from the top-right corner of the body, drawn in the dynamic layer exactly while `DynamicPaintInput::state` is `feedback` (§9.5), visible while values arrive and for `motion.duration.feedbackHold` (200 ms) after the last one, then removed without a fade.
3. While the control is touched, incoming values are ignored (plan K9) and no tick is shown.

### 9.4 Reduced motion

Following the operating system's "Reduce Motion" setting is `FUT (owner decision)`: no requirement asks for it and no port carries the setting (RISKS.md section 6, question 13). Until then every duration is the token value of §9.1.

### 9.5 Animation inputs of painters

Painters are pure functions of `StaticPaintInput` and `DynamicPaintInput` (`ARCHITECTURE.md` §7.4). They never read a clock, keep a start time or step an animation. `presentation::SurfaceAnimator` (`ARCHITECTURE.md` §5.15, §7.4) computes the values below once per frame from `Clock` and the motion tokens and applies the easing itself, so a painter uses each value directly as a mix factor or flag. A control with no running animation gets its steady value (0 or 1) and has no entry in the animator (R11). Values themselves are never animated (§9.2).

| Input (`DynamicPaintInput`) | Range | How the animator computes it | Motion tokens | Drives |
|---|---|---|---|---|
| `pressHighlight` | 0–1 | `button` only. 1 while the button is on. `momentary`: after release falls 1 → 0. `trigger`: stays 1 for at least `triggerMin` after the press, then falls 1 → 0. `toggle`: equals the value, no fade | `motion.duration.release`, `motion.duration.triggerMin`, `motion.easing.exit` | §11.4 body fill, border, label colour |
| `padLevel` | 0–1 | `drumPad` only. 1 at a hit (touch or inbound note) and while held; after release, or at once for an inbound note, falls 1 → 0 | `motion.duration.padDecay`, `motion.easing.exit` | §11.6 body fill, label colour |
| `state == feedback` (feedback tick shown) | yes / no | Yes while inbound values arrive and for `feedbackHold` after the last one; never while touched (§9.3) | `motion.duration.feedbackHold`; removed without a fade | §9.3 tick of every control with an inbound binding |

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

Control palette icons, one per palette tile: `ctl.knob`, `ctl.knobBipolar`, `ctl.fader`, `ctl.faderH`, `ctl.faderBipolar`, `ctl.faderBipolarH`, `ctl.button`, `ctl.xyPad`, `ctl.drumPad`, `ctl.keyboard`, `ctl.padGrid`, `ctl.sceneMorph`, `ctl.label`, `ctl.group` (MVP; keyboard and padGrid with their types); drawn in code in `adapters/ui_juce/src/editor/PaletteIcons.h`, size token `component.chrome.paletteIcon` (28 pt); `ctl.encoder`, `ctl.valueDisplay`, `ctl.led`, `ctl.meter`, `ctl.divider`, `ctl.pageSelector`, `ctl.switch` (V1).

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
| learn-armed | Overlay: `component.control.learnOutlineWidth` (2 pt) dashed outline (dash `learnOutlineDash` 6, gap `learnOutlineGap` 4) in `state.learnArmed`, offset `component.control.learnOutlineOffset` (3 pt) outside the frame, alpha pulsing 1.0 → `learnPulseMinAlpha` (0.4) → 1.0 per `learnPulse`; badge "LEARN" (`2xs` semibold caps, `text.onColor` on `state.learnArmed`, `radius.full`, height `component.control.learnBadgeHeight` (18), padding `learnBadgePadding` (6)) centred on the top edge. On capture: solid outline in `state.learnCaptured` with `check` badge for 600 ms | overlay | dashed outline + text badge |
| selected in editor | Overlay: `component.control.selectionOutlineWidth` (2 pt) solid `state.selected` outline offset `component.control.selectionOutlineOffset` (2 pt); 8 handles (corners and edge midpoints) `component.control.handleSize` (8 × 8 pt), `editor.handleFill` with `component.control.handleBorderWidth` (1.5 pt) `state.selected` border, radius `component.control.handleRadius` (2 pt). Multi-selection: outlines without handles plus a `component.control.selectionBoxWidth` (1 pt) dashed `state.selected` bounding box with handles. Hover (pointer): `component.control.hoverOutlineWidth` (1 pt) `editor.hover` outline | overlay | outline + handles |

The **disabled** state is reserved. No requirement in `PRD.md` lets the user or the app disable a control, and `DATA_MODEL.md` has no property for it, so MVP and V1 do not implement it for controls and golden tests omit it. Its tokens are used by disabled chrome elements (for example Undo with an empty history).

Disconnected (Edit Mode only, overlay): a control whose bindings use a logical port with no connected endpoint shows a `component.control.disconnectedBadgeDiameter` (16 pt) circular badge with the `disconnected` icon in `text.onColor` on `state.disconnected`, centred on the top-right corner of the frame. In Performance Mode the connection state appears only in the chrome indicator (§12.8).

The label row is drawn only when the label is non-empty and the frame is tall enough (body minimum + label row); otherwise the label is hidden, never shrunk below 11 pt. The label row is `component.control.labelRowHeight` (18 pt), `component.control.labelRowHeightLarge` (20 pt) in the `large` size class.

In the tables of §11, `mix(a, b, t)` is `a` at t = 0 and `b` at t = 1, that is a·(1 − t) + b·t, computed per 8-bit channel and rounded as in §5.3 (note the reversed argument order against §5.3's definition). Every dimension a painter draws comes from a component token (§3.5) or a semantic token named in the table.

### 11.1 `knob` — MVP

```
       CUTOFF         legend row (printed caps)
     .-~~~~~-.        track arc 270°, gap at bottom
   /  .-----.  \      value arc from start (or centre) to value
  |  |   /   |  |     pointer on the disc
   \  '-----'  /
     '-.   .-'
        64            value row (value face)
```

| Aspect | Specification |
|---|---|
| Parts | Legend row, track arc, body disc with ring, value arc, pointer, value row |
| Static | Track arc (`control.track`), body disc (`surface.raised`, diameter = dial − 2 × (arc width + `component.knob.bodyGap` (4 pt))) with a `stroke.hairline` `border.default` ring, legend |
| Dynamic | Value arc (`palette.<slot>.base`, round caps); bipolar detent (below); pointer: a `component.knob.pointerWidth` (3 pt) `text.primary` line along the value angle from `component.knob.pointerInnerRatio` (0.35) to `component.knob.pointerOuterRatio` (0.9) of the disc radius; value text |
| Geometry | Legend row on top (§11.0), value row `component.knob.valueRowHeight` (16 pt) at the bottom, the dial centred in the space between; dial = min(frame width, that space). `component.knob.sweepDegrees` = 270; start angle −`sweepDegrees`/2 (−135°), end +`sweepDegrees`/2 (+135°) (0° = 12 o'clock); arc width = clamp(`component.knob.arcWidthRatio` (0.08) × dial, `stroke.arc.min` (3), `stroke.arc.max` (8)) pt. Absolute touch uses the same dial centre (`controls`) |
| Value | Arc length proportional to normalised value; value text when `showValue` (default true), `text.tertiary` at rest |
| Label/value | Legend centred in the top row (printed caps, §6.4); value centred in the bottom row, value face |
| Touched | Value arc uses `.bright`; value text `text.primary` |
| Variants (V1) | `fillOrigin`: `start` (default) or `center` (arc grows both ways from 12 o'clock, for bipolar parameters, plus a `component.knob.detentWidth` (2 pt) `text.primary` detent mark across the arc at 12 o'clock, always drawn) |
| Tokens | `color.surface.raised`, `color.border.default`, `color.control.track`, `palette.*`, `color.text.primary`, `color.text.tertiary`, `type.size.*`, `component.knob.*` |

### 11.2 `encoder` — V1

| Aspect | Specification |
|---|---|
| Parts | Body disc, tick ring, position marker, value text, label row |
| Static | Body disc, ring of `component.encoder.tickCount` = 32 ticks (`control.tick`, `component.encoder.tickWidth` (1.5 pt), `component.encoder.tickLength` (4 pt) long) around the full 360°, label |
| Dynamic | Position marker: `component.encoder.markerDiameter` (6 pt) dot in `palette.base` on the tick ring at the accumulated rotation angle (wraps, no stops; a `V1` addition to the paint inputs, `ARCHITECTURE.md` §7.4); value text |
| Value | If a value is known (absolute mode or feedback received), centre text shows it; otherwise the centre is empty. The full 360° tick ring without a gap distinguishes it from a knob at a glance |
| Touched | Marker `component.encoder.markerDiameterTouched` (9 pt) and `.bright`; the two ticks either side of the marker drawn in `palette.dim` |
| Variants | none |
| Tokens | as knob plus `color.control.tick`, `component.encoder.tickCount` |

### 11.3 `fader` — MVP

```
 vertical          horizontal
    96             VOLUME               96
 -  ||               -    -    -    -    -
    ||             [====[=|=]--------------]
 - [=|=]  <- cap
    ##    lamp fill
 -  ##
  VOLUME
```

| Aspect | Specification |
|---|---|
| Parts | Value row, slot, printed ticks, lamp fill, cap, label row |
| Static | Backdrop (R9), slot (`control.track`, `component.fader.capTrackWidth` (8 pt) across the axis, `radius.sm`), `component.fader.tickCount` (5) printed ticks evenly along the travel (`control.tick`, `stroke.hairline`, `component.fader.tickLength` (6 pt), `component.fader.tickGap` (8 pt) from the slot: left of a vertical slot, above a horizontal one); with `style.fillOrigin: center` the middle tick is twice as long, `stroke.emphasis`, `text.secondary`; legend (printed caps, label font of the size class) |
| Dynamic | Lamp fill `component.fader.capFillWidth` (8 pt) wide inside the slot (`palette.base`, `radius.sm`) from the minimum end (bottom when vertical, left when horizontal) to the value; with `style.fillOrigin: center` (`StaticPaintInput::fillCentre`) from the middle of the travel, in either direction, plus a detent line across the slot at the middle (`text.primary`, `component.knob.detentWidth`, half the cap width long), always drawn; cap `component.fader.capWidth` × `component.fader.capHeight` (40 × 20 pt, across × along the axis) in `control.cap`, `radius.sm`, with a `component.fader.capBorderWidth` (1 pt) `border.control` border and a `component.fader.capLineThickness` (2 pt) `palette.base` centre line inset `component.fader.capLineInset` (4 pt) from the cap's ends; value text; feedback tick (§9.3) |
| Geometry | Orientation is `StaticPaintInput::anatomy` (`vertical` or `horizontal`). Vertical: value row on top (`component.fader.valueRowHeight`, 18 pt) with the value centred, label row at the bottom (§11.0) with the legend centred; the slot is centred horizontally and runs from half a cap height below the value row to half a cap height above the label row, so the cap centre travels exactly the slot. Horizontal: one row on top (`component.fader.valueRowHeight`, 18 pt) with the legend left-aligned and the value right-aligned; the slot is centred vertically in the space below the row and inset half a cap height at each end. Rows keep their space when the label is empty or `showValue` is false. Text is truncated to its row (§6.4) |
| Value | The cap centre sits at `DynamicPaintInput::position[0]` along the travel; the lamp fill ends there (a fill of length 0 is not drawn). Value text `text.tertiary` at rest |
| Touched | Fill uses `.bright`; cap border `text.primary`; value text `text.primary`. No animation |
| Variants | `cap` only (Night Desk made it the default and the only look; the earlier `bar` look is gone, FAST_TRACK) |
| Tokens | `color.control.track`, `color.control.tick`, `color.control.cap`, `color.border.control`, `palette.*`, `color.text.*`, `radius.sm`, `component.fader.*`, `component.control.*` |

### 11.4 `button` — MVP (variant `switch` V1)

| Aspect | Variant `button` | Variant `switch` |
|---|---|---|
| Parts | Body, lamp strip, legend (and icon, V1), held ring | Track pill, thumb, label row |
| Static | Backdrop (R9) only; label position and truncation are computed once per R3 event | Backdrop (R9), label |
| Dynamic | Event-driven class of R4: held ring (one rounded-rectangle stroke, touched only), body (one rounded-rectangle fill), off-state border (one rounded-rectangle stroke), lamp strip (one rounded-rectangle fill), legend (one text run, up to 64 characters, button legend font, printed caps), feedback tick (§9.3) | Event-driven class of R4: track (one rounded-rectangle fill, `radius.full`), off-state track border (one rounded-rectangle stroke), thumb (ellipse fill), feedback tick (§9.3) |
| Off / idle | Body `surface.raised` (a graphite key, not a tinted one); `component.button.borderWidth` (1 pt) `border.default` border, drawn as the rounded-rectangle stroke centred `borderWidth`/2 inside the body edge with corner radius `radius.md` − `borderWidth`/2, so it stays inside the body; lamp strip unlit in `palette.dim`; legend `text.primary` | Track `control.track` with a `component.button.switchBorderWidth` (1 pt) `border.control` border, drawn as the rounded-rectangle stroke centred `switchBorderWidth`/2 inside the track edge; thumb `text.secondary` at left |
| On (lit) | Body `palette.base`, no border, lamp strip `palette.bright`, legend `palette.onColor` | Track `palette.base`, no border, thumb `palette.onColor` at right |
| Geometry | Body = frame, `radius.md`; lamp strip `component.button.lampHeight` (4 pt) high, `component.button.lampInset` (6 pt) below the body's top edge, inset `component.button.labelInset` (8 pt) left and right, radius `stroke.hairline`; legend centred, truncated to the body width − 2 × `labelInset`, size class rules (§6.4) | Pill height = clamp(`component.button.switchHeightRatio` (0.6) × (frame height − `component.control.labelRowHeight` (18)), `component.button.switchHeightMin` (24), `component.button.switchHeightMax` (36)), width `component.button.switchWidthRatio` (1.75) × height, centred in the frame above the label row; thumb diameter = height − `component.button.switchThumbInset` (6), centred vertically in the pill and inset `switchThumbInset`/2 from the pill's left (off) or right (on) end |
| Behaviour visuals | Driven by `DynamicPaintInput::pressHighlight` (h, 0–1, §9.5): body fill = mix(`surface.raised`, `palette.base`, h) (§11.0); lamp strip = mix(`palette.dim`, `palette.bright`, h); the border is drawn while h < 1; legend `palette.onColor` while h ≥ `component.button.labelInvertAt` (0.5), else `text.primary`. **momentary**: h = 1 while on; after release it falls to 0 over `motion.duration.release` (120 ms) with `motion.easing.exit`. **toggle**: h = value, on/off instant. **trigger**: h = 1 for at least `motion.duration.triggerMin` (120 ms), then falls over `release` with `motion.easing.exit` | toggle only; momentary and trigger use variant `button`. On = `DynamicPaintInput::position[0]` = 1; no animation (§9.2) |
| Touched (held) | A finger on the button adds a `component.button.heldRingWidth` (2 pt) `text.primary` ring around the body, `component.button.heldRingOffset` (2 pt) away from it; the ring lies outside the frame (the scene's `bleed` widens the clip by ring + offset), so the body keeps its size. A button lit by the DAW (feedback) has no ring: lit and held read apart (U2) | Nothing beyond the value change |
| Non-hue cue | Fill luminance (graphite → base) and legend inversion; held adds the ring | Thumb position and filled vs hollow track |
| Value text | Not shown | Not shown |
| Tokens | `palette.*`, `color.surface.raised`, `color.border.default`, `color.text.primary`, `radius.md`, `motion.duration.release`, `motion.duration.triggerMin`, `motion.easing.exit`, `component.button.*` | plus `color.control.track`, `color.border.control`, `color.text.secondary`, `radius.full`, `component.control.labelRowHeight` |

### 11.5 `xyPad` — MVP

```
 +--------------------------+
 | X64 Y100                 |   sunken well
 |   .      .:      .       |   printed 3 × 3 dots
 |.......(o)................|   crosshair + puck
 |   .      .:      .       |
 +--------------------------+
          FILTER XY             legend
```

| Aspect | Specification |
|---|---|
| Parts | Well, printed dots, crosshair, puck (ring and core), readout, legend row |
| Static | Well (`surface.sunken`, `radius.md`, `component.xyPad.borderWidth` (1 pt) `border.default`), a `component.xyPad.gridDot` (2 pt) square dot in `text.tertiary` at each crossing of the lines that divide the well into `component.xyPad.gridDivisions` (4) parts, legend |
| Dynamic | Crosshair: two `component.xyPad.crosshairWidth` (1 pt) lines through the puck in `palette.base` at `component.xyPad.crosshairAlpha` (60 %, alpha byte `99`); puck: a `component.xyPad.puckDiameter` (28 pt) ring, `component.xyPad.puckRingWidth` (2 pt), in `palette.base`, with a `component.xyPad.puckCoreDiameter` (10 pt) `palette.base` core; readout |
| Value | Puck centre = (x, y), y = 1 at top |
| Label/value | Readout top-left inside the well, inset `component.xyPad.readoutInset` (8 pt), label font size in the value family, `text.secondary`; legend row below the well. Axis legends in that row (U8): "X · CC31" at its left and "Y · CC32" at its right (`2xs` value face `text.tertiary`; CC, PB or AT from the axis binding, none when the axis is unbound), the legend centred between them; the row is reserved when either a legend or an axis legend shows. Readout format (one text run of at most 11 glyphs, R4): `X<x> Y<y>`, for example "X64 Y100", where each coordinate is its display value rounded to `decimals`, without the unit, at most 4 glyphs (sign and decimal point included). If the display range of either axis does not fit (`displayMinX`, `displayMaxX`, `displayMinY` or `displayMaxY` formatted with `decimals` needs more than 4 glyphs), both coordinates show the position as a whole percentage 0–100 instead, for example "X50 Y100" |
| Touched | Puck ring `text.primary`; crosshair opaque |
| Variants | none |
| Tokens | `color.surface.sunken`, `color.border.default`, `color.text.tertiary`, `palette.*`, `color.text.secondary`, `color.text.primary`, `radius.md`, `component.xyPad.*` |

### 11.6 `drumPad` — MVP

| Aspect | Specification |
|---|---|
| Parts | Body, label, optional velocity text, (icon, V1) |
| Static | Backdrop (R9) only; label and velocity-text positions are computed once per R3 event |
| Dynamic | Event-driven class of R4: body (one rounded-rectangle fill), label (one text run, up to 64 characters, label font of the size class), velocity text (the one value text run, value font of the size class), feedback tick (§9.3). No border, so no stroke |
| Idle | Body `palette.dim`, `radius.md`; legend (printed caps) top-left inset `component.drumPad.labelInset` (8 pt), truncated to the body width − 2 × `labelInset`, `text.primary` |
| Hit / held | Driven by `DynamicPaintInput::padLevel` (d, 0–1, §9.5) and the last velocity `DynamicPaintInput::position[0]` (vel, 0–1): body = mix(`palette.dim`, `palette.bright`, (`component.drumPad.hitLevelMin` (0.4) + (1 − `hitLevelMin`) × vel) × d) (§11.0); label and velocity text `palette.onColor` while d ≥ `component.drumPad.labelInvertAt` (0.5), else `text.primary`. d = 1 at the hit (instantly) and while held; on release it falls to 0 over `motion.duration.padDecay` (180 ms) with `motion.easing.exit` |
| Incoming note feedback | Same as hit with the received velocity; d starts falling at once |
| Value | `showValue` default false; when true, `DynamicPaintInput::valueText` (last velocity, 0–127) bottom-right inset `component.drumPad.valueInset` (8 pt) |
| Non-hue cue | Luminance (dim ↔ hit ≥ 3.7:1) |
| Tokens | `palette.*`, `color.text.primary`, `radius.md`, `motion.duration.padDecay`, `motion.easing.exit`, `component.drumPad.*` |

### 11.7 `keyboard` — V1

| Aspect | Specification |
|---|---|
| Parts | White keys, black keys, octave labels, pressed overlays |
| Static | White keys `control.keyWhite` with `component.keyboard.keyGap` (1 pt) gaps (backdrop shows through), bottom corners `radius.sm`; black keys `control.keyBlack`, `component.keyboard.blackKeyHeightRatio` (60 %) of key height, width `component.keyboard.blackKeyWidthRatio` (0.6) × white key; octave label "C3" on each C, `2xs` medium value face, `text.onKey`, bottom-centred |
| Dynamic | Each sounding key (touch or incoming note; the set of sounding keys is a `V1` addition to the paint inputs, `ARCHITECTURE.md` §7.4) fills with `palette.base` plus a `component.keyboard.pressedBarHeight` (4 pt) bar of `color.text.onColor` inset `component.keyboard.pressedBarInset` (4 pt) from the key's bottom; only that key's rectangle is repainted |
| Non-hue cue | The bottom bar (needed because light slots such as `yellow` are close in luminance to white keys) |
| Label | Control label hidden on the surface (keys carry octave labels); available to VoiceOver |
| Octave row (fast track) | 32 pt on top: − and + buttons (44 pt, `color.surface.raised` with a `component.button.borderWidth` `border.default` border, `radius.md`, inset `space.half`, glyph in the value font, `text.primary` or `text.disabled` at the limit), readout of the lowest key in the value font, `text.primary`. Key geometry and the row size are shared with hit testing (`controls/NoteGeometry.h`) |
| ARP cell (fast track) | Left of the ⋯ cell, the same width as HOLD and drawn like it, legend "ARP"; lit like HOLD while on. |
| ⋯ cell (fast track) | Between ARP and HOLD, 44 pt (`component.keyboard.moreButtonWidth`), drawn as the − / + buttons with the legend "…". Its panel is a `color.surface.chrome` card (`radius.md`, `color.border.control` hairline) of `component.chrome.rowHeight` (44 pt) buttons, the title column that plus `space.2`: `surface.raised` body, the lit value `color.accent.default` fill with `text.onColor`; row titles in `text.secondary`. |
| HOLD cell (fast track) | Right end of the octave row, 56 pt (`component.keyboard.holdButtonWidth`), drawn as the − / + buttons with the legend "HOLD"; while on, filled `palette.base` with `text.onColor` text. |
| Tokens | `color.control.keyWhite`, `color.control.keyBlack`, `color.text.onKey`, `palette.base`, `component.keyboard.*` |

### 11.7a `padGrid` — fast track

| Aspect | Specification |
|---|---|
| Parts | 16 pad bodies in a 4 × 4 grid, a note name on each |
| Pad | Cell inset by `component.padGrid.gap` (4 pt) / 2; body `palette.dim`, `radius.md`; sounding (touch or incoming note) `palette.bright`. Note name ("C1") bottom-left inset `component.padGrid.labelInset` (6 pt), `2xs` medium value face, `text.primary`, `palette.onColor` while sounding |
| Repeat strip | A 56 pt column (`component.padGrid.rateStripWidth`) right of the pads, the full pad-area height, 7 equal cells drawn as the − / + buttons: RPT on top, filled `palette.base` with `text.onColor` while on; then the six rates `1/32 … 1/4` (value face), the current one filled `palette.dim` (`palette.base` with `text.onColor` while repeat runs); while the grid follows MIDI clock the feedback-tick dot (`component.control.feedbackTick*`, `color.state.feedback`) in the RPT corner |
| Non-hue cue | Luminance (dim ↔ bright) |
| Tokens | `palette.*`, `color.text.primary`, `radius.md`, `component.padGrid.*` |

### 11.7c `sceneMorph` — fast track

| Aspect | Specification |
|---|---|
| Parts | A row of `slots` cells on top; below it (44 pt) the left scene picker, the crossfader track, the right scene picker |
| Slot | Cell inset by `space.half`, `radius.md`, the slot letter (`A` + k - 1) centred in the value face. Stored (preset `preset-k` exists): `palette.dim` body, `text.primary` letter. Empty: `color.surface.raised`, `text.disabled` letter. Selected: additionally a `component.button.heldRingWidth` ring in `palette.base` inside the cell. The slot at the left or right end of the crossfader carries "L" / "R" (both: "LR") top-left inset `component.sceneMorph.tagInset` (4 pt), `2xs` medium value face (letters, not arrows: the fonts may lack the glyphs) |
| Crossfader | Track `color.control.track`, `radius.sm`, height `component.sceneMorph.trackHeight` (8 pt), centred in the row between the two 44 pt pickers: cells inset by `space.half` like an empty slot (`color.surface.raised`, `radius.md`, `component.fader.capBorderWidth` border in `color.border.control`) showing the letter of the assigned scene ("–" if none, value face, `text.primary`). Thumb `component.sceneMorph.thumbWidth` × `thumbHeight` (20 × 32 pt), `color.control.cap`, border `component.fader.capBorderWidth` in `color.border.control` (`text.primary` while touched), centre at the position along the track inset by half the thumb width at both ends, so it never covers the pickers |
| Non-hue cue | The letters, the ring and "L" / "R" |
| Tokens | `palette.*`, `color.surface.raised`, `color.control.track`, `color.control.cap`, `color.text.*`, `radius.md`, `radius.sm`, `component.fader.capBorderWidth`, `component.button.heldRingWidth`, `component.sceneMorph.*` |

### 11.7b Haptic feel — fast track

Where the app has a Taptic Engine (iPhone) a pointer event plays one `Feel`, ordered by strength (`control_engine::Feel`); no token, nothing is drawn.

| Feel | iOS generator | When |
|---|---|---|
| `press` | `UIImpactFeedbackGenerator` light | down of a momentary or trigger button, a drum pad hit, a key or pad note-on, a glissando onto a new key |
| `toggle` | `UIImpactFeedbackGenerator` medium | down of a toggle button, both directions |
| `step` | `UISelectionFeedbackGenerator` | − / + when the shift changed, HOLD, RPT, a rate cell, a tap that unlatches a key, a continuous channel crossing or landing on its default inside (0, 1), reaching 0 or 1 from inside |

### 11.8 `valueDisplay` — V1

| Aspect | Specification |
|---|---|
| Parts | Body, caption (label), value text, unit |
| Static | Body `surface.raised`, `radius.md`, `component.valueDisplay.borderWidth` (1 pt) `border.subtle`; caption top-left inset `component.valueDisplay.captionInset` (8 pt), `2xs` medium `text.secondary` |
| Static (unit) | Unit in `text.tertiary`, one size step smaller than the value, right-aligned at the right end of the value line, inset `component.valueDisplay.captionInset` (8 pt) from the body's right edge; it does not change with the value |
| Dynamic | Value text as one run, without the unit, tabular, semibold, in `palette.base`, aligned per `align` in the space left of the unit |
| Value size | Largest of `xs`/`md`/`lg`/`xl`/`2xl`/`3xl` whose line height ≤ `component.valueDisplay.valueHeightRatio` (0.6) × body height |
| Variants | `align`: `center` (default), `right` |
| Tokens | `color.surface.raised`, `color.border.subtle`, `palette.base`, `color.text.*`, `type.size.*`, `component.valueDisplay.*` |

### 11.9 `led` — V1

| Aspect | Specification |
|---|---|
| Parts | Lamp, label row |
| Static | Lamp outline `component.led.outlineWidth` (1 pt) `border.default`, label |
| Dynamic | Off: lamp `palette.dim`. On (value ≥ `component.led.onThreshold` (0.5)): lamp `palette.base` plus a centre dot of `component.led.dotRatio` (30 %) diameter in `palette.bright` |
| Variants | `round` (default), `square` (`radius.sm`); `dimmable`: lamp = mix(dim, base, value) (§11.0) and dot shown when value ≥ `onThreshold` |
| Non-hue cue | Luminance and centre dot |
| Tokens | `palette.*`, `color.border.default`, `component.led.*` |

### 11.10 `meter` — V1

| Aspect | Specification |
|---|---|
| Parts | Track, fill, segment separators, label row |
| Static | Track `control.track`, `radius.sm`; for `segmented`, the separators are part of a static mask image (`component.meter.segmentGap` (2 pt) gaps in backdrop colour, segment length `component.meter.segmentLength` (4 pt)) drawn over the fill as an image blit |
| Dynamic | Fill from the bottom (left, if horizontal) to the value |
| Colour modes | `single` (default): `palette.base`. `zones`: `palette.green` below 0.70, `palette.amber` 0.70–0.90, `palette.red` above 0.90 (`component.meter.zoneMid` = 0.70, `component.meter.zoneHigh` = 0.90) |
| Variants | `continuous` (default), `segmented`; orientation by frame aspect (taller than wide → vertical) |
| Value text | `showValue` default false |
| Tokens | `color.control.track`, `palette.*`, `component.meter.*` |

### 11.11 `label` — MVP

Static only; never repainted except on R3 events. Text in `text.primary` by default or any palette base; size from `type.size.2xs`–`2xl` (default `md`), weight (default `medium`), alignment left/centre/right (default left), vertically centred. Multi-line allowed with `type` line heights; overflow truncated with "…". No touch response. Tokens: `color.text.*`, `palette.*`, `type.*`.

### 11.12 `divider` — V1

Static only. A line centred across the frame's short side; horizontal when width ≥ height. Stroke `component.divider.lineWidth` (`stroke.hairline`, default) or `component.divider.lineWidthHeavy` (`stroke.emphasis`, variant `heavy`), colour `border.default`, square caps. Tokens: `color.border.default`, `stroke.*`, `component.divider.*`.

### 11.13 `group` — MVP

| Aspect | Specification |
|---|---|
| Parts | Legend and rule (`ruled`); background, outline, title (`filled`) |
| Static | Everything. Children draw above it; inside a `filled` group they use the group fill as their backdrop (R9), inside a `ruled` group the base surface |
| Variants | `ruled` (default, Night Desk): no box; the title is a printed legend (`xs` semibold caps, `type.tracking.caps`, `text.secondary`) at the top-left of a row `min(component.group.titleRowHeight, frame height)` tall, followed after `component.group.ruleGap` (8 pt) by a `component.group.ruleWidth` (1 pt) `border.default` rule to the right edge; an empty title draws the rule alone. `filled`: `surface.chrome` fill, `component.group.borderWidth` (1 pt) `border.subtle`, `radius.lg`, title inset `component.group.titleInset` (12 pt). `outlined` (V1): no fill, `component.group.borderWidth` (1 pt) `border.default`. `plain` (V1): nothing drawn |
| Title | Optional; title row `component.group.titleRowHeight` (24 pt) |
| States | No touch, no value; disabled not applicable; selection and learn overlays as §11.0 |
| Tokens | `color.surface.chrome`, `color.border.*`, `color.text.secondary`, `radius.lg`, `type.*`, `component.group.*` |

### 11.14 `pageSelector` — V1

| Aspect | Specification |
|---|---|
| Parts | Container, tabs (one per page), active indicator |
| Static | Container `surface.raised`, `radius.md`; tab labels; separators `component.pageSelector.separatorWidth` (1 pt) `border.subtle` |
| Dynamic | Active tab fill `palette.base` inset `component.pageSelector.activeInset` (2 pt) with `radius.sm`, label `palette.onColor` semibold; inactive labels `text.secondary` medium. Re-rendered only on page change (event-driven class of R4: every tab label may be redrawn here, one run per tab). The active page and the page names are among the `V1` additions to the paint inputs listed in `ARCHITECTURE.md` §7.4 |
| Geometry | Tabs share the length equally, each ≥ `component.pageSelector.tabMinSize` × `tabMinSize` (44 × 44 pt); orientation by frame aspect; labels truncate |
| Non-hue cue | Fill and weight change |
| Tokens | `color.surface.raised`, `palette.*`, `color.text.secondary`, `radius.*`, `component.pageSelector.*` |

---

## 12. Application chrome — MVP unless marked

Chrome uses the app theme (`builtin.dark`), never the project theme (§13).

### 12.0 Safe screen frame and chrome layout tokens

`presentation::screenFrame` places every screen from these tokens and the platform safe-area insets (UI_UX_SPEC.md §10.5); no view hard-codes them.

| Token | Value | Meaning |
|---|---|---|
| `component.chrome.safeTopMin` | 24 pt | Minimum top inset (status bar of a windowed iPad app) |
| `component.chrome.safeBottomMin` | 24 pt | Minimum bottom inset (home indicator, resize grip) |
| `component.chrome.barLeading` | 96 pt | Top bar start from the left edge, clear of the iPadOS window controls |
| `component.chrome.barTrailing` | 32 pt | Top bar end from the right edge |
| `component.chrome.cornerZone` | 72 pt | Corner squares without interactive chrome (top-left, bottom-left, bottom-right) |
| `component.chrome.panelInset` | 16 pt | Floating panels from the safe edges |
| `component.chrome.panelRadius` | 16 pt | Corner radius of floating panels and sheets |
| `component.chrome.stripHeight` | 56 pt | The fixed top strip (Performance Mode, Edit Mode) |
| `component.chrome.stripControlHeight` | 40 pt | Buttons, hold controls and the scribble well inside the strip |
| `component.chrome.stripTabMinWidth` | 100 pt | Numbered page tab minimum width |
| `component.chrome.tabBarHeight` | 3 pt | Ivory bar under the active tab or toggled strip button |
| `component.chrome.scribbleWidth` | 220 pt | Scribble well width |
| `component.chrome.holdIcon` | 18 pt | Lock and library glyphs of the hold controls and the Settings gear |
| `component.library.rowHeight` | 164 pt | Library row |
| `component.library.thumbWidth` / `thumbHeight` | 224 / 132 pt | Library layout thumbnail (two thirds below 4 × thumbWidth of row width) |
| `component.library.playWidth` | 168 pt | Library PLAY button |
| `component.library.buttonHeight` | 64 pt | Library row buttons |
| `motion.duration.scribbleHold` | 1500 ms | Scribble strip hold after the last release |
| `component.chrome.capsuleHeight` | 48 pt | Bottom row height (editor page tabs) |
| `component.chrome.statusDotDiameter` | 10 pt | Connection status dot (§12.9) |
| `component.chrome.playIconRadius` | 1.5 pt | Corner radius of the drawn play triangle before "PLAY" (`ms.playIcon`: cap-height tall, nudged right by ⅛ of its width, gap 0.6 × its height, drawn in the label colour) |
| `component.chrome.cardMinWidth` | 240 pt | Unused since part 2 (`presentation::cardGrid` kept) |
| `component.chrome.cardThumbHeight` | 140 pt | Unused since part 2 |
| `component.chrome.sheetWidth` | 640 pt | Connections sheet width (narrower windows: the body width) |

Buttons have four looks (`setLook` in `ui_juce`), all with printed caps legends (`sm`, semibold, `type.tracking.caps`): **primary** (ivory `accent.default` fill, `text.onColor`; one per screen, the rightmost strip button), **secondary** (no fill, 1 pt `border.control` outline, `radius.sm`; `surface.pressed` while pressed), **tinted** (as secondary) and **ghost** (flat; toggled: `surface.pressed` body and a `tabBarHeight` ivory bar along its bottom). Strip buttons are `stripControlHeight` (40 pt) tall.

| # | Element | Specification |
|---|---|---|
| 12.1 | Toolbar | The fixed top strip (§12.10's strip: `surface.chrome` from the window top to `stripHeight` below the safe top, 1 pt `border.default` rule on its last row), items in `ScreenFrame::strip`. PROJECTS and "…" secondary, PLAY primary; the centre group is flat ghost buttons, UNDO REDO separated from the toggles by a 1 pt `border.default` rule; the connection status (§12.9) before "…". Title `lg` semibold `text.primary`, under it the autosave state in its colour and " · PAGE n NAME" `text.tertiary`, both `2xs` value face caps |
| 12.2 | Control palette | Full-height side panel `paletteWidth` (212 pt) wide under the strip: `surface.chrome`, a 1 pt `border.default` rule on its inner edge; bottom sheet at 50 % height on iPhone (V1). Per section (UX-PAL-01) a `2xs` caps legend `text.secondary` with a rule to the right, then the tiles as a ruled matrix: two columns of `paletteTile` (64 pt) cells, 1 pt `border.default` outer frame and inner lines, empty cells drawn; `ctl.*` icon `paletteIcon` (24 pt) `text.secondary` above a `2xs` caps caption `text.primary`; pressed cell `surface.pressed`. Drag preview: the control at default size with a 2 pt `state.selected` outline (editor chrome, outside the §2 budget) |
| 12.3 | Inspector | Full-height side panel `inspectorWidth` (300 pt) wide, as §12.2 (rule on its left edge), sheet on iPhone (V1). Title: the control's name `xl` semibold, "KNOB · ID macro-3" `2xs` value face `text.tertiary` under it. Sections CONTROL, POSITION (X with Y, W with H, two to a row), PROPERTIES, STYLE (§12.4), MIDI: `2xs` caps legend `text.secondary` and a rule. Rows 44 pt: field label `sm` `text.secondary` (two fifths of the width), input to its right. Inputs: `surface.sunken`, 1 pt `border.default`, text vertically centred, numbers in the value face; focus a 1 pt `text.primary` outline. A choice of at most three options is a segmented control across the panel under its label (chosen segment primary, the others secondary); more options a menu. Binding rows: source, type, ×; channel, number, range; direction as a segmented control IN / OUT / IN+OUT with LEARN beside it. ADD BINDING (secondary) and MIDI LEARN (dashed 1 pt `state.learnArmed` outline and caps) close the section. Invalid input: 1 pt `state.error` border plus `error` icon and message `2xs` `state.error` below |
| 12.4 | Colour picker (in inspector) | 14 palette swatches, square `radius.sm` tiles filling the width 7 per row with `space.2` gaps. Selected: 2 pt `text.primary` ring with a 2 pt gap; slot name shown as text below the grid ("Default" when no colour is set). V1: "Custom" cell opening a hex field and HSV picker |
| 12.5 | Page tabs | Numbered tabs, no capsule: the page number in the value face `md` and the name in `md` semibold caps, `space.1` + `space.half` apart; at least `stripTabMinWidth` (100 pt), padding `space.3`. Inactive number `text.tertiary`, name `text.secondary`; active both `text.primary` with a `tabBarHeight` (3 pt) ivory bar along the tab's bottom; dragged tab `surface.pressed`. In Performance Mode at the start of the strip; in Edit Mode centred under the canvas with `pageAdd` "+" `lg` `text.primary` at the end |
| 12.6 | Canvas overlay | Grid: minor 1 pt `editor.gridMinor` lines, major 1 pt `editor.gridMajor`; Edit Mode only. Selection, handles, hover: §11.0. Alignment guides: 1 pt `editor.guide` lines extended across the canvas; distance labels `2xs` semibold `text.onColor` on `editor.guide`, `radius.full`, height 16 pt. Marquee selection: 1 pt `state.selected` border with fill `#ECE8DC1F`. Guides appear and disappear instantly |
| 12.7 | Dialogs, sheets, popovers, menus | Sheet (Connections): up to `sheetWidth`, `surface.chrome`, 1 pt `border.strong`, `radius.sm`, padding `space.6`, title `xl` semibold with a primary "DONE" at its right and a 1 pt `border.default` rule under the header, over `surface.scrim`; grouped rows in a `surface.sunken` well with a 1 pt `border.default` outline, separated by 1 pt `border.default`, section legends `2xs` caps `text.secondary` with a rule. Dialog: width 480 pt (iPad, macOS), screen width − 32 pt on iPhone; `surface.overlay`, 1 pt `border.default`, `radius.lg`, padding `space.6`; title `lg` semibold; body `md` `text.secondary`; buttons 44 pt tall, `radius.md`: primary `accent.default` + `text.onColor`, secondary `surface.pressed` + `text.primary`, destructive `state.error` + `text.onColor`; scrim behind. Popover/menu: max width 360 pt, `surface.overlay`, 1 pt `border.strong`, `radius.lg`, rows 44 pt, no arrow. Enter `chrome` 160 ms (opacity 0 → 1 and 8 pt slide), exit `chromeExit` 120 ms |
| 12.8 | Toasts | Bottom centre, stacked above the bottom row of the safe screen frame; min height 44, max width 480 pt; `surface.overlay`, 1 pt `border.default`, `radius.md`, padding `space.3`; icon 18 pt in the state colour (`info` `text.secondary`, `warning`, `error`, `check` `state.success`) plus `md` `text.primary`. Never cover the canvas in Performance Mode: they appear only in Edit Mode or inside the Performance capsule as its status text |
| 12.9 | Connection status indicator | `statusDotDiameter` (10 pt) symbol + `xs` value-face text and ▲▼ (`LinkStatusButton`, `paintLinkStatus`). Everywhere (editor strip, Library header, Performance strip): the dot and the short port text (output name, else input name, else "No MIDI port"). Connected: `state.success`. Partial (one direction connected): `state.warning`. Missing endpoint: `state.warning`. None configured: `text.tertiary` (`presentation::linkState`, `linkColourToken`). Hollow ring and slash forms: not built yet (filled dots only). MIDI activity: two 6 pt triangles (in ▼, out ▲) in `text.secondary`, lit `text.primary` for `activity` 100 ms. In Edit Mode and the Library a tap opens Connections; in Performance Mode the indicator is display-only (`UI_UX_SPEC.md`) |
| 12.10 | Performance strip | Fixed strip: `surface.chrome` from the window top to `stripHeight` (56 pt) below the safe top, a 1 pt `border.default` rule on its last row; content from `barLeading` to `barTrailing` with `space.3` gaps; the surface starts below it. Left to right: page tabs (§12.5), the scribble well (`scribbleWidth` × `stripControlHeight`, `surface.sunken`, 1 pt `border.default`, `radius.sm`: legend `sm` semibold caps `text.primary`, binding `2xs` value face `text.tertiary`, value value face bold `xl` right-aligned), the connection indicator (§12.9), a Settings control (`stripControlHeight` square secondary body, 44 pt hit width, `holdIcon` gear glyph, `surface.pressed` while pressed; a tap, no ring), and two hold controls: `stripControlHeight` secondary bodies with a `holdIcon` `lock` icon + "HOLD TO EDIT" and `library` icon + "HOLD FOR PROJECTS", `sm` caps `text.primary`; while held, `surface.pressed` and a 2 pt `accent.default` progress ring around the icon filling over `holdConfirm`; after an early release that control's text turns `state.warning` for 2000 ms. Narrow: icons only, then no port text, then a narrower (finally no) scribble well (UX-PERF-03) |
| 12.11 | App icon | Three faders at different levels ("Faders", owner's pick 2026-12-21), restyled to Night Desk: panel `#121211`, slots `#2A2A27` with printed ticks `#5A574F`, ivory level fill `#E6E2D6` below each dark cap (`#1C1C1A`, rim `#77736A`, ivory cap line `#ECE8DC`), and a lamp strip above each fader in a function colour (play green `#3DD68C`, parameter amber `#FFB224`, effects teal `#2BD3C0`). iOS: a full-bleed opaque square (the system masks it); macOS: the same art on a rounded tile with a 100 px margin on the 1024 px canvas. Sources `app/resources/AppIcon-ios.svg` and `AppIcon-macos.svg`, rendered to the PNGs beside them, which `app/CMakeLists.txt` passes as `ICON_BIG` |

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
| `Theme` | The project's theme as stored: `id` and `name` (both optional, V1) beside the sparse overrides (`colors`, `palette`, `typeface`) |
| `ResolvedTheme` | Every semantic and component token with a value; palette slots with `base`, `dim`, `bright`, `onColor` |
| `resolveTheme(const Theme&) -> Result<ResolvedTheme>` | §3.3 resolution, unknown tokens become warnings |
| `deriveSlotColours(Rgba base, Rgba raised) -> SlotColours` | §5.3 algorithm |
| `contrastRatio(Rgba, Rgba) -> double` | WCAG 2.x formula |
| `builtinDark() -> const ResolvedTheme&` | The values in this document |
| `IconSet` | Icon id → SVG path string |

Tests in `ms_design`: every token value in §3.5 and §4–§9 is asserted against a table copied from this document; every ratio in §5.4 is recomputed and checked against its guarantee; the §5.2 table is regenerated from §5.3 and must match.

### 15.2 `ms_presentation` (pure C++20)

Computes per-control geometry and state from the model, the `ValueStore` and the resolved theme: arc angles, fill rectangles, size class, value string, which overlay states apply, the backdrop colour (R9) and a static-cache key (hash of every R3 input). For every control type one pure function turns that into two display lists (`DrawList`), one for the static layer and one for the dynamic layer, made of the closed primitive set defined in `ARCHITECTURE.md` (rectangle, rounded rectangle, ellipse, arc, line, path, text in a rectangle, icon) with colours and fonts already resolved. The anatomy tables of §11 are therefore implemented here, not in the adapter. Unit-testable without JUCE; display lists are compared as text snapshots.

### 15.3 `ms_ui_juce` (adapter)

- `MsLookAndFeel` (`ui_juce/chrome/Chrome.h`) is the default look of the window: it draws JUCE chrome widgets (buttons in the four looks of §12.0, menus, alert windows, scroll bars, fields) from `ResolvedTheme` tokens.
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
