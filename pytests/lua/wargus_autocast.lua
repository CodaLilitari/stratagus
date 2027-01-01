-- Wargus #166. A tile inside spell range can still be outside the player's sight.
Load("scripts/stratagus.lua")
SetTitleScreens({})

CustomStartup = function()
  InitGameSettings()
  GameSettings.Presets[0].Type = PlayerPerson
  for i = 1, 2 do
    GameSettings.Presets[i].Type = PlayerComputer
    GameSettings.Presets[i].AIScript = "ai-passive"
  end
  GameSettings.GameType = SettingsGameTypeMapDefault
  Objectives = DefaultObjectives

  local start = GameStarting
  local finished = false
  GameStarting = function()
    start()
    -- Keep the ally's scout in place even if its AI would send it exploring.
    Players[1].AiEnabled = false
    Players[2].AiEnabled = false
    SetFogOfWar(true)
    SetDiplomacy(0, "enemy", 1)
    SetDiplomacy(1, "enemy", 0)
    SetDiplomacy(0, "allied", 2)
    SetDiplomacy(2, "allied", 0)
    SetSharedVision(0, false, 2)
    SetSharedVision(2, false, 0)
    DefineAllow("upgrade-death-and-decay", "RAAAAAAAAAAAAAAA")
    DefineUnitType("unit-death-knight", {AutoCastActive = {"spell-death-and-decay"}})

    -- Distance 11, sight 9, spell range 12. Only the allied scout sees the footman.
    local knight = CreateUnit("unit-death-knight", 0, {22, 24})
    SetUnitVariable(knight, "Mana", 240)
    local target = CreateUnit("unit-footman", 1, {33, 24})
    local scout = CreateUnit("unit-zeppelin", 2, {40, 24})
    AddTrigger(function() return GameCycle == 90 end, function()
      assert(GetUnitVariable(scout, "PosX") == 40 and GetUnitVariable(scout, "PosY") == 24)
      assert(GetUnitVariable(target, "PosX") == 33 and GetUnitVariable(target, "PosY") == 24)
      assert(GetUnitVariable(knight, "Mana") >= 240, "autocast spent mana in fog")
      SetSharedVision(0, true, 2)
      SetSharedVision(2, true, 0)
      return false
    end)
    AddTrigger(function() return GameCycle == 150 end, function()
      assert(GetUnitVariable(knight, "Mana") < 240, "autocast ignored shared sight")
      finished = true
      StopGame(GameNoResult)
      return false
    end)
    FastForwardCycle = 180
  end
  StartMap("maps/test/autocast-vision.smp", true)
  assert(finished, "game ended before both checks")
  print("PYTEST_AUTOCAST_VISION_OK")
  Exit(0)
end
