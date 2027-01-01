Load("scripts/stratagus.lua")
SetTitleScreens({})

DefineAi("test-equivalents", "*", "test-equivalents", function()
  if GameCycle >= 1800 and GameCycle < 1830 then
    AiForce(1, {"unit-ogre", 1, "unit-catapult", 1})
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
  GameSettings.Presets[1].AIScript = "test-equivalents"
  GameSettings.GameType = SettingsGameTypeMapDefault
  Objectives = DefaultObjectives
  Preference.AutosaveMinutes = 1
  local start = GameStarting
  GameStarting = function()
    start()
    local loaded = GameCycle == 1800
    FastForwardCycle = 1870
    AddTrigger(function() return GameCycle == 1855 end, function()
      assert(SaveGame(loaded and "reloaded.sav" or "deployed.sav") == 0)
      if loaded then Exit(0) else StopGame(GameNoResult) end
      return false
    end)
  end
  InitGameVariables()
  StartMap(os.getenv("STRATAGUS_TEST_MAP"), true)
  InitGameSettings()
  InitGameVariables()
  StartSavedGame("~save/autosave.sav.gz")
  error("Failed to resume the AI equivalent unit test")
end
