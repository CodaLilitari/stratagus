Load("scripts/stratagus.lua")
SetTitleScreens({})

DefineAi("test-fallen", "*", "test-fallen", function()
  AiSetCollect({0, 100, 0, 0, 0, 0, 0})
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
  GameSettings.Presets[1].AIScript = "test-fallen"
  GameSettings.GameType = SettingsGameTypeMapDefault
  Objectives = DefaultObjectives
  Preference.AutosaveMinutes = 1
  local start = GameStarting
  GameStarting = function()
    start()
    AddTrigger(function() return GameCycle == 1801 end, function()
      DamageUnit(-1, 7, 10000)
      return false
    end)
    AddTrigger(function() return GameCycle == 1880 end, function()
      assert(SaveGame("fallen.sav") == 0)
      StopGame(GameNoResult)
      return false
    end)
    FastForwardCycle = 1885
  end
  InitGameVariables()
  StartMap(os.getenv("STRATAGUS_TEST_MAP"), true)
  Exit(0)
end
