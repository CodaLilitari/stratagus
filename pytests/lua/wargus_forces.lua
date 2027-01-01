Load("scripts/stratagus.lua")
SetTitleScreens({})

DefineAi("test-forces", "*", "test-forces", function()
  if GameCycle >= 1620 and GameCycle < 1650 then
    AiForce(7, {"unit-grunt", 1})
    AiForce(3, {"unit-axethrower", 1})
  elseif GameCycle >= 1740 and GameCycle < 1770 then
    AiAttackWithForce(7)
  elseif GameCycle >= 1800 and GameCycle < 1830 then
    -- A lookup should find the original group instead of allocating a new one.
    AiCheckForce(3)
  elseif GameCycle >= 1830 and GameCycle < 1860 then
    AiReleaseForce(7)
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
  GameSettings.Presets[1].AIScript = "test-forces"
  GameSettings.GameType = SettingsGameTypeMapDefault
  Objectives = DefaultObjectives
  Preference.AutosaveMinutes = 1
  local start = GameStarting
  GameStarting = function()
    start()
    local loaded = GameCycle == 1800
    FastForwardCycle = 1870
    AddTrigger(function() return GameCycle == 1825 end, function()
      assert(SaveGame(loaded and "reloaded.sav" or "deployed.sav") == 0)
      return false
    end)
    AddTrigger(function() return GameCycle == 1855 end, function()
      assert(SaveGame(loaded and "after-release.sav" or "released.sav") == 0)
      if loaded then Exit(0) else StopGame(GameNoResult) end
      return false
    end)
  end
  InitGameVariables()
  StartMap("maps/test/forces.smp", true)
  InitGameSettings()
  InitGameVariables()
  StartSavedGame("~save/autosave.sav.gz")
  error("Failed to resume the AI force test")
end
