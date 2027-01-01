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
      CreateUnit("unit-footman", 0, {7, 4})
      CreateUnit("unit-archer", 0, {8, 9})
      CreateUnit("unit-ballista", 0, {10, 12})
      OrderUnit(0, "unit-archer", {8, 9}, {8, 9}, "stand-ground")
      OrderUnit(0, "unit-ballista", {10, 12}, {42, 12}, "attack")
      AddTrigger(function() return GameCycle == 5 end, function()
        assert(SaveGame("orders.sav") == 0)
        StopGame(GameNoResult)
        return false
      end)
      FastForwardCycle = 10
    else
      assert(GameCycle == 5)
      assert(SaveGame("resumed.sav") == 0)
      Exit(0)
    end
  end
  InitGameVariables()
  StartMap("maps/test/order-delay.smp", true)
  InitGameSettings()
  InitGameVariables()
  StartSavedGame("~save/orders.sav.gz")
  error("Order test did not load")
end
