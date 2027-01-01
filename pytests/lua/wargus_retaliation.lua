Load("scripts/stratagus.lua")
SetTitleScreens({})

DefineAi("test-retaliation", "*", "test-retaliation", function() end)

CustomStartup = function()
  InitGameSettings()
  wc2.preferences.ShowTips = false
  wc2.preferences.PauseOnLeave = false
  SetMusicEnabled(false)
  StopMusic()
  SetEffectsEnabled(false)
  GameSettings.Presets[0].Type = PlayerPerson
  GameSettings.Presets[1].Type = PlayerComputer
  GameSettings.Presets[1].AIScript = "test-retaliation"
  GameSettings.GameType = SettingsGameTypeMapDefault
  Objectives = DefaultObjectives
  Preference.AutosaveMinutes = 1
  local start = GameStarting
  GameStarting = function()
    start()
    local loaded = GameCycle == 1800
    -- Damage an idle unit once. Both the hit and the response go through
    -- the engine. Keep the units far enough apart to avoid another hit.
    AddTrigger(function() return GameCycle == 1794 end, function()
      local target = CreateUnit("unit-footman", 0, {12, 15})
      local attacker = CreateUnit("unit-grunt", 1, {16, 15})
      DamageUnit(attacker, target, 1)
      DamageUnit(-1, attacker, 999)
      return false
    end)
    AddTrigger(function() return GameCycle == 1815 end, function()
      assert(SaveGame(loaded and "reload.sav" or "live.sav") == 0)
      return false
    end)
    AddTrigger(function() return GameCycle == 1960 end, function()
      assert(SaveGame(loaded and "reload-later.sav" or "live-later.sav") == 0)
      if loaded then Exit(0) else StopGame(GameNoResult) end
      return false
    end)
    FastForwardCycle = 1970
  end
  InitGameVariables()
  StartMap(os.getenv("STRATAGUS_TEST_MAP"), true)
  InitGameSettings()
  InitGameVariables()
  StartSavedGame("~save/autosave.sav.gz")
  error("Failed to resume the retaliation test")
end
