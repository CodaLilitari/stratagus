Load("scripts/stratagus.lua")
SetTitleScreens({})

DefineAi("test-retry", "*", "test-retry", function()
  if GameCycle >= 1740 and GameCycle < 1770 then
    AiSet("unit-pig-farm", 1)
  end
end)

CustomStartup = function()
  InitGameSettings()
  wc2.preferences.ShowTips = false
  wc2.preferences.PauseOnLeave = false
  SetMusicEnabled(false)
  StopMusic()
  SetEffectsEnabled(false)
  GameSettings.Presets[0].Type = PlayerPerson
  GameSettings.Presets[1].Type = PlayerComputer
  GameSettings.Presets[1].AIScript = "test-retry"
  GameSettings.GameType = SettingsGameTypeMapDefault
  Objectives = DefaultObjectives
  Preference.AutosaveMinutes = 1
  local start = GameStarting
  GameStarting = function()
    start()
    local loaded = GameCycle == 1800
    -- No builder was available for the first request. Give both runs
    -- the same peon while the failed build is still waiting to retry.
    AddTrigger(function() return GameCycle == 1805 end, function()
      CreateUnit("unit-peon", 1, {39, 41})
      return false
    end)
    AddTrigger(function() return GameCycle == 1870 end, function()
      assert(SaveGame(loaded and "reload.sav" or "live.sav") == 0)
      return false
    end)
    AddTrigger(function() return GameCycle == 1960 end, function()
      assert(SaveGame(loaded and "reload-later.sav" or "live-later.sav") == 0)
      if loaded then Exit(0) else StopGame(GameNoResult) end
      return false
    end)
    FastForwardCycle = 1970
  end
  InitGameVariables()
  StartMap(os.getenv("STRATAGUS_TEST_MAP"), true)
  InitGameSettings()
  InitGameVariables()
  StartSavedGame("~save/autosave.sav.gz")
  error("Failed to resume the build retry test")
end
