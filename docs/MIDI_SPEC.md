# MidiSurface — MIDI Specification

| | |
|---|---|
| Purpose | Defines the MIDI behaviour of MidiSurface: the typed event model, the MIDI 1.0 wire encoding of every message kind, the 14-bit and NRPN/RPN assemblers, the value pipeline in both directions, relative encoder modes, control-type behaviour, feedback and loop prevention, flow control, MIDI learn, routing and reconnection, lifecycle, the monitor, the threading and timing contract, and the path to MIDI 2.0. Coding agents implement `midi`, `mapping`, `routing`, `control_engine`, `diagnostics` and `midi_juce` test-first from this document; every table marked *normative* is a test table. |
| Status | Draft 1 |
| Related documents | `PRD.md` (requirements, glossary, releases), `ARCHITECTURE.md` (modules, ports, threads, ADR-08, ADR-09, ADR-14), `DATA_MODEL.md` (binding and message JSON, value channels), `PLATFORM_SUPPORT.md` (transports per platform), `UI_UX_SPEC.md` (screens that expose these functions), `TESTING.md` (gate procedures G3, G4, G5, G7), `BRIEF.md` (§7, §8) |

**Conventions.** "shall" is mandatory. Release labels `MVP`, `V1`, `FUT` as in PRD.md §6. Hex bytes are written `B0 07 64`. MIDI channels are 1–16 everywhere in this document; the wire nibble is `channel − 1`. Note 60 is named C3 (DATA_MODEL.md §4.8). JSON field names are those of DATA_MODEL.md §5 and are written in code font (`range.min`, `message.controller`). Constants are named `kName` and collected in §15.3. Test vector ids (`ENC-…`, `DEC-…`, `ASM-…`, `VAL-…`, `REL-…`, `CTL-…`, `FB-…`, `RL-…`, `LRN-…`, `RT-…`) are stable; tests cite them.

---

## 2. Scope and releases

### 2.1 Message kinds

| Message kind | Send | Receive | Release | Requirements |
|---|---|---|---|---|
| Control Change, 7-bit (`cc`) | yes | yes | `MVP` | REQ-MIDI-002 |
| Control Change, 14-bit (`cc14`) | yes | yes | `V1` | REQ-MIDI-003 |
| Note On / Note Off (`note`) | yes | yes | `MVP` | REQ-MIDI-004 |
| Program Change (`programChange`) | yes | yes | `MVP` | REQ-MIDI-005 |
| Pitch Bend (`pitchBend`) | yes | yes | `MVP` | REQ-MIDI-006 |
| Channel Pressure (`channelPressure`) | yes | yes | `MVP` | REQ-MIDI-007 |
| Polyphonic Pressure (`polyPressure`) | yes | yes | `V1` | REQ-MIDI-008 |
| NRPN (`nrpn`) | yes | yes | `V1` | REQ-MIDI-009 |
| RPN (`rpn`) | yes | yes | `V1` | REQ-MIDI-010 |
| System Exclusive (`sysex`) | yes (templates) | monitor only | `V1` | REQ-MIDI-011, REQ-MIDI-012 |
| Real-time Start, Continue, Stop (`realtime`) | yes, from a control | decoded, not bindable | `V1` | REQ-MIDI-013 |
| Real-time Clock, Active Sensing, Reset; system common | never sent | decoded and discarded safely | `MVP` | REQ-MIDI-001, REQ-ARCH-009 |
| MIDI 2.0 (UMP) | — | — | `FUT` | REQ-MIDI-015, REQ-ARCH-010 |

### 2.2 Functions (brief §7 "advanced functions")

| Function | Section | Release | Requirements |
|---|---|---|---|
| MIDI learn: note, `cc`, program change, pitch bend, pressure | §11 | `MVP` | REQ-MAP-001 |
| MIDI learn: 14-bit CC, NRPN, RPN recognition | §11 | `V1` | REQ-MAP-001 |
| Bidirectional feedback, no send-back, touch priority | §9 | `MVP` | REQ-MAP-002, REQ-MAP-003, REQ-MAP-004 |
| Relative encoder modes | §7 | `V1` | REQ-MAP-005 |
| Several messages from one control | §6, §10 | `MVP` | REQ-MAP-006 |
| Value range mapping | §6 | `MVP` | REQ-MAP-007 |
| Deduplication | §10 | `MVP` | REQ-MAP-008 |
| Rate limiting (`maxRate`) | §10 | `V1` | REQ-MAP-009 |
| Routing to different logical ports | §12 | `V1` (engine from `MVP`) | REQ-CONN-013, REQ-CFG-023, REQ-CFG-024 |
| Several devices at once | §12 | `V1` (engine from `MVP`) | REQ-CONN-014 |
| Hot-plug detection, automatic reconnection | §12 | `MVP` | REQ-CONN-015, REQ-CONN-016, REQ-CONN-017, REQ-NFR-003 |
| App's own virtual ports | §12 | `MVP` | REQ-CONN-006 |
| MIDI monitor | §14 | `MVP` (SysEx entries `V1`) | REQ-MAP-010, REQ-MIDI-012 |

---

## 3. Event model

`midi::MidiEvent` is the single typed message value used between `midi`, `routing`, `mapping`, `control_engine` and `diagnostics` (REQ-ARCH-010, ADR-09). It is trivially copyable and never allocates.

```
namespace ms::midi {
enum class MessageKind : std::uint8_t {
    noteOn, noteOff, polyPressure, controlChange, controlChange14, programChange,
    channelPressure, pitchBend, nrpn, rpn, sysEx, realtime };
struct Channel { std::uint8_t number; };          // 1-16; 0 only for sysEx and realtime
enum class EventFlag : std::uint8_t {
    none = 0, lsbPending = 1, dataIncrement = 2, dataDecrement = 4, truncated = 8 };
struct SysExView { const std::uint8_t* data; std::uint32_t size; std::uint32_t totalSize; };
struct MidiEvent {
    MessageKind   kind;
    Channel       channel;
    std::uint16_t index;     // note, controller, parameter or program; realtime: status byte
    std::uint32_t value;     // velocity, pressure, data value; 0 where unused
    std::uint8_t  bits;      // value bit width: 7 or 14 (32 reserved for MIDI 2.0)
    std::uint8_t  flags;     // EventFlag bits
    SysExView     sysex;     // bytes between F0 and F7; valid only during the delivering call
};
}
```

Factory functions (`MidiEvent::noteOn(ch, note, velocity)` and one per kind) return `Result<MidiEvent>` and enforce the invariants below; the encoder may therefore assume them (a violation is a programming error, asserted in debug builds).

| Kind | `channel` | `index` | `value` | `bits` | Invariants | Flags |
|---|---|---|---|---|---|---|
| `noteOn` | 1–16 | note 0–127 | velocity 1–127 | 7 | velocity 0 is never a `noteOn`; it is a `noteOff` | none |
| `noteOff` | 1–16 | note 0–127 | release velocity 0–127 | 7 | always 64 when sent by the app (§4.1) | none |
| `polyPressure` | 1–16 | note 0–127 | 0–127 | 7 | | none |
| `controlChange` | 1–16 | controller 0–127 | 0–127 | 7 | | none |
| `controlChange14` | 1–16 | MSB controller 0–31 | 0–16383 | 14 | LSB controller is `index + 32` | `lsbPending` allowed |
| `programChange` | 1–16 | program 0–127 | 0 | 7 | | none |
| `channelPressure` | 1–16 | 0 | 0–127 | 7 | | none |
| `pitchBend` | 1–16 | 0 | 0–16383, centre 8192 | 14 | | none |
| `nrpn`, `rpn` | 1–16 | parameter 0–16383 | 0–127 if `bits` 7, 0–16383 if `bits` 14 | 7 or 14 | flags `dataIncrement`/`dataDecrement` only on received events | `lsbPending` with `bits` 14 only; `dataIncrement` or `dataDecrement` with `value` 0 and `bits` 14 only |
| `sysEx` | 0 | 0 | 0 | 7 | `sysex.size` ≤ `kSysExMaxBytes`; every byte 0–127; `truncated` set when `totalSize > size` | none from the caller; the factory sets `truncated` itself |
| `realtime` | 0 | `F8`, `FA`, `FB`, `FC`, `FE` or `FF` | 0 | 7 | sent only with `FA`, `FB`, `FC` (REQ-MIDI-013) | none |

A flag that needs `bits` 14 but meets `bits` 7 is rejected with `midi.bits_invalid` (path `bits`); a flag the kind does not take, with `midi.flags_invalid`. Flags: `lsbPending` marks an assembled 14-bit value emitted on its MSB, with the LSB assumed 0 (§5). `truncated` marks a received SysEx longer than the buffer. The app never generates MIDI clock (`F8`).

Adapters (`midi_juce`) deliver and accept raw bytes only, with an endpoint and a `foundation::TimePoint` (REQ-ARCH-009). `Midi1Codec` (implementing `MidiCodec`) owns `MidiEncoder` and `MidiDecoder`.

---

## 4. Wire encoding

### 4.1 Encoder rules

1. One `MidiEvent` encodes to one complete wire sequence in `EncodedBytes` (capacity `kEncodedBytesCapacity`), without allocation.
2. The encoder never uses running status; every message carries its status byte. `nrpn`, `rpn` and `controlChange14` encode to several complete CC messages in one `EncodedBytes`, which `MidiSender::send` receives as one span (atomic, §10.3).
3. Every note off the app sends is `8n kk 40`: release velocity 64, the MIDI 1.0 value for transmitters without release-velocity sensing. That guarantee belongs to the producers, which build every note off with release velocity 64 (§8.2 `note`, §8.3, §8.4); the encoder writes the event's release velocity unchanged, so an event decoded from `80 3C 00` encodes to the same bytes. The decoder accepts any release velocity and note on with velocity 0 (D11).
4. `MidiSender::send` receives one or more complete messages per span; the adapter may split the span at status bytes to hand messages to the backend in order, which is framing, not interpretation.

### 4.2 Decoder rules

`MidiDecoder` is a byte-stream state machine, one per input endpoint, owned by that endpoint's `InputPipeline` and allocated at open (§12). It accepts any byte split across calls. State: running status (none or a channel status), the partial message, the SysEx buffer (`kSysExMaxBytes`), and counters.

| # | Input | Action |
|---|---|---|
| D1 | `80`–`EF` | Discard any incomplete channel message (`incomplete`+1). Set running status; collect 1 data byte (`C`, `D`) or 2 (others). |
| D2 | data byte `00`–`7F` with a running status | Collect; when complete, emit the event and keep running status. |
| D3 | data byte with no running status and not in SysEx | Discard (`orphanData`+1). |
| D4 | `F0` | Discard an incomplete channel message; clear running status; start SysEx. |
| D5 | data byte in SysEx | Append while `size < kSysExMaxBytes`; count every byte in `totalSize`. |
| D6 | `F7` in SysEx | Emit `sysEx` (flag `truncated` if `totalSize > size`); end SysEx. |
| D7 | `F7` outside SysEx | Ignore (`strayEox`+1). |
| D8 | `F1`–`F6` (system common, undefined) | Abort SysEx if active (`sysexAborted`+1); discard an incomplete message; clear running status; consume the defined data bytes (`F1`: 1, `F2`: 2, `F3`: 1, others 0) and discard (`ignored`+1). Not represented as `MidiEvent`. |
| D9 | `80`–`EF` or `F0` while in SysEx | Abort the SysEx (`sysexAborted`+1), then process the byte as D1 or D4. |
| D10 | `F8`–`FF` anywhere, including inside a message or SysEx | Emit `realtime` immediately for `F8`, `FA`, `FB`, `FC`, `FE`, `FF`; ignore `F9`, `FD`. Running status, the partial message and the SysEx are unchanged. |
| D11 | `9n kk 00` | Emit `noteOff` with value 0. |

Counters are atomics read by the frame pull (ARCHITECTURE.md §9.3); the decoder never logs.

### 4.3 Note On / Note Off — `MVP`

Status `9n` (on), `8n` (off); data: note 0–127, velocity 0–127.

All vectors in this table are `MVP`.

| Id | Event | Bytes |
|---|---|---|
| ENC-01 | `noteOn` ch 1, note 60, vel 100 | `90 3C 64` |
| ENC-02 | `noteOn` ch 10, note 36, vel 127 | `99 24 7F` |
| ENC-03 | `noteOn` ch 16, note 127, vel 1 | `9F 7F 01` |
| ENC-04 | `noteOff` ch 1, note 60, vel 64 | `80 3C 40` |
| ENC-05 | `noteOff` ch 10, note 36, vel 64 | `89 24 40` |
| DEC-01 | `80 3C 40` | `noteOff` ch 1, note 60, vel 64 |
| DEC-02 | `90 3C 00` | `noteOff` ch 1, note 60, vel 0 (D11) |

### 4.4 Polyphonic Pressure — `V1`

Status `An`; data: note, pressure.

All vectors in this table are `V1`.

| Id | Event | Bytes |
|---|---|---|
| ENC-06 | `polyPressure` ch 1, note 60, 50 | `A0 3C 32` |
| ENC-07 | `polyPressure` ch 5, note 64, 127 | `A4 40 7F` |

### 4.5 Control Change, 7-bit — `MVP`

Status `Bn`; data: controller 0–127, value 0–127. Controllers 120–127 (channel mode) are ordinary `controlChange` events for decoding and binding; the app sends them only when bound.

All vectors in this table are `MVP`.

| Id | Event | Bytes |
|---|---|---|
| ENC-08 | `controlChange` ch 1, cc 7, 100 | `B0 07 64` |
| ENC-09 | `controlChange` ch 2, cc 74, 0 | `B1 4A 00` |
| ENC-10 | `controlChange` ch 16, cc 127, 127 | `BF 7F 7F` |

### 4.6 Control Change, 14-bit — `V1`

Two `Bn` messages: MSB on controller `n` (0–31) with `value >> 7`, then LSB on `n + 32` with `value & 7F`. Both are always sent, MSB first, whenever the 14-bit value changes (a receiver resets its LSB when it receives an MSB, so sending only the changed byte is unsafe). Decoding: §5.1.

All vectors in this table are `V1`.

| Id | Event | Bytes |
|---|---|---|
| ENC-11 | `controlChange14` ch 1, cc 1, 8192 | `B0 01 40 B0 21 00` |
| ENC-12 | `controlChange14` ch 1, cc 1, 16383 | `B0 01 7F B0 21 7F` |
| ENC-13 | `controlChange14` ch 1, cc 1, 1 | `B0 01 00 B0 21 01` |
| ENC-14 | `controlChange14` ch 3, cc 7, 10000 | `B2 07 4E B2 27 10` |
| ENC-15 | `controlChange14` ch 16, cc 31, 0 | `BF 1F 00 BF 3F 00` |

### 4.7 Program Change — `MVP`

Status `Cn`; one data byte: program 0–127.

All vectors in this table are `MVP`.

| Id | Event | Bytes |
|---|---|---|
| ENC-16 | `programChange` ch 1, program 5 | `C0 05` |
| ENC-17 | `programChange` ch 16, program 127 | `CF 7F` |

### 4.8 Channel Pressure — `MVP`

Status `Dn`; one data byte.

All vectors in this table are `MVP`.

| Id | Event | Bytes |
|---|---|---|
| ENC-18 | `channelPressure` ch 1, 64 | `D0 40` |
| ENC-19 | `channelPressure` ch 10, 0 | `D9 00` |

### 4.9 Pitch Bend — `MVP`

Status `En`; data: LSB (`value & 7F`) first, then MSB (`value >> 7`). Centre 8192 = `00 40`.

All vectors in this table are `MVP`.

| Id | Event | Bytes |
|---|---|---|
| ENC-20 | `pitchBend` ch 1, 8192 | `E0 00 40` |
| ENC-21 | `pitchBend` ch 1, 0 | `E0 00 00` |
| ENC-22 | `pitchBend` ch 1, 16383 | `E0 7F 7F` |
| ENC-23 | `pitchBend` ch 2, 1000 | `E1 68 07` |

### 4.10 NRPN and RPN — `V1`

Parameter select: NRPN `Bn 63 pMSB`, `Bn 62 pLSB`; RPN `Bn 65 pMSB`, `Bn 64 pLSB`. Data entry: `Bn 06 dMSB`, and for 14-bit data `Bn 26 dLSB`. A 7-bit value is sent as `Bn 06 value` without CC 38. The complete sequence is sent on every change (default; no partial sends, no RPN null afterwards). Decoding: §5.2.

All vectors in this table are `V1`.

| Id | Event | Bytes |
|---|---|---|
| ENC-24 | `nrpn` ch 1, param 1029, 9000, 14-bit | `B0 63 08 B0 62 05 B0 06 46 B0 26 28` |
| ENC-25 | `nrpn` ch 1, param 300, 100, 7-bit | `B0 63 02 B0 62 2C B0 06 64` |
| ENC-26 | `nrpn` ch 16, param 16383, 16383, 14-bit | `BF 63 7F BF 62 7F BF 06 7F BF 26 7F` |
| ENC-27 | `rpn` ch 1, param 0 (bend range), 256 (2 semitones), 14-bit | `B0 65 00 B0 64 00 B0 06 02 B0 26 00` |
| ENC-28 | `rpn` ch 1, param 1 (fine tune), 8192, 14-bit | `B0 65 00 B0 64 01 B0 06 40 B0 26 00` |
| ENC-29 | `rpn` ch 1, param 0, 2, 7-bit | `B0 65 00 B0 64 00 B0 06 02` |

### 4.11 System Exclusive — `V1`

Encoding: `F0`, the template bytes of `message.data` with placeholders replaced, `F7` (`SysExTemplate`). `"value"` is replaced by the raw value (0–127); `"valueMsb"` by `raw >> 7` and `"valueLsb"` by `raw & 7F` (0–16383). Decoding: D4–D10. A received SysEx is shown in the monitor only (§14, REQ-MIDI-012); it never changes a value. `sysex` bindings have `direction: "out"` only (DATA_MODEL.md §5.3).

All vectors in this table are `V1`.

| Id | Event / input | Bytes / result |
|---|---|---|
| ENC-30 | template `[67, 16, 76, 2, 1, 0, "value"]`, raw 100 | `F0 43 10 4C 02 01 00 64 F7` |
| ENC-31 | template `[125, 1, "valueMsb", "valueLsb"]`, raw 300 | `F0 7D 01 02 2C F7` |

### 4.12 System real-time — `V1` send, `MVP` decode

Single bytes. Sent: `FA` Start, `FB` Continue, `FC` Stop, from a `realtime` binding on press. Received `F8`, `FE`, `FF` are decoded (D10) and never bound; the input pipeline queues `F8`, `FA`, `FB`, `FC` for the app (beat-repeat tempo) and drops `FE`, `FF` and SysEx, and the realtime events do not count as received activity; `FA`, `FB`, `FC` are not bindable in `V1` either.

All vectors in this table are `V1`.

| Id | Event | Bytes |
|---|---|---|
| ENC-32 | `realtime` Start / Continue / Stop | `FA` / `FB` / `FC` |

### 4.13 Decoder test vectors (normative)

All vectors in this table are `MVP`: the decoder must accept any byte stream from `MVP` on; SysEx events it emits reach the monitor from `V1`.

| Id | Input bytes (one stream) | Emitted events | Counters |
|---|---|---|---|
| DEC-05 | `90 3C 64 3E 64` | noteOn 60/100, noteOn 62/100 (running status) | — |
| DEC-06 | `B0 F8 07 64` | realtime F8, controlChange 7=100 | — |
| DEC-07 | `90 3C 64 FE 3E 64` | noteOn 60/100, realtime FE, noteOn 62/100 | — |
| DEC-08 | `F0 7D 01 F8 02 F7` | realtime F8, sysEx `7D 01 02` | — |
| DEC-09 | `3C 64` at stream start | none | orphanData 2 |
| DEC-10 | `90 3C B0 07 64` | controlChange 7=100 | incomplete 1 |
| DEC-11 | `90 3C 64 F3 01 3E 64` | noteOn 60/100 | ignored 1, orphanData 2 |
| DEC-12 | `F7` | none | strayEox 1 |
| DEC-13 | `F0 7D 01 90 3C 64` | noteOn 60/100 | sysexAborted 1 |
| DEC-14 | `F9 FD` | none | — |
| DEC-15 | `90 3C` then, in a second call, `64` | noteOn 60/100 | — |
| DEC-16 | `F0`, `kSysExMaxBytes + 10` data bytes, `F7` | sysEx, `size` = `kSysExMaxBytes`, `totalSize` = +10, `truncated` | — |
| DEC-17 | `C0 05 06` | programChange 5, programChange 6 | — |

---

## 5. Assemblers

Assemblers run in the `InputPipeline` after the decoder, on the midi-input thread, without allocation; their state is preallocated per endpoint. Every decoded `controlChange` is always emitted as a plain event too, so `cc` bindings and the monitor see the wire messages; assembled events are additional.

### 5.1 14-bit CC — `Cc14Assembler`

Active only for pairs `(channel, n)` that some `cc14` binding with direction `in`/`inout` declares on a logical port mapped to this endpoint; the set is a `routing` value type that `application` hands to `Router` after every compile and every port-map change, and the pipeline reads it without locks through `routing`'s own snapshot (type and operation names: ARCHITECTURE.md §5.8). State per declared pair: `msb` (unset or 0–127).

| Input on channel c | Condition | Action |
|---|---|---|
| CC `n` value m | pair declared | `msb := m`; emit `controlChange14(c, n, m << 7)` with `lsbPending` |
| CC `n + 32` value l | pair declared, `msb` set | emit `controlChange14(c, n, msb << 7 | l)` |
| CC `n + 32` value l | pair declared, `msb` unset | no assembled event (`lsbWithoutMsb`+1) |
| any other message | — | no effect on the pair |

A lone MSB is therefore a complete 7-bit-resolution update (MIDI 1.0: the LSB is reset when an MSB arrives); a following LSB refines it.

All vectors in this table are `V1`.

| Id | Declared | Input | Assembled events |
|---|---|---|---|
| ASM-01 | ch 1, n 1 | `B0 01 40 B0 21 05` | cc14 1 = 8192 (lsbPending), cc14 1 = 8197 |
| ASM-02 | ch 1, n 1 | `B0 01 41 B0 01 42` | 8320 (lsbPending), 8448 (lsbPending) |
| ASM-03 | ch 1, n 1 | `B0 21 10` after open | none |
| ASM-04 | ch 1, n 1 | `B0 01 40 B0 07 64 B0 21 05` | 8192 (lsbPending), 8197; plain cc 7 = 100 between them |
| ASM-05 | ch 1, n 1 | `B0 01 40 B1 21 05` | 8192 (lsbPending) only (LSB on another channel) |
| ASM-06 | ch 1, n 1 | `B0 02 40` | none (n 2 not declared) |

### 5.2 NRPN / RPN — `ParameterNumberAssembler`

Always active, one state per `(endpoint, channel)`: `space` ∈ {none, nrpn, rpn}, `pMsb`, `pLsb` (unset or 0–127), `dMsb` (unset or 0–127). Initial: none, unset, unset, unset.

| Input | Action |
|---|---|
| CC 99 = x | if `space ≠ nrpn`: `space := nrpn`, `pLsb := unset`; `pMsb := x`; `dMsb := unset` |
| CC 98 = x | if `space ≠ nrpn`: `space := nrpn`, `pMsb := unset`; `pLsb := x`; `dMsb := unset` |
| CC 101 = x / CC 100 = x | same with `rpn` |
| CC 101 = 127 and CC 100 = 127 both current (RPN null) | `space := none`, all unset |
| CC 6 = x, selection complete¹ | `dMsb := x`; emit `nrpn`/`rpn(c, pMsb << 7 | pLsb, x << 7)`, `bits` 14, `lsbPending` |
| CC 38 = x, selection complete, `dMsb` set | emit value `dMsb << 7 | x`, `bits` 14 |
| CC 38 = x, `dMsb` unset | drop (`dataWithoutMsb`+1) |
| CC 96 / CC 97, selection complete | emit with `value` 0, `bits` 14 and flag `dataIncrement` / `dataDecrement`; data byte ignored |
| CC 6, 38, 96, 97 without a complete selection | no assembled event (`dataWithoutParameter`+1) |
| any other message | no effect |

¹ complete: `space ≠ none` and `pMsb`, `pLsb` both set.

A binding with `resolution: 7` takes `raw = value >> 7` from an assembled event; with `resolution: 14`, `raw = value`. Increment/decrement change the binding's last known raw (§9.2) by ±1 at its resolution, clamped to the range.

All vectors in this table are `V1`.

| Id | Input (ch 1 unless stated) | Assembled events |
|---|---|---|
| ASM-07 | `B0 63 08 B0 62 05 B0 06 46 B0 26 28` | nrpn 1029 = 8960 (lsbPending), nrpn 1029 = 9000 |
| ASM-08 | ASM-07, then `B0 06 47` | + nrpn 1029 = 9088 (lsbPending) |
| ASM-09 | ASM-07, then `B0 62 06 B0 06 10` | + nrpn 1030 = 2048 (lsbPending) |
| ASM-10 | ASM-07, then `B0 60 00` | + nrpn 1029, dataIncrement |
| ASM-11 | ASM-07, then `B0 65 7F B0 64 7F B0 06 10` | none added (`dataWithoutParameter` 1) |
| ASM-12 | `B0 63 08 B0 07 64 B0 62 05 B0 06 46` | nrpn 1029 = 8960 (lsbPending); plain cc 7 = 100 |
| ASM-13 | ASM-07, then `B0 65 00 B0 06 02` | none added (RPN selection incomplete) |
| ASM-14 | ASM-13, then `B0 64 00 B0 06 02` | + rpn 0 = 256 (lsbPending) |
| ASM-15 | `B0 63 00 B0 62 01 B0 26 05` | none (`dataWithoutMsb` 1) |
| ASM-16 | `B0 63 08 B1 62 05 B0 06 46` | none (ch 1 selection incomplete) |

---

## 6. Value pipeline

DATA_MODEL.md §2.1 owns gesture → channel value `v` (control `invert`, `curve`, `steps`). This section starts at `v`. `mapping` implements the stages; `control_engine` runs them.

### 6.1 Outgoing (value messages)

| Stage | Formula | Notes |
|---|---|---|
| 1 Range | `x = min + v · (max − min)` with `min = range.min`, `max = range.max` (defaults: message full range, DATA_MODEL.md §5.3) | `min > max` reverses; `min = max` is constant |
| 2 Round | `raw = clamp(floor(x + 0.5), lo, hi)`, `lo = min(min, max)`, `hi = max(min, max)`, in `double` | Round half up; resolution is that of the message type |
| 3 Deduplicate | skip if `raw = lastRaw(binding)` (§10.1) | Always on (REQ-MAP-008) |
| 4 Rate limit (`V1`) | §10.2 | Only with `maxRate` |
| 5 Encode, send | build `MidiEvent`, `MidiEventSink::send` | §4 |

The control's curve, inversion and steps are already part of `v` (DATA_MODEL.md §2.1); a binding has no curve of its own.

Message-specific rules (DATA_MODEL.md §5.3):

- **`note`.** The binding follows the source value `v`, not `raw`: when `v` leaves 0 (note off) it sends note on with velocity `max(raw, 1)`; when `v` returns to 0 it sends note off (`8n kk 40`), whatever `range` says; other changes send nothing (velocity is latched at note on). `range` maps velocity only; a reversed range reverses the velocity mapping. Every note on is therefore followed by a note off; cancel, release and every lifecycle event that sets `v` to 0 (§13) send it through this rule. Dedup is implied by the note state.
- **`programChange` without `program`.** `raw` is the program number.
- **Event messages** (`programChange` with `program`, `sysex` without placeholders, `realtime`): sent once when `v` changes from 0 to a value above 0 (press); never on release; no range and no dedup; `maxRate` cannot be set on them (DATA_MODEL.md §5.1).
- **`sysex` with placeholders**: `raw` fills the template (§4.11).
- **`relative`**: §7 replaces stages 1–3.

### 6.2 Incoming (inverse)

| Stage | Formula |
|---|---|
| 1 Raw | from the event per message type: velocity (`noteOn`), `value` (cc, pressure, pitch bend), `index` (program change), `value` or `value >> 7` (nrpn/rpn by `resolution`) |
| 2 Range inverse | `v = clamp((raw − min) / (max − min), 0, 1)`; if `min = max`: `v = 1` when `raw = min`, else `v = 0`. `note`: a `noteOff` (any release velocity, or note on with velocity 0) sets `v = 0` directly; a note on with velocity above 0 sets the inverse-mapped value |
| 3 Channel kind | `continuous`: `v := Q(v)` (control `steps`, DATA_MODEL.md §2.1); `binary`: `v := (v > 0) ? 1 : 0`; `gate`: `v` as is |
| 4 Store | `ValueStore::set(channel, v, ValueOrigin::inbound(binding))`; `lastRaw(binding) := raw` |

Round-trip property (unit test over every raw value of the ranges 0–127, 127–0, 0–16383, 16383–0 and 5–9): `forward(inverse(raw)) = raw`. This guarantees that a received value, if ever re-evaluated for its own binding, reproduces the same raw and is deduplicated.

### 6.3 Test vectors (normative)

VAL-12, VAL-23 and VAL-24 need note state or press detection and are therefore tested in `control_engine`, not in the stateless `mapping` stages.

| Id | Rel. | Binding | Input | Output |
|---|---|---|---|---|
| VAL-01 | `MVP` | `cc`, default range 0–127 | v 0 / 1 | raw 0 / 127 |
| VAL-02 | `MVP` | same | v 0.5 | 64 (63.5 rounds up) |
| VAL-03 | `MVP` | same | v 0.25 / 0.75 | 32 / 95 |
| VAL-04 | `MVP` | `cc`, range 127–0 | v 0 / 0.5 / 1 | 127 / 64 / 0 |
| VAL-05 | `MVP` | `cc`, range 20–100 | v 0.5 | 60 |
| VAL-06 | `MVP` | `pitchBend`, default 0–16383 | v 0.5 / 1 | 8192 / 16383 |
| VAL-07 | `V1` | `cc14`, default | v 0.3 | 4915 |
| VAL-12 | `MVP` | `note`, range 0–100 (drum pad) | v 1, then v 0 | note on vel 100, then note off |
| VAL-13 | `MVP` | `cc`, range 0–1 | v 0.2 | 0 |
| VAL-14 | `MVP` | inverse, `cc` 0–127 | raw 64 | v 0.503937 (forward → 64) |
| VAL-15 | `MVP` | inverse, `cc` 127–0 | raw 64 | v 0.496063 |
| VAL-16 | `MVP` | inverse, `cc` 20–100 | raw 10 | v 0 (clamped) |
| VAL-17 | `MVP` | inverse, `pitchBend` | raw 8192 | v 0.500031 |
| VAL-19 | `MVP` | inverse, `note` 0–100, gate channel | vel 127 / 50 / note off | v 1 / 0.5 / 0 |
| VAL-20 | `MVP` | inverse, `cc` 0–127, binary channel | raw 0 / 1 / 127 | v 0 / 1 / 1 |
| VAL-21 | `MVP` | inverse, `cc` 127–0, binary channel | raw 127 / 0 | v 0 / 1 |
| VAL-22 | `V1` | inverse, `cc` 0–127, knob `steps` 5 | raw 70 | v 0.5 (0.551181 quantised) |
| VAL-23 | `MVP` | `programChange` without `program` | v 1 | `C0 7F` |
| VAL-24 | `MVP` | `programChange`, `program` 5, button | press / release | `C0 05` / nothing |

---

## 7. Relative modes — `V1`

A `cc` binding with `relative` (DATA_MODEL.md §5.4) sends and receives increments. `RelativeEncoding` strategies in `mapping`, one per `relative.mode`, registered in `RelativeEncodingRegistry`.

### 7.1 Outgoing

1. The behaviour reports, in its `BehaviorOutput`, the requested change `d` of the channel value before clamping to [0, 1], so a target out of step with the surface still receives increments at the end stops.
2. Per binding, an accumulator `acc` (initially 0): `acc := acc + d · stepsPerRange`; `n := trunc(acc)` (toward zero); `acc := acc − n`.
3. If `n = 0`, nothing is sent. Otherwise `n` is sent as one message per chunk of at most 63 units in its sign, in one call (e.g. −100 → −63, −37).
4. Step size is `1 / stepsPerRange` of the full range. Acceleration is implicit: a faster gesture yields larger `|n|` per message. No dedup applies; rate limiting sums pending deltas (§10.2).
5. `acc` is reset when the project opens and when the binding's port reconnects.

### 7.2 Encodings (normative, `REL-01`)

All vectors in this table are `V1`.

| Delta | `twosComplement` (`d & 7F`) | `signMagnitude` (bit 6 = negative) | `binaryOffset` (`64 + d`) |
|---|---|---|---|
| +1 | `01` | `01` | `41` |
| +2 | `02` | `02` | `42` |
| +10 | `0A` | `0A` | `4A` |
| +63 | `3F` | `3F` | `7F` |
| −1 | `7F` | `41` | `3F` |
| −2 | `7E` | `42` | `3E` |
| −10 | `76` | `4A` | `36` |
| −63 | `41` | `7F` | `01` |

Decoding (incoming, `inout`/`in` bindings): `twosComplement`: `b < 64 ? b : b − 128`; `signMagnitude`: `b & 40 ? −(b & 3F) : b`; `binaryOffset`: `b − 64`. A decoded 0 (`twosComplement` `00`, `signMagnitude` `00` or `40`, `binaryOffset` `40`) is ignored. `twosComplement` `40` decodes to −64 and `binaryOffset` `00` to −64. An incoming delta `n` sets `v := clamp(v + n / stepsPerRange, 0, 1)` with origin `inbound(binding)`.

All vectors in this table are `V1`.

| Id | Binding | Input | Output |
|---|---|---|---|
| REL-02 | `twosComplement`, `stepsPerRange` 128, ch 1, cc 60 | d = +1/128 | `B0 3C 01` |
| REL-03 | same | d = +0.004, then +0.004 | nothing, then `B0 3C 01` (acc 0.024 kept) |
| REL-04 | same | d = −0.5 | `B0 3C 41 B0 3C 7F` (−63, −1) |
| REL-05 | `signMagnitude`, 128 | d = −0.5 | `B0 3C 7F B0 3C 41` |
| REL-06 | `binaryOffset`, 256 | d = +0.25 | `B0 3C 7F B0 3C 41` (+63, +1) |
| REL-07 | `twosComplement`, 128, v 0.5 | receive `B0 3C 7E` | v 0.484375 |
| REL-08 | `signMagnitude`, 128, v 0.5 | receive `B0 3C 40` | unchanged |

---

## 8. Control-type behaviour

### 8.1 Value channels and events

| Type | Channel (kind) | Produces (out) | Consumes (in) | Rel. |
|---|---|---|---|---|
| `knob`, `fader` | `value` (continuous) | every value change from gestures | absolute or relative | `MVP` |
| `encoder` | `value` (continuous) | value changes; increments via `relative` | same | `V1` |
| `xyPad` | `x`, `y` (continuous) | each axis separately; one gesture event changing both sends `x` bindings first, then `y` | per axis | `MVP` |
| `button` | `value` (binary) | §8.2 | `v > 0 → 1` | `MVP` |
| `drumPad` | `value` (gate) | 1 on first touch, 0 on last release | any intensity (0, 1] | `MVP` |
| `keyboard` | `notes` (noteEvents) | note on/off per key (§8.3) | displays held notes | `V1` (fast track) |
| `padGrid` | `notes` (noteEvents) | note on/off per pad (§8.3) | displays held notes | fast track |
| `valueDisplay`, `led`, `meter` | `value` (continuous, input only) | nothing | absolute | `V1` |
| `label`, `divider`, `group`, `pageSelector` | none | nothing | nothing | — |

Within one channel change, bindings are processed in their array order; each emits at most its own sequence (REQ-MAP-006).

**Steps (fast track).** A `knob` or `fader` with `scale` `steps` and 2–16 `stepLabels` (DATA_MODEL.md §4.1a) quantizes its position to `i/(N−1)` on every gesture change: drag (a drag accumulates the unquantized position, or angle for an absolute knob, for the gesture), wheel (one step per event), reset to the default and spring return. The sent values are therefore evenly spaced over the binding range, endpoints included (N = 4 over 0–127: 0, 42, 85, 127), and dedup sends nothing while the step stays. Incoming values are not quantized; the display shows the label of the nearest step. The value text of the other scales is computed from the sent 7-bit value (the first binding's range), so a narrowed range still reads right.

### 8.2 Button behaviours (`behavior`)

| `behavior` | Pointer down | Pointer up | Cancel |
|---|---|---|---|
| `momentary` | v := 1 | v := 0 (last pointer) | v := 0 |
| `toggle` | v := 1 − v | nothing | nothing |
| `trigger` | v := 1; pulse timer starts | nothing | if pulse active: v := 0 now |

**Trigger timing.** The automatic 0 is applied at the first `Engine::pullFrame` at or after `press + kTriggerPulse` (so within one frame of 100 ms). A press while a pulse is active first applies v := 0 (sending the off values), then v := 1 and restarts the pulse, so every press sends one on value (REQ-CFG-021).

Velocity: buttons and pads have no velocity source; `v = 1` maps to `range.max` (DATA_MODEL.md §4.7, §14 Q2).

### 8.3 Keyboard

Each key is its MIDI note `lowNote`…`highNote`. Pointer down on a key → note on, velocity `range.max` (default 127); pointer sliding onto another key → note off for the old key, then note on for the new key; up or cancel → note off. A key held by two pointers sends one note on and its note off when the last pointer leaves. Every `out`/`inout` binding of `notes` sends on its own channel and port. Incoming `noteOn`/`noteOff` on an `in`/`inout` binding's channel and port mark keys as held/released for display only; nothing is sent. `maxRate` cannot be set on note bindings (DATA_MODEL.md §5.1). Velocity is always `range.max`.

**Octave shift** (fast track): − and + shift every key by −12 / +12, limited so every key stays within 0–127 (default 60–72: −5 to +4). Before the shift, every held note gets its note off; a pointer still on a key sounds again only when it moves to another key. The shift is per control and kept in the runtime state (DATA_MODEL.md §9.1).

**HOLD** (fast track, keyboard only; session state, never saved): with HOLD on, a note sounds while a pointer holds it or it is *latched*. A pointer leaving a key (up, cancel, slide to another key) latches it instead of sending note off. Pointer down on a latched key unlatches it and sends its note off (the touch then plays nothing); a pointer sliding onto a latched key adds a holder but sends no note on and no note off. HOLD off sends note off for every latched note no pointer holds; notes still under a finger end at their up. An octave shift with HOLD on sends no note offs: held notes join the latched ones (they are absolute notes). Latched notes follow the toggle-note rule of §13: they survive page switch, background and Edit Mode (the pointers cancel into the latch), and get note off at project close or switch, binding deletion or retarget; a new output endpoint forgets them without sending (§9.2). Inbound note off never clears a latched key.

**padGrid** (fast track): pad *i* (0 bottom-left, left to right, then upward) is note `baseNote + i`. Pointer down → note on, up or cancel → note off; a pointer stays on its pad (no glissando); a pad held by two pointers sounds once. Incoming notes light pads as for the keyboard.

**Arpeggiator** (fast track, keyboard only; the ARP cell is session state, never saved, off at project open; the props `arpMode`, `arpRate`, `arpOctaves`, `arpGate` are saved, DATA_MODEL §4.8): with ARP on, the keyboard's *sounding set* (notes held by a pointer or latched by HOLD, semantics unchanged) is played by the arp instead of sounding. ARP on: note off for every sounding note, then the arp starts on the set. ARP off: note off for the arp note, then note on for every note still in the set. Set empty: arp note off and the pattern resets. The pattern is the set expanded over `arpOctaves` (+12 each, notes above 127 skipped): `up` ascending, `down` descending, `upDown` up then down without repeating the top and bottom notes, `asPlayed` press order for each octave in turn, `random` uniform over the expanded list (random_device seed; `Engine::seedArp` in tests). A set change mid-pattern keeps the step index modulo the new length. Timing is the beat-repeat tick position below: the first note plays at once when the set goes from empty to non-empty (with no clock and no other arp running the grid is aligned to that note), later steps on the grid of multiples of `arpRate` ticks (the six repeat rates, default `1/16`) at the first display frame at or after the tick; a stall gives one step; `FA` makes tick 0 the next step. Each step sends note off for the previous arp note if still on, then note on (velocity `range.max`, the keyboard's channel and bindings). The gate note off comes after `arpGate` % of a step, counted in ticks and rounded (at least 1 tick; 100 % = legato, the off comes with the next step). A rate or mode change applies from the next step. Octave − / + behaves as before (held notes get note off first); inbound MIDI never feeds the arp.

**Beat repeat** (fast track, padGrid only; session state, never saved; starts off at 1/16): REPEAT on, a held pad is retriggered on a grid of MIDI clock ticks (24 per quarter note); the press itself is the normal note on. Rates `1/4` 24 · `1/8` 12 · `1/8T` 8 · `1/16` 6 · `1/16T` 4 · `1/32` 3 ticks; the rate strip shows all six, a touch on a rate cell selects it and slides along the strip (UI_UX_SPEC §7.8a); a finger resting on the rate cells repeats even while REPEAT is off (momentary, released with the finger). The tick position is the count of received `F8` (`FA` Start sets the count to −1, so the first `F8` after it is tick 0; `FB` and `FC` change nothing), while an `F8` was seen in the last 500 ms; otherwise it advances at the app tempo (Settings "Repeat tempo", `preferences.repeatTempo`, default 120 BPM, pushed to `Engine::setTempo`, 20–300) from the last tick, keeping count and phase. Without a clock the grid is aligned to the first press while no pad repeats (hits at press + n · step). On each frame, if the grid tick `g` (the latest multiple of the rate at or before the position) is above the last hit, every distinct note held by a pointer whose first tick (press + half a step) is ≤ `g` gets note off immediately followed by note on (100 % gate, velocity `range.max`), once however many pointers hold it; a stall gives one hit, never a burst, and a tick below the last hit re-arms every pointer without a hit. `FA` also makes grid tick 0 hit for held pads (the downbeat); a clock appearing or returning without `FA` carries on from the internal position. A rate change, REPEAT on or a finger arriving on the strip while held gives no instant hit. REPEAT off with no finger on the strip, release, a bank shift (note off for all) or a page switch end the hits. Hits fire on the first display frame after their tick (jitter ≤ 1 frame, 8–17 ms). The single `drumPad` has no repeat.

**Host transport as clock (AUv3 plug-in, fast track).** In the plug-in the tick source is also fed by the host transport (ADR-21, ARCHITECTURE §5.20): each render block `HostClock` takes `{playing, ppqStart, bpm, blockSeconds}` from the host's play head. A stopped→playing edge, or any jump of `ppqStart` away from the previous block's end by more than 1/24 beat (loop, relocate, either direction), sends `FA`; while playing, one `F8` goes in for every 1/24-beat boundary in [ppqStart, ppqEnd) (`ceil(ppqEnd·24) − ceil(ppqStart·24)`, at most 96 per block), so a block that starts on a boundary sends tick 0 right after `FA`. A block with a non-finite or non-positive bpm, block length or position sends nothing. While the host plays, the host's own `F8`, `FA`, `FB`, `FC` on the MIDI input are dropped, so ticks are never counted twice; while it is stopped no clock is synthesised and an `F8` the host routes in counts as in §8.3 above, and without one the Settings repeat tempo applies (the host BPM is not used while stopped). `FA` aligns tick 0 to the start point, not to a bar line; host MIDI clock is not required. The plug-in has **no MIDI thru**: input is feedback for the controls and is not forwarded to the output.

Implementation: the binding compiles to `TargetKind::noteStream`; it matches every inbound note on its channel and port, whatever the touch (§9.1 rule 3).

### 8.4 Note off

Every note off the app sends is `8n kk 40` (§4.1).

### 8.5 Test vectors (normative)

| Id | Rel. | Control and binding | Gesture | Bytes |
|---|---|---|---|---|
| CTL-01 | `MVP` | button `momentary`, `cc` 64, ch 1 | down / up | `B0 40 7F` / `B0 40 00` |
| CTL-02 | `MVP` | button `toggle`, same | down, up, down | `B0 40 7F`, nothing, `B0 40 00` |
| CTL-03 | `MVP` | button `trigger`, same | down at t; frame at t+100 ms; up | `B0 40 7F`; `B0 40 00`; nothing |
| CTL-04 | `MVP` | button `trigger`, same | down at t, down at t+30 ms | `B0 40 7F`, `B0 40 00 B0 40 7F` |
| CTL-05 | `MVP` | drumPad, `note` 36 ch 10, range 0–100 | down / up | `99 24 64` / `89 24 40` |
| CTL-06 | `MVP` | drumPad, same | two pointers down, first up, second up | `99 24 64`, nothing, `89 24 40` |
| CTL-07 | `V1` | keyboard ch 1, default range | key 60 down, slide to 62, up | `90 3C 7F`, `80 3C 40 90 3E 7F`, `80 3E 40` |
| CTL-08 | `V1` | button, `realtime` `start` | down / up | `FA` / nothing |
| CTL-09 | `V1` | knob with `cc` 7 and `cc14` 1, ch 1 | v → 0.5 | `B0 07 40`, then `B0 01 40 B0 21 00` |
| CTL-10 | `MVP` | drumPad, `note` 36 ch 10, range 20–100 | down / up | `99 24 64` / `89 24 40` |
| CTL-11 | `MVP` | drumPad, `note` 36 ch 10, range 100–0 | down / up | `99 24 01` (raw 0, velocity at least 1) / `89 24 40` |

---

## 9. Feedback and loop prevention

### 9.1 Rules (REQ-MAP-002 to REQ-MAP-004, ADR-14)

1. **Matching.** An inbound event matches a binding when the binding's direction is `in` or `inout`, its effective input port is among the event's logical ports, and channel, kind family and index are equal. Kind family: `note` matches `noteOn` and `noteOff`; `programChange` without `program` matches any program; `cc14`, `nrpn`, `rpn` match assembled events; received SysEx matches nothing. The compiled incoming table (`IncomingMatch`) is a sorted array searched without allocation.
2. **Learn first.** While learn is armed (§11), inbound events go only to learn and are not applied.
3. **Touch priority.** "Touched" is per control: from the first pointer down on the control until its last pointer is up or cancelled, every value channel of the control is touched (both axes of an `xyPad`; an encoder or knob during a relative drag). Events for a touched channel are dropped and discarded (`touchDropped`+1); nothing is applied on release. Display-only controls are never touched; keyboard notes are display events and are not affected.
4. **Apply.** Otherwise the inverse pipeline (§6.2) runs and stores `v` with `ValueOrigin::inbound(binding)`; `lastRaw(binding) := raw`. Several matching bindings are applied in compiled order; for one channel the last applied wins.
5. **No send-back.** A change with origin `inbound(B)` never runs the outgoing pipeline of `B` (REQ-MAP-003).
6. **No forwarding.** An inbound change is never sent through any binding, including the channel's other bindings.
7. **Gestures.** A gesture change runs the outgoing pipeline for every `out`/`inout` binding of the channel; dedup compares against `lastRaw`, which inbound updates (rule 4), so a gesture reproducing a received raw sends nothing on that binding.
8. **No local loopback.** Messages the app sends are never fed into its own input path; two controls bound to the same message are linked only through the target's feedback.
9. Inbound changes apply to controls on hidden pages and in Edit Mode.

**Touch race.** The midi-input thread checks a channel's touched flag and then writes the inbound value; the main thread can set the flag and write a gesture value between those two steps, so a stale inbound value can overwrite a touched channel. The engine therefore keeps, on the main thread, the last gesture value of every touched channel; at the start of `Engine::pullFrame`, before dirty values are collected, every touched channel whose stored value differs from its gesture value is rewritten with the gesture value (`ValueOrigin::gesture`; nothing is sent). The UI reads values only through `pullFrame`, so the stale value is never drawn; inbound writes never cause a send; `lastRaw` keeps the inbound raw, which is correct because the target reported it (FB-11).

Rules 4–6 make a loop impossible: a received value cannot cause a send, so an echo from the target can at most set the value it already reports.

### 9.2 Binding state

Per binding, `control_engine` keeps `lastRaw` (`std::atomic<std::int32_t>`, −1 = unknown; written by gestures on main and by rule 4 on midi-input), the note state of `note` bindings, the rate-limiter state and the relative accumulator. `lastRaw` and note states become unknown/off on project open and when the binding's port connects or reconnects.

### 9.3 Late echoes and the G7 fallback

A target that echoes every value it receives can deliver echoes after the control is released; they are applied in order (FB-01), so the control may step back briefly to values it already passed. Gate G7 measures whether this is visible. The predefined G7 fallback, implemented only if the gate fails, is a release hold-off: for `kReleaseHold` after the last pointer leaves, the control still counts as touched for rule 3, and the latest inbound value dropped during the hold is applied when it ends. Wheel input does not set the touched flag; if G7 adopts the hold-off, it also starts after the last wheel event.

### 9.4 Scenarios (normative)

| Id | Rel. | Setup | Sequence | Expected |
|---|---|---|---|---|
| FB-01 | `MVP` | fader, `cc` 7 `inout`, port main; DAW echoes everything | user sends 64, 65, 66 (t = 0, 10, 20 ms), releases at 30; echoes arrive at 40, 50, 60 | v := 64/127, 65/127, 66/127 in order; nothing sent |
| FB-02 | `MVP` | same, no DAW echo | DAW automation sends 90 at t = 2 s | v := 90/127; nothing sent |
| FB-03 | `MVP` | same | DAW sends 90 while the fader is touched; user releases | 90 dropped; after release v unchanged (discarded) |
| FB-04 | `V1` | knob: A `cc` 7 `in` (port main), B `cc` 7 `out` (port synth) | receive `B0 07 64` on main | v := 100/127; B sends nothing (rule 6) |
| FB-05 | `MVP` | two knobs K1, K2, each `cc` 7 `inout` on main; target echoes | user moves K1 to 64 and holds it; echo arrives | K1 sends `B0 07 40`; echo dropped for K1 (touched); K2 := 64/127; K2 sends nothing |
| FB-06 | `MVP` | as FB-05, target does not echo but a hardware controller on the same input sends cc 7 = 30 | — | K1 and K2 both := 30/127 unless touched |
| FB-07 | `MVP` | xyPad, `x` → cc 1, `y` → cc 2, both `inout` | `B0 02 50` arrives while only the x axis is being dragged | dropped (the whole control is touched) |
| FB-08 | `MVP` | fader, `cc` 7 `inout` | receive `B0 07 40`; user touches and the gesture yields raw 64, then 65 | v := 64/127; first gesture sends nothing (dedup against `lastRaw`); then `B0 07 41` |
| FB-09 | `MVP` | knob on a page that is not shown, `cc` 7 `in` | receive `B0 07 64` | v := 100/127 |
| FB-10 | `MVP` | learn armed on another binding | `B0 07 64` arrives | goes to learn only; no value changes |
| FB-11 | `MVP` | fader, `cc` 7 `inout`, touched, last gesture value g = 64/127 | an inbound `B0 07 14` is written to the store after its touched check passed (race) | next `Engine::pullFrame`: stored value is g again, before dirty values are collected; nothing sent; `lastRaw` = 20 |
| FB-12 | `V1` | fader A (`cc` 7 `out`) touched at gesture value g; knob B (`cc` 8 `out`); preset P covers A and B | user recalls P while holding A | B := preset value and sends its `cc` 8; A keeps g and sends nothing |

---

## 10. Flow control

### 10.1 Deduplication — `MVP`

Always on (REQ-MAP-008). A value message is not sent when its `raw` equals the binding's `lastRaw`. `lastRaw` is updated when the engine hands the event to the sink, whether or not the port is connected (§12.4); it is reset as §9.2 states. Event messages, note transitions and relative increments are not deduplicated by value (notes follow their state, §6.1).

### 10.2 Rate limiting — `V1`

Applies to bindings with `maxRate` = R. `maxRate` cannot be set on `note` bindings or event messages (DATA_MODEL.md §5.1), so notes and events are never delayed or merged. Interval `T = ceil(10⁹ / R)` ns. State: `nextAllowed` (initially 0), `pending` (empty or a raw value; for relative bindings a summed delta).

| Event at time t | Condition | Action |
|---|---|---|
| new `raw` r (after stages 1–2) | `pending` empty, `r = lastRaw` | nothing (dedup) |
| new `raw` r | `pending` empty, `t ≥ nextAllowed`, `r ≠ lastRaw` | send r now; `lastRaw := r`; `nextAllowed := t + T` |
| new `raw` r | otherwise | `pending := r` (latest wins) |
| tick (every `Engine::pullFrame` and every gesture event) | `pending` set, `t ≥ nextAllowed` | if `pending ≠ lastRaw`: send, `lastRaw := pending`, `nextAllowed := t + T`; clear `pending` |

For a relative binding `pending` sums deltas, "equal to `lastRaw`" reads "summed delta is 0", and `lastRaw` is not used. The first message after an idle period of at least T is never delayed, because then `t ≥ nextAllowed` and `pending` is empty. The trailing value is sent at the first tick after the interval ends, so at most one display frame late. On project close, page switch and suspend, pending values are flushed immediately.

All vectors in this table are `V1`.

| Id | `maxRate` 10 (T = 100 ms), lastRaw 9 | Sends |
|---|---|---|
| RL-01 | r 10 at t = 0 | 10 at 0 |
| RL-02 | then r 11 at 20, r 12 at 50, tick at 100 | 12 at 100 |
| RL-03 | then r 13 at 150, r 12 at 160, tick at 200 | nothing (pending equals lastRaw) |
| RL-04 | then r 14 at 210 | 14 at 210 (no send since 100) |
| RL-05 | then r 15 at 900 | 15 at 900 (idle) |
| RL-06 | relative binding, deltas +3 at 0, +2 at 10, +4 at 40, tick at 100 | +3 at 0, +6 at 100 |

### 10.3 Ordering and atomicity

- Messages of one binding are emitted in the order of their changes; a pending value replaces, never overtakes, older ones.
- `controlChange14`, `nrpn`, `rpn` and SysEx sequences are one `MidiEvent`, encoded into one `EncodedBytes` and passed in one `MidiSender::send` call; nothing is interleaved inside them.
- All sends happen on the main thread (ADR-08); in the G3 fallback one sender thread drains a single FIFO queue of whole `EncodedBytes`, so order and atomicity are unchanged.

---

## 11. MIDI learn

### 11.1 State machine

`LearnDetector` (`mapping`) runs on the main thread. While armed, the input path pushes every channel-voice wire event (decoded, not assembled) as a `LearnCandidate{logical ports, event, time}` to its producer's UI-event queue; `Engine::pullFrame` feeds them to the detector in time order.

| State | Event | Next | Action |
|---|---|---|---|
| idle | user arms binding B (Edit Mode) | armed | start `kLearnTimeout` |
| armed | qualifying candidate that cannot start a sequence | idle | apply result |
| armed | qualifying candidate that can start a sequence (`V1`: CC 0–63, 98–101) | settling | remember first; start `kLearnSettle` |
| settling | candidate completing the sequence (CC n+32 or CC n for 14-bit; CC 38 after CC 6 for NRPN/RPN) | idle | apply sequence result |
| settling | `kLearnSettle` elapsed after an NRPN/RPN selection and CC 6 | idle | apply the 7-bit NRPN/RPN result |
| settling | `kLearnSettle` elapsed | idle | apply result of the first candidate |
| armed, settling | non-qualifying candidate | unchanged | — |
| armed | `kLearnTimeout` elapsed | idle | `UserNotice` with code `learnTimedOut` (text: UI_UX_SPEC.md §11.6) |
| any | cancel, re-arm another binding, leave Edit Mode, project close, B or its control deleted | idle | discard |

In an `MVP` build no candidate can start a sequence; every qualifying CC is applied at once.

### 11.2 Qualification and result

| First candidate | Qualifies | Result (`message`) |
|---|---|---|
| `noteOn` | yes | `note` with channel and note; keyboard bindings: channel only |
| `noteOff`, realtime, sysEx | no | — |
| `controlChange` n | yes | `cc` with `controller` n |
| `programChange` p | yes | continuous source: `programChange` without `program`; binary or gate source: `programChange` with `program` p and `direction` `out` |
| `pitchBend`, `channelPressure` | yes | that type |
| `polyPressure` (`V1`) | yes | `polyPressure` with note |
| CC n (0–31), then CC n+32 on same channel and port within `kLearnSettle` (`V1`) | — | `cc14` with `controller` n |
| CC n+32, then CC n | — | `cc14` with `controller` n |
| CC 99/98 (or 101/100), selection completed, then CC 6 within `kLearnSettle` (`V1`) | — | `nrpn` (`rpn`) with `parameter`; `resolution` 14 if CC 38 follows before the window ends, else 7 |

The channel of the result is written to `message.channel`. Ports (`V1` build only; an `MVP` build never writes port fields): if the project declares more than one logical port, the binding's `inputPort` (directions `in`, `inout`) and `outputPort` (`out`, `inout`) are set to the event's logical port; if the event carries several, the binding's current port is kept when it is one of them, else the first in project order. The result is applied with one `SetBindingCommand` (undoable). It removes `range` if it exceeds the new resolution, `relative` if the type is no longer `cc`, and `range` for event messages; other fields are kept.

### 11.3 Test vectors (normative)

| Id | Rel. | Candidates (ch 1, one port unless stated) | Result |
|---|---|---|---|
| LRN-01 | `MVP` | `B0 4A 40` | `cc`, controller 74, channel 1 |
| LRN-02 | `MVP` | `91 3C 64` | `note`, note 60, channel 2 |
| LRN-03 | `MVP` | `81 3C 00`, `F8`, then `B0 07 10` | `cc` 7 |
| LRN-04 | `V1` | `B0 01 40`, `B0 21 00` 5 ms later | `cc14`, controller 1 |
| LRN-05 | `V1` | `B0 01 40`, nothing for 200 ms | `cc` 1 |
| LRN-06 | `V1` | `B0 63 08 B0 62 05 B0 06 46 B0 26 28` | `nrpn`, parameter 1029, `resolution` 14 |
| LRN-07 | `V1` | `B0 63 08 B0 62 05 B0 06 46`, then nothing | `nrpn` 1029, `resolution` 7 |
| LRN-08 | `MVP` | `C0 05` for a button binding | `programChange`, `program` 5, `direction` `out` |
| LRN-09 | `MVP` | none for 30 s | idle, `learnTimedOut` |
| LRN-10 | `V1`, ports main and synth | `B0 07 10` on synth for an `inout` binding | `cc` 7; `inputPort` and `outputPort` `synth` |

---

## 12. Routing, endpoints and reconnection

### 12.1 Logical ports

A logical port is a named pair of one input and one output endpoint (REQ-CONN-011). A binding resolves its ports at compile (DATA_MODEL.md §5.1). `application` builds the `PortMap` from `DeviceSettings` (`projects.<id>.ports`, else `defaultEndpoints` for a port without a mapping) and calls `Router::applyPortMap`. The engine and `Router` support any number of logical ports and open endpoints from `MVP`; the `MVP` user interface exposes one logical port (REQ-CONN-013, REQ-CONN-014 are `V1`). Transport facts per platform are in PLATFORM_SUPPORT.md §3; this section is transport-independent.

### 12.2 Endpoints

- An endpoint mapped to several logical ports is opened once. Its `InputPipeline` tags each event with the set of logical ports (a 16-bit mask; at most 16 ports) and the endpoint index.
- `Router` allocates the `InputPipeline` (decoder buffers, assembler states, producer slot) on main before it calls `MidiReceiver::open`; the input thread never allocates.
- **Own virtual ports** (`MVP`, REQ-CONN-006): at start-up `application` asks `VirtualEndpointHost` for one source and one destination, both named `MidiSurface`. They are listed with `ownVirtual = true`: the destination is offered as an input choice, the source as an output choice. The app never opens its own source as an input or its own destination as an output (no self-loop). If creation fails (iOS without the audio background mode, PLATFORM_SUPPORT.md §3.1), the port is listed as unavailable and a `UserNotice` explains it.

- **Host endpoint (AUv3 plug-in, fast track).** In the plug-in there are no system endpoints (`EndpointDirectory::list()` is empty). The Router opens its own virtual ports as usual; `HostMidiBackend` maps the virtual source to the host's MIDI out and the virtual destination to the host's MIDI in, and the MIDI monitor names that endpoint "Host". Port selections stay empty and the plug-in UI hides them; routing is done in the host (AUM). An outgoing message is queued for the next render block (offset 0, at most one block of added latency; 128 packets per block, 16 bytes per packet; a longer or overflowing message gives `failed`, and a host that has not pulled for 100 ms makes `send` fail, so a stopped host never plays stale notes later).

### 12.3 Status and reconnection

`PortStatus` per logical port and direction: `Unmapped` (no endpoint chosen), `Connected`, `Missing` (mapped endpoint not listed), `Failed` (listed, open returned an error).

`Router::reconcile()` runs on main on every `EndpointListener::endpointsChanged()` and on `Router::refresh()`:

1. List endpoints. Close handles whose endpoint is gone (no callback after `close` returns); those directions become `Missing`.
2. For each `Missing` or `Failed` direction, match the stored `EndpointRef`: first an endpoint of that direction with equal `identifier`; else exactly one endpoint with an equal `name` (case-sensitive). Two or more name matches: stay `Missing` and let the user choose (REQ-CONN-017).
3. Open the match → `Connected` or `Failed`. A name match updates the stored identifier in `DeviceSettings` (saved through `SettingsStore` on the io-worker).
4. Emit `Router::statusChanged`; on every transition to `Connected` the engine resets `lastRaw`, note states and relative accumulators of bindings on that port (§9.2), so the first gesture afterwards always sends.

Target: sending and receiving resume within 3 s of the endpoint reappearing (REQ-NFR-003, gate G5).

All vectors in this table are `MVP`.

| Id | Stored ref | Listed (same direction) | Result |
|---|---|---|---|
| RT-01 | id 123, "USB MIDI" | id 123 "USB MIDI 2" | open id 123; name not updated |
| RT-02 | id 123, "USB MIDI" | id 456 "USB MIDI" | open id 456; stored id := 456 |
| RT-03 | id 123, "USB MIDI" | id 456 "USB MIDI", id 789 "USB MIDI" | `Missing` (ambiguous) |
| RT-04 | id 123, "USB MIDI" | id 456 "Other" | `Missing` |

### 12.4 Unresolved ports

While a direction is not `Connected`, outgoing events for it are dropped in `RouterSink` (`droppedNoPort`+1, monitor entry with flag "not sent"), nothing is queued, and the connection UI shows the port as disconnected. Inbound simply does not occur.

### 12.5 User connection actions

| Action | Port (application) | Release | Effect on routing |
|---|---|---|---|
| Pair a BLE MIDI device (central) | `BluetoothMidiUi` | `MVP` | Paired device appears through `EndpointDirectory`; user maps it |
| Advertise the app as a BLE MIDI peripheral (iPadOS, iOS) | `BluetoothPeripheral` | `V1` | Connection appears as an endpoint |
| Enable the network session; connect to or disconnect from a peer | `NetworkMidiSession` | `MVP` | The session appears as an endpoint |
| Choose input and output endpoint of a logical port | — (device settings) | `MVP` | `Router::applyPortMap` |
| Reconnect now | — | `MVP` | `Router::refresh()` (G5 fallback) |

### 12.6 All devices (fast track, plug-and-play round)

- **Choice.** Output and Input of a port can be "All devices" instead of one endpoint. It is stored as the endpoint ref `{ "identifier": "*", "name": "All devices" }` (DATA_MODEL.md §9.2); `*` is never a system identifier. An older build reads it as an endpoint that is never listed ("All devices (not connected)").
- **Output.** Every outgoing message goes to every listed destination except the app's own virtual source, which receives every message anyway (§12.2). **Input.** Every listed source except the app's own virtual destination is opened, each with its own `InputPipeline`; their events merge in drain order.
- **Fan-out list.** `Router::reconcile()` (main, on every `endpointsChanged`) opens what newly appeared, closes what is gone and keeps the open handles in a list; `send` walks that list. Nothing is built or allocated per message.
- **Status.** `Connected` while at least one endpoint is open, otherwise `Missing` (shown "Not connected"). The connection epoch increases whenever an output endpoint is added to the list, so the first gesture after a device arrives always sends (§12.3 step 4).
- **Default.** A port without a mapping on this device uses `defaultEndpoints`; a `null` default means All devices. An explicit `null` in a project's mapping still means None. New projects and fresh installs therefore send to and receive from every device.
- **Duplicate paths.** One computer reachable over two paths gets every message twice: for example a Mac connected to the iPad by cable (the iPad appears on the Mac as the USB device "iPad", IDAM) and over the network session at the same time. Choose the one endpoint in that case.

### 12.7 Network session behaviour (Apple, fast track)

- **Auto-connect (client side, iPadOS and iOS).** The platform adapter remembers the last peer the session was connected to (Bonjour service name, host address and port) in the platform's user defaults, not in `settings.json`. When the session is enabled and that peer is not connected it reconnects: at launch, when the app returns to the foreground, when the peer reappears in the Bonjour browse, and when the set of network interfaces changes. If the browse has not found the peer 3 s after a trigger, it connects to the remembered address instead, or by service name when the platform gave no address (iPadOS gives none for a Bonjour connection). Disconnect forgets the peer. On iPadOS the connection ends with the app process, so the launch trigger is what restores it after a relaunch.
- **Dead path.** RTP-MIDI has no liveness signal in `MIDINetworkSession`/`MIDINetworkConnection` (a connection only exposes its host). A connection made over the USB link keeps being listed after the cable is unplugged while nothing flows. The adapter therefore watches the interface set (`NWPathMonitor`); when it changes, every connection is removed and added again through the peer's Bonjour service so it resolves over an interface that exists. A peer is shown connected only while its connection is listed and, where the network driver publishes its peer state (`apple.midirtp.session` `peers[].state`), that state is `running`.
- **Accepting connections (macOS).** A Mac session's "Who may connect" defaults to no one, so a connection the iPad starts is refused until the user allows it. "Allow iPad to connect" (UI_UX_SPEC.md UX-CONN-11) enables the Mac's session and sets its policy to anyone; MidiSurface changes the policy only on that request (C-02).

---

## 13. Lifecycle

Values are sent only by gestures and by preset recall; no lifecycle event re-sends values. RISKS.md §6 question 16 records the owner's decision on adding "send all values" and "panic" actions.

| Event | Pointers and notes | Pending rate-limited values | Values re-sent | Other |
|---|---|---|---|---|
| Project open | none held | — | no | `lastRaw` unknown; values from runtime state |
| Project close | `Engine::cancelAllPointers`; then note off for every `note` binding whose note is on (toggles included; values are kept) | flushed first | no | learn cancelled |
| Edit → Performance | — | — | no | learn cancelled |
| Performance → Edit | `cancelAllPointers` (ARCHITECTURE.md §8f) | flushed | no | |
| Page switch | pointers on controls of the old page cancelled | flushed | no | values and toggle notes persist; hidden controls keep receiving |
| App to background, device sleep | `cancelAllPointers` | flushed | no | handles stay open (ARCHITECTURE.md §8g) |
| Return to foreground | — | — | no | `Router::refresh()`, 3 s target (REQ-NFR-004) |
| Endpoint disappears | note states of bindings on that port set off without sending; trigger pulses end | discarded | — | `Missing` |
| Endpoint reconnects | — | — | no | `lastRaw` reset (§12.3 step 4) |
| Preset recall (`V1`) | — | — | covered channels sent as gestures (`ValueOrigin::preset`, dedup applies) | touched channels are skipped: neither applied nor sent (FB-12). Selecting a scene calls it with that scene, and the sceneMorph crossfader with the mix of two scenes once per frame in which it moved; its own channel is learnable like a fader's and is no part of a scene |

Cancel output per type is §8.2 and §8.3: momentary buttons and pads go to 0, keyboard keys send note off, trigger pulses end. A `note` binding whose source returns to 0 sends note off by §6.1, whatever its `range`.

---

## 14. Monitor

### 14.1 Entry

`diagnostics::MonitorEntry` is fixed-size and trivially copyable:

| Field | Content |
|---|---|
| `time` | `foundation::TimePoint` of receipt (inbound) or of the `send` call (outbound) |
| `direction` | in, out |
| `ports` | logical port mask |
| `endpoint` | endpoint index (name resolved on display) |
| `event` | `MidiEvent` without SysEx view |
| `bytes`, `byteCount` | first `kMonitorInlineBytes` wire bytes; `byteCount` is the full length |
| `flags` | dropped (touch, no port), assembled, truncated |
| `binding`, `generation` | compiled binding index (an integer) of the outgoing binding or the first inbound match, if any, and the generation of the `CompiledSurface` it belongs to (who writes them: ARCHITECTURE.md §5.13). No `model` ids. |

### 14.2 Recording

- One `SpscQueue<MonitorEntry, kMonitorRingCapacity>` per producer slot (each open input endpoint plus main). `record` copies the entry; it never allocates, locks or logs. Overflow drops the newest entry and increments the slot's drop counter (REQ-ARCH-012).
- Every decoded wire message and every assembled event is recorded. Inbound `F8` and `FE` are only counted, not recorded, unless the "show real-time" filter is on (an atomic flag read by the producer).
- The main thread drains all slots at each frame pull, merges them by `time`, and appends to the `MonitorModel` history of `kMonitorHistory` entries (oldest discarded). Paused display does not pause recording.

### 14.3 Filters and format

Filters (combinable): direction, logical port, endpoint, message kind, channel, binding. Default: all except inbound real-time.

| Kind | Type text | Data text example |
|---|---|---|
| noteOn / noteOff | `Note On` / `Note Off` | `C3 (60) vel 100` |
| polyPressure | `Poly Pressure` | `C3 (60) 50` |
| controlChange | `CC` | `7 = 100` |
| controlChange14 | `CC14` | `1/33 = 8197` |
| programChange | `Program` | `5` |
| channelPressure | `Channel Pressure` | `64` |
| pitchBend | `Pitch Bend` | `8192 (+0)` (signed offset from 8192) |
| nrpn / rpn | `NRPN` / `RPN` | `1029 = 9000` (or `1029 +1` for increment) |
| sysEx | `SysEx` | `9 bytes F0 43 10 4C 02 01 00 64 F7` (first `kMonitorInlineBytes`, then `…`) |
| realtime | `Start`, `Continue`, `Stop`, `Clock`, `Active Sensing`, `Reset` | — |

A row shows: seconds since the monitor was opened with three decimals, `IN`/`OUT`, logical port name, endpoint name, channel (`1`–`16` or `–`), type, data, raw hex bytes, and markers for flags. Example: `12.345  OUT  Main  IAC Driver Bus 1  1  CC  7 = 100  B0 07 64`.

---

## 15. Threading and timing contract

### 15.1 Threads

| Work | Thread | Constraints |
|---|---|---|
| Decoder, assemblers, `InboundDispatcher`, `Engine::applyIncoming`, monitor record, learn candidate push | midi-input (one per backend callback source) | No allocation, no blocking lock (only the `SnapshotSlot` spin copy), no logging, no `Scheduler`, `noexcept`; counters instead of errors |
| Gestures, outgoing pipeline, dedup, rate limiter ticks, trigger pulses, learn detector, encode, `MidiSender::send`, monitor drain | main | Synchronous from touch to send (ADR-08) |
| Port open/close, reconcile, virtual port creation | main | `close` returns only when no callback runs |
| Settings save after a name match | io-worker | |
| Outgoing queue drain | sender (only if G3 fails) | SPSC queue of whole `EncodedBytes` |

### 15.2 Lock-free state

`ValueStore` values and touched flags (`std::atomic<double>`, `static_assert(is_always_lock_free)`), dirty bits, `lastRaw` per binding, the learn-armed flag, the "show real-time" flag, all counters, and every `SpscQueue`. The touched-flag check and the inbound write are not one atomic step; the race is repaired on main by the touch-race rewrite of §9.1, not by a lock. A unit test asserts `is_always_lock_free` for each atomic type used.

### 15.3 Constants (normative)

| Constant | Value | Used by |
|---|---|---|
| `kEncodedBytesCapacity` | 514 bytes (512 SysEx data + `F0` + `F7`) | `midi` |
| `kSysExMaxBytes` | 4096 bytes per input endpoint | decoder |
| `kMonitorRingCapacity` | 1024 entries per producer slot | `diagnostics` |
| `kMonitorHistory` | 2000 entries | `MonitorModel` |
| `kMonitorInlineBytes` | 32 bytes | `MonitorEntry` |
| `kUiEventQueueCapacity` | 256 entries per producer slot (note display events, learn candidates) | `control_engine` |
| `kMaxProducerSlots` | 18 (16 input endpoints, own virtual destination, main) | `Router`, `diagnostics` |
| `kSenderQueueCapacity` | 1024 `EncodedBytes` (G3 fallback only) | `application` |
| `kTriggerPulse` | 100 ms | `control_engine` |
| `kLearnSettle` | 200 ms | `mapping` |
| `kLearnTimeout` | 30 s | `mapping` |
| `kReleaseHold` | 250 ms (G7 fallback only, §9.3) | `control_engine` |

The rules of §9 are provisional until gate G7 (ADR-14). Overflow of any queue drops the newest item and counts it.

### 15.4 Latency budget (gate G3)

REQ-NFR-002: 99 % of outgoing messages reach the OS MIDI API less than 4 ms after the touch event is delivered, under REQ-NFR-001 load. `OutgoingMidi.cause` carries the touch timestamp to the send call for measurement (TESTING.md).

| Segment | Budget (p99) |
|---|---|
| JUCE touch delivery → `Engine::pointer` | 0.5 ms |
| Behaviour, `ValueStore`, pipeline for all bindings of the channel (≤ 8 bindings) | 0.5 ms |
| Encode and `MidiSender::send` for each message | 0.25 ms per message |
| Reserve for main-thread contention (frame pull, painting) | the rest of 4 ms |

Frame pull work that runs on main (monitor drain, ticks) must not hold the main thread for more than 2 ms per frame, so a touch is never queued behind it for longer. If G3 fails, sends move to the sender thread (ADR-08); this section's ordering rules stay.

---

## 16. MIDI 2.0 path — `FUT`

MIDI 2.0 is not implemented (REQ-MIDI-015). The design does not prevent it:

| Aspect | Today | With MIDI 2.0 |
|---|---|---|
| Event model | `MidiEvent` carries `bits` and a 32-bit `value`; `index` is 16-bit | 16- and 32-bit values use the same fields (`bits` 16 or 32). A `group` field (0–15) and per-note controller kinds are added; `MessageKind` is extended (a reviewed change, ARCHITECTURE.md §12.2) |
| Value pipeline | normalised `double` `v`; range and rounding per resolution | Unchanged; a 32-bit range rounds the same way. DATA_MODEL.md needs wider `range` values and new message types (schema version bump) |
| Codec | `Midi1Codec` implements `MidiCodec` | `UmpCodec` implements `MidiCodec`: events ↔ 32-bit UMP words; registered beside `Midi1Codec`, chosen per endpoint by negotiated protocol |
| Assemblers | needed for 14-bit CC and NRPN/RPN on MIDI 1.0 | not needed for MIDI 2.0 streams (registered and assignable controllers are single packets); kept for MIDI 1.0 endpoints |
| Adapters | bytes, JUCE `MidiInput`/`MidiOutput` over a `MIDI_1_0` UMP session | `midi_juce` opens the JUCE 9 UMP session with the MIDI 2.0 protocol and passes words; `MidiSender`/`MidiReceiver` gain word-span operations (new port methods or ports, with contract suites) |
| Unchanged | — | `mapping`, `control_engine` rules (§6–§11), `ValueStore`, feedback, dedup, rate limiting, learn state machine, routing and reconnection, monitor fields except formatting |

---

## 17. Conformance checklist

| # | Item | Proof |
|---|---|---|
| 1 | `MidiEvent` factories reject every invariant violation of §3 | unit, §3 table |
| 2 | Encoder produces ENC-01 to ENC-32 byte for byte, never with running status | §4.3–§4.12 |
| 3 | Decoder handles running status, real-time anywhere, SysEx abort and overflow, orphan data, split input | DEC-01 to DEC-17 (DEC-03, DEC-04 removed) |
| 4 | 14-bit assembly only for declared pairs; lone MSB emitted with `lsbPending` | ASM-01 to ASM-06 |
| 5 | NRPN/RPN state machine with interleaving, increments, null and recovery | ASM-07 to ASM-16 |
| 6 | Value pipeline rounding, reversed ranges, inverse and round-trip property | VAL-01 to VAL-24 (VAL-08 to VAL-11 and VAL-18 removed), §6.2 property test |
| 7 | Relative encodings and accumulator | REL-01 to REL-08 |
| 8 | Button, pad and keyboard behaviours; trigger pulse | CTL-01 to CTL-11 |
| 9 | Feedback rules 1–9, touch priority for multi-channel controls, touch-race rewrite in `pullFrame`, no forwarding | FB-01 to FB-12 |
| 10 | Dedup always on; `lastRaw` updated by inbound and reset on connect | §10.1, §12.3, FB-08 |
| 11 | Rate limiter never delays the first message after idle; latest wins; no `maxRate` on note bindings | RL-01 to RL-06 |
| 12 | Multi-message sequences are one `send` call | §10.3, ENC-11, ENC-24 |
| 13 | Learn state machine, qualification, port selection | LRN-01 to LRN-10 |
| 14 | Reconnect matching by identifier, then unique name; status transitions | RT-01 to RT-04, §12.3 |
| 15 | Unresolved port drops without queueing; own virtual ports never self-loop | §12.2, §12.4 |
| 16 | Lifecycle releases notes and flushes pending values as §13 states | §13 scenario tests in `application` |
| 17 | Monitor never allocates or blocks on input; overflow counted; real-time hidden by default | §14.2, stress test under ThreadSanitizer |
| 18 | Every atomic is lock-free; no allocation on the input path | §15.2, ASan/TSan suites (REQ-QUAL-010) |
| 19 | Constants equal §15.3 | unit test per module |
| 20 | G3 latency and G7 feedback measured on devices | §15.4, §9.4, TESTING.md |
