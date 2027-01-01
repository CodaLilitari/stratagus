Load("scripts/stratagus.lua")
SetTitleScreens({})

DefineAi("test-progress", "*", "test-progress", function()
  if GameCycle >= 1620 and GameCycle < 1650 then
    AiResearch("upgrade-battle-axe1")
    AiUpgradeTo("unit-stronghold")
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
  GameSettings.Presets[1].AIScript = "test-progress"
  GameSettings.GameType = SettingsGameTypeMapDefault
  Objectives = DefaultObjectives
  Preference.AutosaveMinutes = 1
  local start = GameStarting
  GameStarting = function()
    start()
    if GameCycle == 0 then
      AddTrigger(function() return GameCycle == 1802 end, function()
        assert(SaveGame("continuous.sav") == 0)
        StopGame(GameNoResult)
        return false
      end)
    else
      assert(GameCycle == 1800)
      AddTrigger(function() return GameCycle == 1802 end, function()
        assert(SaveGame("resumed.sav") == 0)
        Exit(0)
      end)
    end
    FastForwardCycle = 1810
  end
  InitGameVariables()
  StartMap("maps/test/progress.smp", true)
  InitGameSettings()
  InitGameVariables()
  StartSavedGame("~save/autosave.sav.gz")
  error("Failed to resume the saved buildings")
end
