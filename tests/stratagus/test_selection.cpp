// SPDX-License-Identifier: GPL-2.0-only

#include <doctest.h>

#include "stratagus.h"
#include "actions.h"
#include "map.h"
#include "player.h"
#include "ui.h"
#include "unit.h"
#include "unit_manager.h"
#include "unittype.h"
#include "video.h"

#include <utility>

namespace {

struct SelectionFixture
{
	CUnitManager manager;
	CUnitManager *oldManager = std::exchange(UnitManager, &manager);
	CPlayer *oldPlayer = std::exchange(ThisPlayer, &Players[0]);
	PixelSize oldSize = std::exchange(PixelTileSize, PixelSize{32, 32});
	unsigned oldLimit = std::exchange(MaxSelectable, 9u);
	CViewport viewport;
	CViewport *oldViewport = std::exchange(UI.SelectedViewport, &viewport);
	CUnitType hallType, workerType;
	CUnit hall, worker;

	SelectionFixture()
	{
		Map.Info.MapWidth = Map.Info.MapHeight = 32;
		Map.Create();
		ThisPlayer->Index = 0;
		makeUnit(hall, hallType, {6, 6}, 4, true);
	}

	void makeUnit(CUnit &unit, CUnitType &type, Vec2i pos, int size, bool building)
	{
		type.TileWidth = type.TileHeight = size;
		type.Width = type.Height = size * 32;
		type.BoxWidth = type.BoxHeight = size * 32 - (building ? 2 : 1);
		type.Sprite = std::make_shared<CPlayerColorGraphic>();
		type.Sprite->Width = type.Width;
		type.Sprite->Height = type.Height;
		type.Building = building;
		type.BoolFlag.resize(UnitTypeVar.GetNumberBoolFlag());
		type.BoolFlag[SELECTABLEBYRECTANGLE_INDEX].value = !building;
		unit.Type = &type;
		unit.Player = ThisPlayer;
		unit.Refs = 1;
		unit.Removed = 0;
		unit.tilePos = pos;
		unit.Offset = Map.getIndex(pos);
		unit.Variable.resize(UnitTypeVar.GetNumberVariable());
		unit.Orders.push_back(COrder::NewActionStill());
		unit.VisCount[0] = 1;
		Map.Insert(unit);
		manager.Add(&unit);
	}

	~SelectionFixture()
	{
		UnSelectAll();
		for (CUnit *unit : manager.GetUnits()) {
			Map.Remove(*unit);
			unit->Removed = 1;
		}
		Map.Fields.clear();
		Map.Info.MapWidth = Map.Info.MapHeight = 0;
		UI.SelectedViewport = oldViewport;
		MaxSelectable = oldLimit;
		PixelTileSize = oldSize;
		ThisPlayer = oldPlayer;
		UnitManager = oldManager;
	}
};

} // namespace

TEST_CASE("A short selection drag can still pick a single building")
{
	SelectionFixture state;
	auto &hall = state.hall;
	const PixelPos center = hall.GetMapPixelPosCenter();

	SUBCASE("two pixels of motion over a town hall") {
		CHECK(SelectUnitsInRectangle(center, center + PixelPos(2, 0)) == 1);
		REQUIRE(Selected.size() == 1);
		CHECK(Selected.front() == &hall);
	}
	SUBCASE("input can precede the building's first draw") {
		state.hallType.Sprite.reset();
		CHECK(UnitOnScreen(center.x, center.y) == nullptr);
		state.hallType.File = "unused.png";
		CHECK(UnitOnScreen(center.x, center.y) == &hall);
		CHECK(!state.hallType.Sprite);
	}
	SUBCASE("a stationary click includes a centered building's one-pixel rim") {
		const auto corner = hall.GetMapPixelPosTopLeft();
		CHECK(UnitOnScreen(center.x, center.y) == &hall);
		CHECK(UnitOnScreen(corner.x, center.y) == &hall);
		CHECK(UnitOnScreen(center.x, corner.y + 127) == &hall);
		CHECK(UnitOnScreen(corner.x - 1, center.y) == nullptr);
		CHECK(UnitOnScreen(center.x, corner.y + 128) == nullptr);
		state.hallType.BoxWidth = 48;
		CHECK(UnitOnScreen(corner.x, center.y) == nullptr);
	}
	SUBCASE("an exact sprite hit takes priority over a building rim") {
		state.makeUnit(state.worker, state.workerType, {10, 6}, 1, false);
		state.worker.IX = -16;
		const PixelPos worker = state.worker.GetMapPixelPosCenter();
		CHECK(UnitOnScreen(worker.x - 1, worker.y) == &state.worker);
	}
	SUBCASE("a teammate's selection is reserved") {
		hall.TeamSelected = 1;
		CHECK(SelectUnitsInRectangle(center, center + PixelPos(2, 1)) == 0);
		CHECK(Selected.empty());
		hall.TeamSelected = 0;
	}
	SUBCASE("the fallback cannot select a building remembered through fog") {
		hall.Player = &Players[1];
		hall.VisCount[0] = 0;
		state.hallType.BoolFlag[VISIBLEUNDERFOG_INDEX].value = true;
		hall.Seen.ByPlayer |= 1;
		CHECK(SelectUnitsInRectangle(center, center + PixelPos(2, 1)) == 0);
		CHECK(Selected.empty());
	}
	SUBCASE("a group selection keeps mobile units first") {
		state.makeUnit(state.worker, state.workerType, {10, 6}, 1, false);
		CHECK(SelectUnitsInRectangle({200, 200}, {345, 300}) == 1);
		REQUIRE(Selected.size() == 1);
		CHECK(Selected.front() == &state.worker);
	}
	SUBCASE("a nonselectable building cannot clear a previous selection") {
		state.makeUnit(state.worker, state.workerType, {10, 6}, 1, false);
		SelectSingleUnit(state.worker);
		state.hallType.BoolFlag[ISNOTSELECTABLE_INDEX].value = true;
		CHECK(SelectUnitsInRectangle(center, center + PixelPos(2, 1)) == 0);
		REQUIRE(Selected.size() == 1);
		CHECK(Selected.front() == &state.worker);
	}
}
