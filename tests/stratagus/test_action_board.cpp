// SPDX-License-Identifier: GPL-2.0-only

#include <doctest.h>

#include "stratagus.h"

#include "action/action_board.h"
#include "unit.h"
#include "unittype.h"

namespace
{
struct BoardingQueue
{
	CUnitType shipType;
	CUnitType passengerType;
	CUnit first;
	CUnit second;
	CUnit passenger;

	BoardingQueue()
	{
		shipType.MaxOnBoard = 6;
		for (CUnit *ship : {&first, &second}) {
			ship->Type = &shipType;
			ship->Refs = 1;
			ship->Removed = false;
			ship->Destroyed = false;
			ship->Orders.clear();
			ship->Orders.push_back(COrder::NewActionStill());
		}
		first.BoardCount = shipType.MaxOnBoard;
		passenger.Type = &passengerType;
		passenger.Orders.clear();
		passenger.Orders.push_back(COrder::NewActionBoard(first));
		// Pause the initial move so this test needs no map or pathfinder.
		passenger.Wait = 1;
	}

	void queueSecond()
	{
		passenger.Orders.push_back(COrder::NewActionBoard(second));
	}

	bool finishesFirst()
	{
		auto &order = *passenger.CurrentOrder();
		order.Execute(passenger);
		return order.Finished;
	}
};
} // namespace

TEST_CASE("Boarding advances to the next transport when the first has no space")
{
	BoardingQueue q;
	q.queueSecond();
	SUBCASE("full") {}
	SUBCASE("one free slot is not enough for a larger unit")
	{
		q.first.BoardCount = 5;
		q.passengerType.BoardSize = 2;
	}
	SUBCASE("first transport was destroyed")
	{
		q.first.Destroyed = true;
	}
	CHECK(q.finishesFirst());
	REQUIRE(q.passenger.Orders.size() == 2);
	CHECK(q.passenger.Orders[1]->GetGoal() == &q.second);
}

TEST_CASE("Boarding keeps the current order without a usable alternative")
{
	BoardingQueue q;
	SUBCASE("only one transport was ordered") {}
	SUBCASE("a different command follows")
	{
		q.passenger.Orders.push_back(COrder::NewActionStill());
	}
	SUBCASE("the first ship still has room")
	{
		q.first.BoardCount = 5;
		q.queueSecond();
	}
	SUBCASE("the next transport was destroyed")
	{
		q.queueSecond();
		q.second.Destroyed = true;
	}
	SUBCASE("the unit is in mid-step")
	{
		q.queueSecond();
		q.passenger.Moving = 1;
	}
	CHECK_FALSE(q.finishesFirst());
}
