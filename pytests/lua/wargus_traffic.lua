Load("scripts/stratagus.lua")
SetTitleScreens({})

DefineAi("test-traffic", "*", "test-traffic", function()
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
  GameSettings.Presets[1].AIScript = "test-traffic"
  GameSettings.GameType = SettingsGameTypeMapDefault
  Objectives = DefaultObjectives
  Preference.AutosaveMinutes = 1
  local start = GameStarting
  GameStarting = function()
    start()
    if GameCycle == 0 then
      AddTrigger(function() return GameCycle == 1801 end, function()
        StopGame(GameNoResult)
        return false
      end)
    else
      assert(GameCycle == 1800)
      assert(SaveGame("resumed.sav") == 0)
      Exit(0)
    end
    FastForwardCycle = 1810
  end
  InitGameVariables()
  StartMap("maps/test/traffic.smp", true)
  InitGameSettings()
  InitGameVariables()
  StartSavedGame("~save/autosave.sav.gz")
  error("Failed to resume the mining test")
end
