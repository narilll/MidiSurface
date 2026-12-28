-- MidiSurface Reason Mixer.lua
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
  [86] = "Mute 1",
  [87] = "Mute 2",
  [88] = "Mute 3",
  [89] = "Mute 4",
  [90] = "Mute 5",
  [91] = "Mute 6",
  [92] = "Mute 7",
  [93] = "Mute 8",
  [94] = "Solo 1",
  [95] = "Solo 2",
  [96] = "Solo 3",
  [97] = "Solo 4",
  [98] = "Solo 5",
  [99] = "Solo 6",
  [100] = "Solo 7",
  [101] = "Solo 8",
}

function remote_init()
  local items = {
    {name="Level 1", input="value", output="value", min=0, max=127},
    {name="Level 2", input="value", output="value", min=0, max=127},
    {name="Level 3", input="value", output="value", min=0, max=127},
    {name="Level 4", input="value", output="value", min=0, max=127},
    {name="Level 5", input="value", output="value", min=0, max=127},
    {name="Level 6", input="value", output="value", min=0, max=127},
    {name="Level 7", input="value", output="value", min=0, max=127},
    {name="Level 8", input="value", output="value", min=0, max=127},
    {name="Pan 1", input="value", output="value", min=0, max=127},
    {name="Pan 2", input="value", output="value", min=0, max=127},
    {name="Pan 3", input="value", output="value", min=0, max=127},
    {name="Pan 4", input="value", output="value", min=0, max=127},
    {name="Pan 5", input="value", output="value", min=0, max=127},
    {name="Pan 6", input="value", output="value", min=0, max=127},
    {name="Pan 7", input="value", output="value", min=0, max=127},
    {name="Pan 8", input="value", output="value", min=0, max=127},
    {name="FX1 1", input="value", output="value", min=0, max=127},
    {name="FX1 2", input="value", output="value", min=0, max=127},
    {name="FX1 3", input="value", output="value", min=0, max=127},
    {name="FX1 4", input="value", output="value", min=0, max=127},
    {name="FX1 5", input="value", output="value", min=0, max=127},
    {name="FX1 6", input="value", output="value", min=0, max=127},
    {name="FX1 7", input="value", output="value", min=0, max=127},
    {name="FX1 8", input="value", output="value", min=0, max=127},
    {name="FX2 1", input="value", output="value", min=0, max=127},
    {name="FX2 2", input="value", output="value", min=0, max=127},
    {name="FX2 3", input="value", output="value", min=0, max=127},
    {name="FX2 4", input="value", output="value", min=0, max=127},
    {name="FX2 5", input="value", output="value", min=0, max=127},
    {name="FX2 6", input="value", output="value", min=0, max=127},
    {name="FX2 7", input="value", output="value", min=0, max=127},
    {name="FX2 8", input="value", output="value", min=0, max=127},
    {name="Mute 1", input="button", output="value"},
    {name="Mute 2", input="button", output="value"},
    {name="Mute 3", input="button", output="value"},
    {name="Mute 4", input="button", output="value"},
    {name="Mute 5", input="button", output="value"},
    {name="Mute 6", input="button", output="value"},
    {name="Mute 7", input="button", output="value"},
    {name="Mute 8", input="button", output="value"},
    {name="Solo 1", input="button", output="value"},
    {name="Solo 2", input="button", output="value"},
    {name="Solo 3", input="button", output="value"},
    {name="Solo 4", input="button", output="value"},
    {name="Solo 5", input="button", output="value"},
    {name="Solo 6", input="button", output="value"},
    {name="Solo 7", input="button", output="value"},
    {name="Solo 8", input="button", output="value"},
    {name="Bank Prev", input="button", output="value"},
    {name="Bank Next", input="button", output="value"},
    {name="Master", input="value", output="value", min=0, max=127},
    {name="All Mutes Off", input="button", output="value"},
    {name="All Solo Off", input="button", output="value"},
  }
  remote.define_items(items)
  for i, item in ipairs(items) do item_index[item.name] = i end

  local inputs = {
    {pattern="b1 2a xx", name="Level 1"},
    {pattern="b1 2b xx", name="Level 2"},
    {pattern="b1 2c xx", name="Level 3"},
    {pattern="b1 2d xx", name="Level 4"},
    {pattern="b1 2e xx", name="Level 5"},
    {pattern="b1 2f xx", name="Level 6"},
    {pattern="b1 30 xx", name="Level 7"},
    {pattern="b1 31 xx", name="Level 8"},
    {pattern="b1 32 xx", name="Pan 1"},
    {pattern="b1 33 xx", name="Pan 2"},
    {pattern="b1 34 xx", name="Pan 3"},
    {pattern="b1 35 xx", name="Pan 4"},
    {pattern="b1 36 xx", name="Pan 5"},
    {pattern="b1 37 xx", name="Pan 6"},
    {pattern="b1 38 xx", name="Pan 7"},
    {pattern="b1 39 xx", name="Pan 8"},
    {pattern="b1 46 xx", name="FX1 1"},
    {pattern="b1 47 xx", name="FX1 2"},
    {pattern="b1 48 xx", name="FX1 3"},
    {pattern="b1 49 xx", name="FX1 4"},
    {pattern="b1 4a xx", name="FX1 5"},
    {pattern="b1 4b xx", name="FX1 6"},
    {pattern="b1 4c xx", name="FX1 7"},
    {pattern="b1 4d xx", name="FX1 8"},
    {pattern="b1 4e xx", name="FX2 1"},
    {pattern="b1 4f xx", name="FX2 2"},
    {pattern="b1 50 xx", name="FX2 3"},
    {pattern="b1 51 xx", name="FX2 4"},
    {pattern="b1 52 xx", name="FX2 5"},
    {pattern="b1 53 xx", name="FX2 6"},
    {pattern="b1 54 xx", name="FX2 7"},
    {pattern="b1 55 xx", name="FX2 8"},
    {pattern="b1 56 00", name="Mute 1", value="0"},
    {pattern="b1 56 xx", name="Mute 1", value="1"},
    {pattern="b1 57 00", name="Mute 2", value="0"},
    {pattern="b1 57 xx", name="Mute 2", value="1"},
    {pattern="b1 58 00", name="Mute 3", value="0"},
    {pattern="b1 58 xx", name="Mute 3", value="1"},
    {pattern="b1 59 00", name="Mute 4", value="0"},
    {pattern="b1 59 xx", name="Mute 4", value="1"},
    {pattern="b1 5a 00", name="Mute 5", value="0"},
    {pattern="b1 5a xx", name="Mute 5", value="1"},
    {pattern="b1 5b 00", name="Mute 6", value="0"},
    {pattern="b1 5b xx", name="Mute 6", value="1"},
    {pattern="b1 5c 00", name="Mute 7", value="0"},
    {pattern="b1 5c xx", name="Mute 7", value="1"},
    {pattern="b1 5d 00", name="Mute 8", value="0"},
    {pattern="b1 5d xx", name="Mute 8", value="1"},
    {pattern="b1 5e 00", name="Solo 1", value="0"},
    {pattern="b1 5e xx", name="Solo 1", value="1"},
    {pattern="b1 5f 00", name="Solo 2", value="0"},
    {pattern="b1 5f xx", name="Solo 2", value="1"},
    {pattern="b1 60 00", name="Solo 3", value="0"},
    {pattern="b1 60 xx", name="Solo 3", value="1"},
    {pattern="b1 61 00", name="Solo 4", value="0"},
    {pattern="b1 61 xx", name="Solo 4", value="1"},
    {pattern="b1 62 00", name="Solo 5", value="0"},
    {pattern="b1 62 xx", name="Solo 5", value="1"},
    {pattern="b1 63 00", name="Solo 6", value="0"},
    {pattern="b1 63 xx", name="Solo 6", value="1"},
    {pattern="b1 64 00", name="Solo 7", value="0"},
    {pattern="b1 64 xx", name="Solo 7", value="1"},
    {pattern="b1 65 00", name="Solo 8", value="0"},
    {pattern="b1 65 xx", name="Solo 8", value="1"},
    {pattern="b1 66 00", name="Bank Prev", value="0"},
    {pattern="b1 66 xx", name="Bank Prev", value="1"},
    {pattern="b1 67 00", name="Bank Next", value="0"},
    {pattern="b1 67 xx", name="Bank Next", value="1"},
    {pattern="b1 68 xx", name="Master"},
    {pattern="b1 69 00", name="All Mutes Off", value="0"},
    {pattern="b1 69 xx", name="All Mutes Off", value="1"},
    {pattern="b1 6a 00", name="All Solo Off", value="0"},
    {pattern="b1 6a xx", name="All Solo Off", value="1"},
  }
  remote.define_auto_inputs(inputs)

  local outputs = {
    {pattern="b1 2a xx", name="Level 1"},
    {pattern="b1 2b xx", name="Level 2"},
    {pattern="b1 2c xx", name="Level 3"},
    {pattern="b1 2d xx", name="Level 4"},
    {pattern="b1 2e xx", name="Level 5"},
    {pattern="b1 2f xx", name="Level 6"},
    {pattern="b1 30 xx", name="Level 7"},
    {pattern="b1 31 xx", name="Level 8"},
    {pattern="b1 32 xx", name="Pan 1"},
    {pattern="b1 33 xx", name="Pan 2"},
    {pattern="b1 34 xx", name="Pan 3"},
    {pattern="b1 35 xx", name="Pan 4"},
    {pattern="b1 36 xx", name="Pan 5"},
    {pattern="b1 37 xx", name="Pan 6"},
    {pattern="b1 38 xx", name="Pan 7"},
    {pattern="b1 39 xx", name="Pan 8"},
    {pattern="b1 46 xx", name="FX1 1"},
    {pattern="b1 47 xx", name="FX1 2"},
    {pattern="b1 48 xx", name="FX1 3"},
    {pattern="b1 49 xx", name="FX1 4"},
    {pattern="b1 4a xx", name="FX1 5"},
    {pattern="b1 4b xx", name="FX1 6"},
    {pattern="b1 4c xx", name="FX1 7"},
    {pattern="b1 4d xx", name="FX1 8"},
    {pattern="b1 4e xx", name="FX2 1"},
    {pattern="b1 4f xx", name="FX2 2"},
    {pattern="b1 50 xx", name="FX2 3"},
    {pattern="b1 51 xx", name="FX2 4"},
    {pattern="b1 52 xx", name="FX2 5"},
    {pattern="b1 53 xx", name="FX2 6"},
    {pattern="b1 54 xx", name="FX2 7"},
    {pattern="b1 55 xx", name="FX2 8"},
    {pattern="b1 56 xx", name="Mute 1", x="127*value"},
    {pattern="b1 57 xx", name="Mute 2", x="127*value"},
    {pattern="b1 58 xx", name="Mute 3", x="127*value"},
    {pattern="b1 59 xx", name="Mute 4", x="127*value"},
    {pattern="b1 5a xx", name="Mute 5", x="127*value"},
    {pattern="b1 5b xx", name="Mute 6", x="127*value"},
    {pattern="b1 5c xx", name="Mute 7", x="127*value"},
    {pattern="b1 5d xx", name="Mute 8", x="127*value"},
    {pattern="b1 5e xx", name="Solo 1", x="127*value"},
    {pattern="b1 5f xx", name="Solo 2", x="127*value"},
    {pattern="b1 60 xx", name="Solo 3", x="127*value"},
    {pattern="b1 61 xx", name="Solo 4", x="127*value"},
    {pattern="b1 62 xx", name="Solo 5", x="127*value"},
    {pattern="b1 63 xx", name="Solo 6", x="127*value"},
    {pattern="b1 64 xx", name="Solo 7", x="127*value"},
    {pattern="b1 65 xx", name="Solo 8", x="127*value"},
    {pattern="b1 66 xx", name="Bank Prev", x="127*value"},
    {pattern="b1 67 xx", name="Bank Next", x="127*value"},
    {pattern="b1 68 xx", name="Master"},
    {pattern="b1 69 xx", name="All Mutes Off", x="127*value"},
    {pattern="b1 6a xx", name="All Solo Off", x="127*value"},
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
  return false
end
