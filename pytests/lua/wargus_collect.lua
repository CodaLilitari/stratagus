Load("scripts/stratagus.lua")
SetTitleScreens({})

DefineAi("test-collect", "*", "test-collect", function()
  if GameCycle < 470 then
    AiSetCollect({0, 100, 0, 0, 0, 0, 0})
  else
    AiSetCollect({0, 50, 50, 0, 0, 0, 0})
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
  GameSettings.Presets[1].AIScript = "test-collect"
  GameSettings.GameType = SettingsGameTypeMapDefault
  Objectives = DefaultObjectives
  local start = GameStarting
  GameStarting = function()
    start()
    -- At the next assignment pass one peon is carrying gold back, three
    -- are in the hall and the fifth is walking to the mine.
    FastForwardCycle = 570
    AddTrigger(function() return GameCycle == 517 end, function()
      assert(SaveGame("miners.sav") == 0)
      return false
    end)
    AddTrigger(function() return GameCycle == 560 end, function()
      assert(SaveGame("workers.sav") == 0)
      Exit(0)
    end)
  end
  InitGameVariables()
  StartMap("maps/test/harvest.smp", true)
  error("AI reassignment test stopped early")
end
