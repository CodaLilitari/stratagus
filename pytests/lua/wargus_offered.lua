Load("scripts/stratagus.lua")
SetTitleScreens({})

DefineAi("test-offered", "*", "test-offered", function() end)

CustomStartup = function()
  InitGameSettings()
  wc2.preferences.ShowTips = false
  wc2.preferences.PauseOnLeave = false
  SetMusicEnabled(false)
  StopMusic()
  SetEffectsEnabled(false)
  GameSettings.Presets[0].Type = PlayerPerson
  GameSettings.Presets[1].Type = PlayerComputer
  GameSettings.Presets[1].AIScript = "test-offered"
  GameSettings.GameType = SettingsGameTypeMapDefault
  Objectives = DefaultObjectives
  Preference.AutosaveMinutes = 1
  local start = GameStarting
  GameStarting = function()
    start()
    local loaded = GameCycle == 1800
    -- Let the player's unit auto-attack, then add a second attacker just before
    -- the autosave, while the unit is still busy with the first enemy.
    local defender
    AddTrigger(function() return GameCycle == 1785 end, function()
      defender = CreateUnit("unit-footman", 0, {12, 15})
      CreateUnit("unit-grunt", 1, {13, 15})
      return false
    end)
    local attacker
    AddTrigger(function() return GameCycle == 1796 end, function()
      attacker = CreateUnit("unit-grunt", 1, {12, 18})
      return false
    end)
    AddTrigger(function() return GameCycle == 1799 end, function()
      DamageUnit(attacker, defender, 1)
      return false
    end)
    AddTrigger(function() return GameCycle == 1801 end, function()
      assert(SaveGame(loaded and "reload.sav" or "live.sav") == 0)
      return false
    end)
    -- Removing the defender should release its reference to the attacker.
    AddTrigger(function() return GameCycle == 1804 end, function()
      for _, unit in ipairs(GetUnits(0)) do
        if GetUnitVariable(unit, "Ident") == "unit-footman" then
          DamageUnit(-1, unit, 999)
        end
      end
      return false
    end)
    AddTrigger(function() return GameCycle == 1850 end, function()
      assert(SaveGame(loaded and "reload-later.sav" or "live-later.sav") == 0)
      if loaded then Exit(0) else StopGame(GameNoResult) end
      return false
    end)
    FastForwardCycle = 1860
  end
  InitGameVariables()
  StartMap(os.getenv("STRATAGUS_TEST_MAP"), true)
  InitGameSettings()
  InitGameVariables()
  StartSavedGame("~save/autosave.sav.gz")
  error("Failed to resume the pending target test")
end
