-- MidiSurface Reason.lua
-- Reason Remote codec for MidiSurface's built-in "Reason" template (Apache-2.0).
-- All controls: MIDI channel 2 (CC = B1, pitch bend = E1, notes = 91/81).
-- CC table: docs/superpowers/specs/2026-12-28-reason-template-design.md
-- Not verified in Reason yet; see README.md.

local item_index = {}

-- Toggle items: every incoming value becomes a press (1) then a release (0), both sent
-- from one callback (unverified: Looptimus sends 1 and 0 as separate events). If Reason
-- ignores the pair, fall back to value=1 only, as AkaiFireReasonRemoteCodec/Fire.lua:160-175.
-- Reason's state comes back through the auto output as 127/0.
local toggle_cc = {
  [16] = "Rec",
  [17] = "Precount",
  [18] = "Loop",
  [19] = "Click",
  [110] = "Button 1",
  [111] = "Button 2",
  [112] = "Button 3",
  [113] = "Button 4",
  [114] = "Button 5",
  [115] = "Button 6",
  [116] = "Button 7",
  [117] = "Button 8",
}

-- Tempo -/+: delta item mapped to Tempo BPM (-1 / +1 per press).
local TEMPO_DOWN_CC = 21
local TEMPO_UP_CC = 22

function remote_init()
  local items = {
    {name="Play", input="button", output="value"},
    {name="Stop", input="button", output="value"},
    {name="Rec", input="button", output="value"},
    {name="Precount", input="button", output="value"},
    {name="Loop", input="button", output="value"},
    {name="Click", input="button", output="value"},
    {name="Tap", input="button", output="value"},
    {name="Knob 1", input="value", output="value", min=0, max=127},
    {name="Knob 2", input="value", output="value", min=0, max=127},
    {name="Knob 3", input="value", output="value", min=0, max=127},
    {name="Knob 4", input="value", output="value", min=0, max=127},
    {name="Knob 5", input="value", output="value", min=0, max=127},
    {name="Knob 6", input="value", output="value", min=0, max=127},
    {name="Knob 7", input="value", output="value", min=0, max=127},
    {name="Knob 8", input="value", output="value", min=0, max=127},
    {name="Track Prev", input="button", output="value"},
    {name="Track Next", input="button", output="value"},
    {name="Patch Prev", input="button", output="value"},
    {name="Patch Next", input="button", output="value"},
    {name="Page Prev", input="button", output="value"},
    {name="Page Next", input="button", output="value"},
    {name="Undo", input="button", output="value"},
    {name="Redo", input="button", output="value"},
    {name="Bar Prev", input="button", output="value"},
    {name="Bar Next", input="button", output="value"},
    {name="New Dub", input="button", output="value"},
    {name="New Alt", input="button", output="value"},
    {name="Button 1", input="button", output="value"},
    {name="Button 2", input="button", output="value"},
    {name="Button 3", input="button", output="value"},
    {name="Button 4", input="button", output="value"},
    {name="Button 5", input="button", output="value"},
    {name="Button 6", input="button", output="value"},
    {name="Button 7", input="button", output="value"},
    {name="Button 8", input="button", output="value"},
    {name="Keyboard", input="keyboard"},
    {name="Pitch Bend", input="value", min=0, max=16384},
    {name="Mod Wheel", input="value", min=0, max=127},
    {name="Tempo Delta", input="delta"},
  }
  remote.define_items(items)
  for i, item in ipairs(items) do item_index[item.name] = i end

  local inputs = {
    {pattern="b1 0e 00", name="Play", value="0"},
    {pattern="b1 0e xx", name="Play", value="1"},
    {pattern="b1 0f 00", name="Stop", value="0"},
    {pattern="b1 0f xx", name="Stop", value="1"},
    {pattern="b1 10 00", name="Rec", value="0"},
    {pattern="b1 10 xx", name="Rec", value="1"},
    {pattern="b1 11 00", name="Precount", value="0"},
    {pattern="b1 11 xx", name="Precount", value="1"},
    {pattern="b1 12 00", name="Loop", value="0"},
    {pattern="b1 12 xx", name="Loop", value="1"},
    {pattern="b1 13 00", name="Click", value="0"},
    {pattern="b1 13 xx", name="Click", value="1"},
    {pattern="b1 14 00", name="Tap", value="0"},
    {pattern="b1 14 xx", name="Tap", value="1"},
    {pattern="b1 17 xx", name="Knob 1"},
    {pattern="b1 18 xx", name="Knob 2"},
    {pattern="b1 19 xx", name="Knob 3"},
    {pattern="b1 1a xx", name="Knob 4"},
    {pattern="b1 1b xx", name="Knob 5"},
    {pattern="b1 1c xx", name="Knob 6"},
    {pattern="b1 1d xx", name="Knob 7"},
    {pattern="b1 1e xx", name="Knob 8"},
    {pattern="b1 1f 00", name="Track Prev", value="0"},
    {pattern="b1 1f xx", name="Track Prev", value="1"},
    {pattern="b1 20 00", name="Track Next", value="0"},
    {pattern="b1 20 xx", name="Track Next", value="1"},
    {pattern="b1 21 00", name="Patch Prev", value="0"},
    {pattern="b1 21 xx", name="Patch Prev", value="1"},
    {pattern="b1 22 00", name="Patch Next", value="0"},
    {pattern="b1 22 xx", name="Patch Next", value="1"},
    {pattern="b1 23 00", name="Page Prev", value="0"},
    {pattern="b1 23 xx", name="Page Prev", value="1"},
    {pattern="b1 24 00", name="Page Next", value="0"},
    {pattern="b1 24 xx", name="Page Next", value="1"},
    {pattern="b1 25 00", name="Undo", value="0"},
    {pattern="b1 25 xx", name="Undo", value="1"},
    {pattern="b1 26 00", name="Redo", value="0"},
    {pattern="b1 26 xx", name="Redo", value="1"},
    {pattern="b1 27 00", name="Bar Prev", value="0"},
    {pattern="b1 27 xx", name="Bar Prev", value="1"},
    {pattern="b1 28 00", name="Bar Next", value="0"},
    {pattern="b1 28 xx", name="Bar Next", value="1"},
    {pattern="b1 3a 00", name="New Dub", value="0"},
    {pattern="b1 3a xx", name="New Dub", value="1"},
    {pattern="b1 3b 00", name="New Alt", value="0"},
    {pattern="b1 3b xx", name="New Alt", value="1"},
    {pattern="b1 6e 00", name="Button 1", value="0"},
    {pattern="b1 6e xx", name="Button 1", value="1"},
    {pattern="b1 6f 00", name="Button 2", value="0"},
    {pattern="b1 6f xx", name="Button 2", value="1"},
    {pattern="b1 70 00", name="Button 3", value="0"},
    {pattern="b1 70 xx", name="Button 3", value="1"},
    {pattern="b1 71 00", name="Button 4", value="0"},
    {pattern="b1 71 xx", name="Button 4", value="1"},
    {pattern="b1 72 00", name="Button 5", value="0"},
    {pattern="b1 72 xx", name="Button 5", value="1"},
    {pattern="b1 73 00", name="Button 6", value="0"},
    {pattern="b1 73 xx", name="Button 6", value="1"},
    {pattern="b1 74 00", name="Button 7", value="0"},
    {pattern="b1 74 xx", name="Button 7", value="1"},
    {pattern="b1 75 00", name="Button 8", value="0"},
    {pattern="b1 75 xx", name="Button 8", value="1"},
    {pattern="e1 xx yy", name="Pitch Bend", value="y*128 + x"},
    {pattern="b1 01 xx", name="Mod Wheel"},
    {pattern="91 xx 00", name="Keyboard", value="0", note="x", velocity="64"},
    {pattern="<100x>1 yy zz", name="Keyboard"},
  }
  remote.define_auto_inputs(inputs)

  local outputs = {
    {pattern="b1 0e xx", name="Play", x="127*value"},
    {pattern="b1 0f xx", name="Stop", x="127*value"},
    {pattern="b1 10 xx", name="Rec", x="127*value"},
    {pattern="b1 11 xx", name="Precount", x="127*value"},
    {pattern="b1 12 xx", name="Loop", x="127*value"},
    {pattern="b1 13 xx", name="Click", x="127*value"},
    {pattern="b1 14 xx", name="Tap", x="127*value"},
    {pattern="b1 17 xx", name="Knob 1"},
    {pattern="b1 18 xx", name="Knob 2"},
    {pattern="b1 19 xx", name="Knob 3"},
    {pattern="b1 1a xx", name="Knob 4"},
    {pattern="b1 1b xx", name="Knob 5"},
    {pattern="b1 1c xx", name="Knob 6"},
    {pattern="b1 1d xx", name="Knob 7"},
    {pattern="b1 1e xx", name="Knob 8"},
    {pattern="b1 1f xx", name="Track Prev", x="127*value"},
    {pattern="b1 20 xx", name="Track Next", x="127*value"},
    {pattern="b1 21 xx", name="Patch Prev", x="127*value"},
    {pattern="b1 22 xx", name="Patch Next", x="127*value"},
    {pattern="b1 23 xx", name="Page Prev", x="127*value"},
    {pattern="b1 24 xx", name="Page Next", x="127*value"},
    {pattern="b1 25 xx", name="Undo", x="127*value"},
    {pattern="b1 26 xx", name="Redo", x="127*value"},
    {pattern="b1 27 xx", name="Bar Prev", x="127*value"},
    {pattern="b1 28 xx", name="Bar Next", x="127*value"},
    {pattern="b1 3a xx", name="New Dub", x="127*value"},
    {pattern="b1 3b xx", name="New Alt", x="127*value"},
    {pattern="b1 6e xx", name="Button 1", x="127*value"},
    {pattern="b1 6f xx", name="Button 2", x="127*value"},
    {pattern="b1 70 xx", name="Button 3", x="127*value"},
    {pattern="b1 71 xx", name="Button 4", x="127*value"},
    {pattern="b1 72 xx", name="Button 5", x="127*value"},
    {pattern="b1 73 xx", name="Button 6", x="127*value"},
    {pattern="b1 74 xx", name="Button 7", x="127*value"},
    {pattern="b1 75 xx", name="Button 8", x="127*value"},
  }
  remote.define_auto_outputs(outputs)
end

local function pulse(event, name)
  local index = item_index[name]
  remote.handle_input({ time_stamp = event.time_stamp, item = index, value = 1 })
  remote.handle_input({ time_stamp = event.time_stamp, item = index, value = 0 })
end

function remote_process_midi(event)
  local cc = remote.match_midi("b1 xx yy", event)
  if cc == nil then
    return false
  end
  local name = toggle_cc[cc.x]
  if name ~= nil then
    pulse(event, name)
    return true
  end
  if cc.x == TEMPO_DOWN_CC or cc.x == TEMPO_UP_CC then
    if cc.y > 0 then
      local step = 1
      if cc.x == TEMPO_DOWN_CC then
        step = -1
      end
      remote.handle_input({ time_stamp = event.time_stamp, item = item_index["Tempo Delta"], value = step })
    end
    return true
  end
  return false
end
