Load("scripts/stratagus.lua")
SetTitleScreens({})

DefineAi("test-camera", "*", "test-camera", function() end)

CustomStartup = function()
  InitGameSettings()
  wc2.preferences.ShowTips = false
  wc2.preferences.PauseOnLeave = false
  SetMusicEnabled(false)
  StopMusic()
  SetEffectsEnabled(false)
  GameSettings.Presets[0].Type = PlayerPerson
  GameSettings.Presets[1].Type = PlayerComputer
  GameSettings.Presets[1].AIScript = "test-camera"
  GameSettings.GameType = SettingsGameTypeMapDefault
  Objectives = DefaultObjectives
  local resume = os.getenv("STRATAGUS_CAMERA_SAVE")
  local start = GameStarting
  GameStarting = function()
    start()
    if resume then
      assert(GameCycle == 15)
      assert(SaveGame("arrival.sav") == 0)
    end
    AddTrigger(function() return GameCycle == 15 end, function()
      CenterMap(35, 37)
      assert(SaveGame("camera.sav") == 0)
      Exit(0)
      return false
    end)
    AddTrigger(function() return GameCycle == 20 end, function()
      assert(resume and SaveGame("continued.sav") == 0)
      Exit(0)
      return false
    end)
    FastForwardCycle = 30
  end
  if resume then
    LoadGame("~save/" .. resume .. ".sav.gz")
  else
    InitGameVariables()
    StartMap(os.getenv("STRATAGUS_TEST_MAP"), true)
  end
  error("Viewport test ended early")
end
