Load("scripts/stratagus.lua")
SetTitleScreens({})

-- Leave the observer in place. An attack also holds a reference to the farm.
DefineUnitType("unit-paladin", {CanAttack = false, RightMouseAction = "move"})
DefineAi("test-sight", "*", "test-sight", function() end)

CustomStartup = function()
  InitGameSettings()
  wc2.preferences.ShowTips = false
  wc2.preferences.PauseOnLeave = false
  SetMusicEnabled(false)
  StopMusic()
  SetEffectsEnabled(false)
  GameSettings.Presets[0].Type = PlayerPerson
  GameSettings.Presets[1].Type = PlayerComputer
  GameSettings.Presets[1].AIScript = "test-sight"
  GameSettings.GameType = SettingsGameTypeMapDefault
  Objectives = DefaultObjectives
  Preference.AutosaveMinutes = 1
  local start = GameStarting
  GameStarting = function()
    start()
    AddTrigger(function() return GameCycle == 1600 end, function()
      assert(SaveGame("before.sav") == 0)
      TransformUnit(2, "unit-paladin")
      return false
    end)
    AddTrigger(function() return GameCycle == 1830 end, function()
      MoveUnit(2, {10, 10})
      return false
    end)
    AddTrigger(function() return GameCycle == 1850 end, function()
      assert(SaveGame("away.sav") == 0)
      StopGame(GameNoResult)
      return false
    end)
    FastForwardCycle = 1860
  end
  InitGameVariables()
  StartMap(os.getenv("STRATAGUS_TEST_MAP"), true)
  Exit(0)
end
