// SPDX-License-Identifier: GPL-2.0-only

#include <doctest.h>

#include "stratagus.h"
#include "fow.h"
#include "map.h"
#include "player.h"
#include "ui.h"
#include "unit_manager.h"
#include "video.h"

#include <utility>

namespace {

// The two solid frames stand in for trees (1) and cleared ground (0).
// Read the actual rendered minimap, with the fog tint disabled so we can
// also check the terrain stored underneath it.
struct MinimapFixture
{
	CUnitManager units;
	CUnitManager *oldManager = std::exchange(UnitManager, &units);
	CPlayer *oldPlayer = std::exchange(ThisPlayer, &Players[0]);
	static constexpr int side = 32;
	PixelSize oldSize = std::exchange(PixelTileSize, PixelSize{32, 32});
	bool oldReveal = std::exchange(ReplayRevealMap, false);
	std::unique_ptr<CFogOfWar> oldFog = std::exchange(FogOfWar, std::make_unique<CFogOfWar>());
	CMinimap oldMinimap = std::exchange(UI.Minimap, CMinimap{});
	const Vec2i pos{11, 7};

	MinimapFixture()
	{
		ThisPlayer->Index = 0;
		Map.Info.MapWidth = Map.Info.MapHeight = side;
		Map.Create();
		Map.NoFogOfWar = false;
		FogOfWar->Init();
		Map.TileGraphic = std::make_shared<CGraphic>();
		auto *sheet = SDL_CreateSurface(64, 32, SDL_PIXELFORMAT_XRGB8888);
		REQUIRE(sheet != nullptr);
		Map.TileGraphic->setSurface(sheet);
		SDL_Rect tree{32, 0, 32, 32};
		REQUIRE(SDL_FillSurfaceRect(sheet, nullptr, SDL_MapSurfaceRGB(sheet, 200, 20, 0)));
		REQUIRE(SDL_FillSurfaceRect(sheet, &tree, SDL_MapSurfaceRGB(sheet, 0, 200, 0)));
		auto &field = *Map.Field(pos);
		field.setGraphicTile(1);
		field.playerInfo.SeenTile = 1;
		field.setFlag(MapFieldForest | MapFieldUnpassable);
		UI.Minimap.W = UI.Minimap.H = 2 * side;
		UI.Minimap.WithTerrain = true;
		UI.Minimap.SetFogOpacityLevels(0, 0, 0);
		UI.Minimap.Create();
	}

	~MinimapFixture()
	{
		UI.Minimap.Destroy();
		UI.Minimap = oldMinimap;
		FogOfWar->Clean();
		FogOfWar = std::move(oldFog);
		Map.TileGraphic.reset();
		Map.Fields.clear();
		Map.Info.MapWidth = Map.Info.MapHeight = 0;
		ReplayRevealMap = oldReveal;
		PixelTileSize = oldSize;
		UnitManager = oldManager;
		ThisPlayer = oldPlayer;
	}

	void expectForest(bool forest) const
	{
		UI.Minimap.Update();
		for (int y = 2 * pos.y; y < 2 * pos.y + 2; ++y) {
			for (int x = 2 * pos.x; x < 2 * pos.x + 2; ++x) {
				Uint8 red, green, blue;
				REQUIRE(SDL_ReadSurfacePixel(MinimapSurface, x, y, &red, &green, &blue, nullptr));
				CHECK((green > red) == forest);
			}
		}
	}
};

} // namespace

TEST_CASE("Minimap follows the last terrain seen at a felled tree")
{
	MinimapFixture fixture;
	auto &field = *Map.Field(fixture.pos);
	fixture.expectForest(true);

	SUBCASE("felled in sight") {
		MapMarkTileSight(*ThisPlayer, Map.getIndex(fixture.pos));
		Map.ClearTile(fixture.pos);
		CHECK(field.playerInfo.SeenTile == 0);
		fixture.expectForest(false);
	}
	SUBCASE("felled before first scouting or while out of sight") {
		SUBCASE("explored") { field.playerInfo.Visible[0] = 1; }
		SUBCASE("unexplored") { field.playerInfo.Visible[0] = 0; }
		Map.ClearTile(fixture.pos);
		CHECK(field.getGraphicTile() == 0);
		CHECK(field.playerInfo.SeenTile == 1);
		fixture.expectForest(true);
		MapMarkTileSight(*ThisPlayer, Map.getIndex(fixture.pos));
		CHECK(field.playerInfo.SeenTile == 0);
		fixture.expectForest(false);
	}
	SUBCASE("tile zero is a valid last sighting") {
		field.playerInfo.SeenTile = 0;
		UI.Minimap.UpdateXY(fixture.pos);
		fixture.expectForest(false);
		MapMarkTileSight(*ThisPlayer, Map.getIndex(fixture.pos));
		fixture.expectForest(true);
	}
	SUBCASE("toggling replay reveal switches terrain sources") {
		Map.ClearTile(fixture.pos);
		ReplayRevealMap = true;
		fixture.expectForest(false);
		ReplayRevealMap = false;
		fixture.expectForest(true);
	}
	SUBCASE("rebuilding the minimap keeps fogged terrain private") {
		field.playerInfo.Visible[0] = 1;
		Map.ClearTile(fixture.pos);
		UI.Minimap.Destroy();
		UI.Minimap.Create();
		fixture.expectForest(true);
	}
}
