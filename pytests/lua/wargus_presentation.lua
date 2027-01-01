Load("scripts/stratagus.lua")
SetTitleScreens({})

DefineAi("test-presentation", "*", "test-presentation", function() end)

CustomStartup = function()
  InitGameSettings()
  wc2.preferences.ShowTips = false
  wc2.preferences.PauseOnLeave = false
  SetMusicEnabled(false)
  StopMusic()
  SetEffectsEnabled(false)
  GameSettings.Presets[0].Type = PlayerPerson
  GameSettings.Presets[1].Type = PlayerComputer
  GameSettings.Presets[1].AIScript = "test-presentation"
  GameSettings.GameType = SettingsGameTypeMapDefault
  Objectives = DefaultObjectives
  Preference.AutosaveMinutes = 1
  local start = GameStarting
  local loading = false
  local stop = 1801
  local presented = false
  function MapPresentationLoaded()
    presented = true
  end
  GameStarting = function()
    start()
    if loading then
      assert(GameCycle == 1800)
      local result = presented and "found.sav" or "missing.sav"
      assert(SaveGame(result) == 0)
      Exit(0)
      return
    end
    assert(presented)
    AddTrigger(function() return GameCycle == stop end, function()
      StopGame(GameNoResult)
      return false
    end)
    FastForwardCycle = 1810
  end
  InitGameVariables()
  StartMap("maps/test/local-presentation.smp", true)
  InitGameSettings()
  InitGameVariables()
  -- Load the first save after a longer map name has occupied the path buffer.
  stop = 30
  StartMap("maps/test/local-presentation-long.smp", true)
  InitGameSettings()
  InitGameVariables()
  loading = true
  presented = false
  StartSavedGame("~save/autosave.sav.gz")
  error("Failed to resume the custom map test")
end
