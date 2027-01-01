// SPDX-License-Identifier: GPL-2.0-only

#include <doctest.h>

#include "stratagus.h"

#include "action/action_board.h"
#include "player.h"
#include "script.h"
#include "unit.h"
#include "unittype.h"

#include <memory>

TEST_CASE("The last passenger keeps waiting when another unit takes the final berth")
{
	CPlayer owner;
	CUnitType shipType;
	CUnitType passengerType;
	CUnit ship;
	CUnit passenger;
	shipType.MaxOnBoard = 6;
	shipType.BoolFlag.resize(UnitTypeVar.GetNumberBoolFlag());
	ship.Type = &shipType;
	ship.Player = &owner;
	ship.Refs = 1;
	ship.Removed = false;
	ship.Destroyed = false;
	ship.VisCount[owner.Index] = 1;
	ship.Orders.clear();
	ship.Orders.push_back(COrder::NewActionStill());
	ship.BoardCount = shipType.MaxOnBoard;
	SUBCASE("full ship") {}
	SUBCASE("the remaining space cannot accommodate a larger unit")
	{
		ship.BoardCount = shipType.MaxOnBoard - 1;
		passengerType.BoardSize = 2;
	}
	const int occupied = ship.BoardCount;
	passenger.Type = &passengerType;
	passenger.Player = &owner;
	passenger.Orders.clear();
	passenger.Orders.push_back(COrder::NewActionBoard(ship));

	// Restore the point between checking for a berth and actually entering.
	// 202 is the saved State_EnterTransporter value.
	std::unique_ptr<lua_State, decltype(&lua_close)> l(luaL_newstate(), lua_close);
	REQUIRE(l != nullptr);
	lua_newtable(l.get());
	lua_pushliteral(l.get(), "state");
	lua_rawseti(l.get(), -2, 1);
	lua_pushinteger(l.get(), 202);
	lua_rawseti(l.get(), -2, 2);
	int index = 0;
	COrder &order = *passenger.CurrentOrder();
	REQUIRE(order.ParseSpecificData(l.get(), index, "state", passenger));
	order.Execute(passenger);
	CHECK_FALSE(order.Finished);
	CHECK(order.GetGoal() == &ship);
	CHECK_FALSE(passenger.Boarded);
	CHECK(ship.BoardCount == occupied);
}
