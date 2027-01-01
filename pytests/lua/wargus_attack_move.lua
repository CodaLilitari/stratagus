-- Wargus #177. Move through open ground toward a point beyond a cannon tower.
Load("scripts/stratagus.lua")
SetTitleScreens({})

CustomStartup = function()
  local start = GameStarting
  local function approach(x, y, destX, destY)
    InitGameSettings()
    GameSettings.Presets[0].Type = PlayerPerson
    GameSettings.Presets[1].Type = PlayerComputer
    GameSettings.Presets[1].AIScript = "ai-passive"
    GameSettings.GameType = SettingsGameTypeMapDefault
    Objectives = DefaultObjectives
    InitGameVariables()
    local finished = false
    GameStarting = function()
      start()
      Players[1].AiEnabled = false
      SetFogOfWar(true)
      SetDiplomacy(0, "enemy", 1)
      SetDiplomacy(1, "enemy", 0)
      local ballista = CreateUnit("unit-ballista", 0, {x, y})
      local tower = CreateUnit("unit-orc-cannon-tower", 1, {32, 32})
      local hp = GetUnitVariable(ballista, "HitPoints")
      local towerHP = GetUnitVariable(tower, "HitPoints")

      AddTrigger(function() return GameCycle == 1 end, function()
        OrderUnit(0, "unit-ballista", {x, y}, {destX, destY}, "attack")
        return false
      end)
      AddTrigger(function() return GameCycle == 450 end, function()
        -- The tower occupies (32,32) through (33,33). Measure to its nearest tile.
        local bx = GetUnitVariable(ballista, "PosX")
        local by = GetUnitVariable(ballista, "PosY")
        local dx = math.max(0, 32 - bx, bx - 33)
        local dy = math.max(0, 32 - by, by - 33)
        assert(math.floor(math.sqrt(dx * dx + dy * dy)) == 8,
               "ballista missed its firing position")
        assert(GetUnitVariable(ballista, "HitPoints") == hp, "tower returned fire")
        assert(GetUnitVariable(tower, "HitPoints") < towerHP, "ballista did not attack")
        finished = true
        StopGame(GameNoResult)
        return false
      end)
      FastForwardCycle = 480
    end
    StartMap("maps/test/siege-range.smp", true)
    assert(finished, "game ended before the range check")
  end

  approach(20, 32, 36, 32)
  approach(41, 41, 29, 29)
  print("PYTEST_SIEGE_RANGE_OK")
  Exit(0)
end
