Load("scripts/stratagus.lua")
SetTitleScreens({})

DefineAi("test-wreck", "*", "test-wreck", function() end)

CustomStartup = function()
  InitGameSettings()
  wc2.preferences.ShowTips = false
  wc2.preferences.PauseOnLeave = false
  SetMusicEnabled(false)
  StopMusic()
  SetEffectsEnabled(false)
  GameSettings.Presets[0].Type = PlayerPerson
  GameSettings.Presets[1].Type = PlayerComputer
  GameSettings.Presets[1].AIScript = "test-wreck"
  GameSettings.GameType = SettingsGameTypeMapDefault
  Objectives = DefaultObjectives
  Preference.AutosaveMinutes = 1
  local start = GameStarting
  GameStarting = function()
    start()
    local loaded = GameCycle == 1800
    AddTrigger(function() return GameCycle == 1798 end, function()
      local ship = CreateUnit("unit-human-destroyer", 0, {16, 16})
      local footman = CreateUnit("unit-footman", 0, {16, 30})
      CreateUnit("unit-human-destroyer", 0, {20, 16})
      CreateUnit("unit-footman", 0, {20, 30})
      -- Both dying units still have animations on the map when saved.
      DamageUnit(-1, ship, 999)
      DamageUnit(-1, footman, 999)
      return false
    end)
    AddTrigger(function() return GameCycle == 1801 end, function()
      assert(SaveGame(loaded and "reload.sav" or "live.sav") == 0)
      if loaded then Exit(0) else StopGame(GameNoResult) end
      return false
    end)
    FastForwardCycle = 1810
  end
  InitGameVariables()
  StartMap(os.getenv("STRATAGUS_TEST_MAP"), true)
  InitGameSettings()
  InitGameVariables()
  StartSavedGame("~save/autosave.sav.gz")
  error("Failed to resume during the death animations")
end
