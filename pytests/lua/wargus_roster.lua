Load("scripts/stratagus.lua")
SetTitleScreens({})
DefineAi("test-roster", "*", "test-roster", function() end)

local function snapshot(phase)
  for _, player in ipairs({0, 1, "any"}) do
    local name = phase .. "-" .. player .. "-" .. table.concat(GetUnits(player), "-")
    assert(SaveGame(name .. ".sav") == 0)
  end
end

CustomStartup = function()
  InitGameSettings()
  wc2.preferences.ShowTips = false
  wc2.preferences.PauseOnLeave = false
  SetMusicEnabled(false)
  StopMusic()
  SetEffectsEnabled(false)
  GameSettings.Presets[0].Type = PlayerPerson
  GameSettings.Presets[1].Type = PlayerComputer
  GameSettings.Presets[1].AIScript = "test-roster"
  GameSettings.GameType = SettingsGameTypeMapDefault
  Objectives = DefaultObjectives
  Preference.AutosaveMinutes = 1
  local start = GameStarting
  GameStarting = function()
    start()
    if GameCycle == 0 then
      AddTrigger(function() return GameCycle == 1730 end, function()
        ChangeUnitsOwner({10, 12}, {10, 12}, 0, 1)
        assert(table.getn(GetUnits(0)) == 3 and table.getn(GetUnits(1)) == 3)
        snapshot("before")
        return false
      end)
      AddTrigger(function() return GameCycle == 1801 end, function()
        StopGame(GameNoResult)
        return false
      end)
    else
      assert(GameCycle == 1800)
      snapshot("after")
      Exit(0)
    end
    FastForwardCycle = 1810
  end
  InitGameVariables()
  StartMap("maps/test/roster.smp", true)
  InitGameSettings()
  InitGameVariables()
  StartSavedGame("~save/autosave.sav.gz")
  error("Failed to resume the ownership test")
end
