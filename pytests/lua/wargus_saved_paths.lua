Load("scripts/stratagus.lua")
SetTitleScreens({})

CustomStartup = function()
  InitGameSettings()
  wc2.preferences.ShowTips = false
  wc2.preferences.PauseOnLeave = false
  SetMusicEnabled(false)
  StopMusic()
  SetEffectsEnabled(false)
  GameSettings.Presets[0].Type = PlayerPerson
  GameSettings.Presets[1].Type = PlayerComputer
  GameSettings.Presets[1].AIScript = "ai-passive"
  GameSettings.GameType = SettingsGameTypeMapDefault
  Objectives = DefaultObjectives
  local start = GameStarting
  GameStarting = function()
    start()
    if GameCycle == 0 then
      Players[1].AiEnabled = false
      CreateUnit("unit-footman", 0, {7, 12})
      CreateUnit("unit-archer", 0, {7, 24})
      OrderUnit(0, "unit-footman", {7, 12}, {8, 12}, "move")
      OrderUnit(0, "unit-archer", {7, 24}, {49, 24}, "move")
      AddTrigger(function() return GameCycle == 5 end, function()
        assert(SaveGame("walking.sav") == 0)
        StopGame(GameNoResult)
        return false
      end)
      FastForwardCycle = 10
    else
      assert(GameCycle == 5)
      assert(SaveGame("resumed.sav") == 0)
      AddTrigger(function() return GameCycle >= 1800 end, function()
        local count = 0
        for _, id in ipairs(GetUnits(0)) do
          local name = GetUnitVariable(id, "Ident")
          if name == "unit-footman" or name == "unit-archer" then
            assert(GetUnitVariable(id, "PosX") == (name == "unit-footman" and 8 or 49))
            assert(GetUnitVariable(id, "PosY") == (name == "unit-footman" and 12 or 24))
            count = count + 1
          end
        end
        assert(count == 2)
        Exit(0)
      end)
      FastForwardCycle = 1820
    end
  end
  InitGameVariables()
  StartMap("maps/test/walking.smp", true)
  InitGameSettings()
  InitGameVariables()
  StartSavedGame("~save/walking.sav.gz")
  error("Path test did not load")
end
