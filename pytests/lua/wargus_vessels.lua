Load("scripts/stratagus.lua")
SetTitleScreens({})

DefineAi("test-vessels", "*", "test-vessels", function() end)

CustomStartup = function()
  InitGameSettings()
  wc2.preferences.ShowTips = false
  wc2.preferences.PauseOnLeave = false
  SetMusicEnabled(false)
  StopMusic()
  SetEffectsEnabled(false)
  GameSettings.Presets[0].Type = PlayerPerson
  GameSettings.Presets[1].Type = PlayerComputer
  GameSettings.Presets[1].AIScript = "test-vessels"
  GameSettings.GameType = SettingsGameTypeMapDefault
  Objectives = DefaultObjectives
  Preference.AutosaveMinutes = 1
  local start = GameStarting
  GameStarting = function()
    start()
    local loaded = GameCycle == 1800
    AddTrigger(function() return GameCycle == 1780 end, function()
      SetPlayerData(0, "Allow", "upgrade-human-ship-cannon1", "R")
      SetPlayerData(1, "Allow", "upgrade-orc-ship-cannon1", "R")
      SetPlayerData(1, "Allow", "upgrade-orc-ship-cannon2", "R")
      return false
    end)
    AddTrigger(function() return GameCycle == 2030 end, function()
      -- New ships inherit player stats. Existing ships also store individual values.
      local stats = {}
      local function checkShip(kind, owner, position)
        local unit = CreateUnit(kind, owner, position)
        table.insert(stats, GetUnitVariable(unit, "Level"))
        table.insert(stats, GetUnitVariable(unit, "PiercingDamage"))
      end
      checkShip("unit-human-destroyer", 0, {20, 15})
      checkShip("unit-human-submarine", 0, {24, 15})
      checkShip("unit-orc-submarine", 1, {24, 40})
      ShipUpgradeStats = table.concat(stats, ",")
      assert(SaveGame(loaded and "reload.sav" or "live.sav") == 0)
      if loaded then Exit(0) else StopGame(GameNoResult) end
      return false
    end)
    FastForwardCycle = 2040
  end
  InitGameVariables()
  StartMap(os.getenv("STRATAGUS_TEST_MAP"), true)
  InitGameSettings()
  InitGameVariables()
  StartSavedGame("~save/autosave.sav.gz")
  error("Failed to resume the naval upgrades test")
end
