Load("scripts/stratagus.lua")
SetTitleScreens({})

DefineAi("test-fog", "*", "test-fog", function() end)

CustomStartup = function()
  InitGameSettings()
  wc2.preferences.ShowTips = false
  wc2.preferences.PauseOnLeave = false
  SetMusicEnabled(false)
  StopMusic()
  SetEffectsEnabled(false)
  GameSettings.Presets[0].Type = PlayerPerson
  GameSettings.Presets[1].Type = PlayerComputer
  GameSettings.Presets[1].AIScript = "test-fog"
  GameSettings.GameType = SettingsGameTypeMapDefault
  Objectives = DefaultObjectives
  Preference.AutosaveMinutes = 1
  local start = GameStarting
  GameStarting = function()
    start()
    local loaded = GameCycle == 1800
    AddTrigger(function() return GameCycle == 1600 end, function()
      MoveUnit(2, {28, 30})
      assert(CreateUnit("unit-pig-farm", 1, {26, 31}) == 4)
      return false
    end)
    AddTrigger(function() return GameCycle == 1830 end, function()
      MoveUnit(2, {10, 10})
      return false
    end)
    AddTrigger(function() return GameCycle == 1850 end, function()
      assert(SaveGame(loaded and "reload.sav" or "live.sav") == 0)
      if loaded then Exit(0) else StopGame(GameNoResult) end
      return false
    end)
    FastForwardCycle = 1860
  end
  InitGameVariables()
  StartMap(os.getenv("STRATAGUS_TEST_MAP"), true)
  InitGameSettings()
  InitGameVariables()
  StartSavedGame("~save/autosave.sav.gz")
  error("Failed to resume the fog test")
end
