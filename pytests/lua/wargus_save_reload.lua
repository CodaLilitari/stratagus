-- Exercise the single-player command queue without shipping save files.
local mode = ...
Load("scripts/stratagus.lua")
SetTitleScreens({})

CustomStartup = function()
  local map = "maps/test/(2)pytest-sync-stress.smp"
  local slot = tonumber(mode)
  local expected = slot or 0
  local start = GameStarting
  local reached = false

  GameStarting = function()
    start()
    assert(not IsNetworkGame())
    assert(GetThisPlayer() == expected, "wrong single-player slot")
    assert(GameCycle == (slot and 0 or 60), "wrong starting cycle")
    if slot == 1 then
      -- Give the two simulations different state at the same cycle.
      CreateUnit("unit-grunt", 1, {22, 23})
    end
    AddTrigger(function() return GameCycle == (slot and 60 or 90) end,
      function()
        if slot then
          assert(SaveGame("slot" .. slot .. ".sav") == 0)
        end
        reached = true
        StopGame(GameNoResult)
        return false
      end)
  end

  InitGameSettings()
  if slot then
    for i = 0, 1 do
      GameSettings.Presets[i].Type = i == slot and PlayerPerson or PlayerComputer
      GameSettings.Presets[i].Race = i
      GameSettings.Presets[i].AIScript = "ai-passive"
    end
    GameSettings.GameType = SettingsGameTypeMapDefault
    Objectives = DefaultObjectives
    InitGameVariables()
    StartMap(map, true)
    assert(reached, "game ended before save")
    Exit(0)
    return
  end

  -- Both saves start at cycle 60. A command from the old player's slot
  -- used to pause the new game before it reached cycle 90.
  for i = 0, 1 do
    expected = i
    reached = false
    InitGameVariables()
    StartSavedGame("~save/slot" .. i .. ".sav.gz")
    assert(reached, "restored save ended before cycle 90")
    print("PYTEST_RELOADED_SLOT " .. i .. " 90")
  end
  Exit(0)
end
