Load("scripts/stratagus.lua")
SetTitleScreens({})

DefineAi("test-sentry", "*", "test-sentry", function() end)

CustomStartup = function()
  InitGameSettings()
  wc2.preferences.ShowTips = false
  wc2.preferences.PauseOnLeave = false
  SetMusicEnabled(false)
  StopMusic()
  SetEffectsEnabled(false)
  GameSettings.Presets[0].Type = PlayerPerson
  GameSettings.Presets[1].Type = PlayerComputer
  GameSettings.Presets[1].AIScript = "test-sentry"
  GameSettings.GameType = SettingsGameTypeMapDefault
  Objectives = DefaultObjectives
  Preference.AutosaveMinutes = 1
  local start = GameStarting
  GameStarting = function()
    start()
    local loaded = GameCycle == 1800
    AddTrigger(function() return GameCycle == 100 end, function()
      OrderUnit(0, "unit-archer", {28, 32}, {28, 32}, "stand-ground")
      return false
    end)
    AddTrigger(function() return GameCycle == 1660 end, function()
      assert(CreateUnit("unit-great-hall", 1, {30, 30}) == 4)
      return false
    end)
    AddTrigger(function() return GameCycle == 2140 end, function()
      assert(SaveGame(loaded and "reload.sav" or "live.sav") == 0)
      if loaded then Exit(0) else StopGame(GameNoResult) end
      return false
    end)
    FastForwardCycle = 2150
  end
  InitGameVariables()
  StartMap(os.getenv("STRATAGUS_TEST_MAP"), true)
  InitGameSettings()
  InitGameVariables()
  StartSavedGame("~save/autosave.sav.gz")
  error("Failed to resume the stationary attack test")
end
