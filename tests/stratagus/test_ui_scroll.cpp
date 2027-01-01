// SPDX-License-Identifier: GPL-2.0-only

#include <doctest.h>

#include "stratagus.h"

#include "script.h"
#include "ui.h"

namespace
{
struct ScrollSettings
{
	const bool fastEdge = UI.FastEdgeScroll;
	const int drag = UI.MouseScrollSpeedDefault;
	const int ctrlDrag = UI.MouseScrollSpeedControl;

	ScrollSettings()
	{
		InitLua();
		UserInterfaceCclRegister();
	}

	~ScrollSettings()
	{
		UI.FastEdgeScroll = fastEdge;
		UI.MouseScrollSpeedDefault = drag;
		UI.MouseScrollSpeedControl = ctrlDrag;
		lua_close(Lua);
		Lua = nullptr;
	}
};
} // namespace

TEST_CASE("Lua returns middle mouse drag speeds including zero and reverse")
{
	ScrollSettings settings;
	const char *script = R"(
		SetMouseScrollSpeedDefault(-4)
		SetMouseScrollSpeedControl(0)
		assert(GetMouseScrollSpeedDefault() == -4)
		assert(GetMouseScrollSpeedControl() == 0)
	)";
	const int status = luaL_dostring(Lua, script);
	REQUIRE_MESSAGE(status == 0, (status ? lua_tostring(Lua, -1) : ""));
}

TEST_CASE("Control edge scrolling is independent of drag speed")
{
	ScrollSettings settings;
	const char *script = R"(
		assert(GetFastEdgeScroll() == true)
		SetMouseScrollSpeedControl(15)
		SetFastEdgeScroll(false)
		assert(GetFastEdgeScroll() == false)
		assert(GetMouseScrollSpeedControl() == 15)
		SetMouseScrollSpeedControl(4)
		assert(GetFastEdgeScroll() == false)
		SetFastEdgeScroll(true)
		assert(GetFastEdgeScroll() == true)
	)";
	const int status = luaL_dostring(Lua, script);
	REQUIRE_MESSAGE(status == 0, (status ? lua_tostring(Lua, -1) : ""));
}
