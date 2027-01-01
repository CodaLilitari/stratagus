// SPDX-License-Identifier: GPL-2.0-or-later

#include <doctest.h>

#include "stratagus.h"
#include "../../src/ai/ai_local.h"
#include "player.h"
#include "unit.h"
#include "unittype.h"

namespace {
struct ScopedAiState
{
	PlayerAi *previous = AiPlayer;
	std::vector<std::vector<CUnitType *>> equivalents;

	explicit ScopedAiState(PlayerAi &ai)
	{
		AiPlayer = &ai;
		equivalents.swap(AiHelpers.Equiv());
	}

	~ScopedAiState()
	{
		AiHelpers.Equiv().swap(equivalents);
		AiPlayer = previous;
	}
};
} // namespace

TEST_CASE("AI reserves deployed units when recruiting another force")
{
	CPlayer player;
	CUnitType base;
	CUnitType upgraded;
	base.Slot = 0;
	upgraded.Slot = 1;
	CUnit soldier;
	soldier.Refs = 1; // The force holds an additional reference.
	PlayerAi ai;
	ai.Player = &player;
	ScopedAiState scope(ai);
	AiHelpers.Equiv() = {{&upgraded}};

	auto &recruiting = ai.Force[0];
	recruiting.State = AiForceAttackingState::Waiting;
	recruiting.Completed = true;
	auto &request = recruiting.UnitTypes.emplace_back();
	request.Type = &base;
	request.Want = 1;
	std::array<int, UnitTypeMax> queued{};

	SUBCASE("an idle upgrade can fill the request")
	{
		player.UnitTypesAiActiveCount[upgraded.Slot] = 1;
		ai.Force.CheckUnits(queued);
		CHECK(ai.UnitTypeBuilt.empty());
		CHECK(recruiting.Completed);
	}

	SUBCASE("an attack already has the only soldier")
	{
		SUBCASE("base unit") { soldier.Type = &base; }
		SUBCASE("equivalent upgrade") { soldier.Type = &upgraded; }
		SUBCASE("equivalent upgrade with a replacement queued")
		{
			soldier.Type = &upgraded;
			queued[base.Slot] = 1;
		}
		player.UnitTypesAiActiveCount[soldier.Type->Slot] = 1;
		auto &attack = ai.Force[1];
		attack.State = AiForceAttackingState::Attacking;
		attack.Attacking = true;
		attack.Insert(soldier);

		const bool needsReplacement = queued[base.Slot] == 0;
		ai.Force.CheckUnits(queued);
		CHECK(queued[base.Slot] == 0);
		if (needsReplacement) {
			REQUIRE(ai.UnitTypeBuilt.size() == 1);
			CHECK(ai.UnitTypeBuilt.front().Type == &base);
			CHECK(ai.UnitTypeBuilt.front().Want == 1);
			CHECK_FALSE(recruiting.Completed);
		} else {
			CHECK(ai.UnitTypeBuilt.empty());
		}
	}
}
