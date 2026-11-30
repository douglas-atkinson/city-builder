#include <gtest/gtest.h>

#include <fstream>

#include "map.h"
#include "test_helpers.h"

static const std::vector<TileType> transportWhitelist = {
	TileType::ROAD, TileType::RESIDENTIAL, TileType::COMMERCIAL, TileType::INDUSTRIAL
};

/* --- Isometric projection --- */

TEST(MapProjection, WorldToTileFindsTheTileUnderItsCentre) {
	const TileAtlas atlas = makeAtlas();
	const Map map = makeMap(atlas, 64, 64);
	for (int y = 0; y < map.height; ++y) {
		for (int x = 0; x < map.width; ++x) {
			/* A tile's diamond is centred one tile size right of and half a tile size below
			 * its top-left corner */
			const Vec2f corner = map.tileToWorld(x, y);
			const Vec2i tile = map.worldToTile(Vec2f{ corner.x + map.tileSize, corner.y + map.tileSize * 0.5f });
			ASSERT_EQ(tile.x, x) << "tile (" << x << ", " << y << ")";
			ASSERT_EQ(tile.y, y) << "tile (" << x << ", " << y << ")";
		}
	}
}

TEST(MapProjection, TileZeroIsAtTheTopOfTheDiamond) {
	const TileAtlas atlas = makeAtlas();
	const Map map = makeMap(atlas, 64, 64);
	const Vec2f top = map.tileToWorld(0, 0);
	EXPECT_FLOAT_EQ(top.x, 64.0f * 8);   // centred horizontally
	EXPECT_FLOAT_EQ(top.y, 0.0f);
	EXPECT_FLOAT_EQ(map.tileToWorld(63, 63).y, 63.0f * 8);   // bottom corner
}

/* --- Selection --- */

TEST(MapSelect, SelectsTheRectangleInEitherOrderAndMarksBlacklistedTilesInvalid) {
	const TileAtlas atlas = makeAtlas();
	Map map = makeMap(atlas, 8, 8);
	setTile(map, atlas, 2, 2, TileType::WATER);

	map.select(Vec2i{ 5, 5 }, Vec2i{ 1, 1 }, { TileType::WATER });   // corners given backwards

	EXPECT_EQ(map.numSelected, 24);                  // 5 x 5 tiles, minus the water
	EXPECT_EQ(map.selected[2 * 8 + 2], 2);           // water: invalid
	EXPECT_EQ(map.selected[1 * 8 + 1], 1);           // corners selected
	EXPECT_EQ(map.selected[5 * 8 + 5], 1);
	EXPECT_EQ(map.selected[0 * 8 + 0], 0);           // outside: not selected
	EXPECT_EQ(map.selected[6 * 8 + 6], 0);
}

TEST(MapSelect, ClampsCoordinatesOffTheMap) {
	const TileAtlas atlas = makeAtlas();
	Map map = makeMap(atlas, 8, 8);
	map.select(Vec2i{ -3, -3 }, Vec2i{ 100, 100 }, {});
	EXPECT_EQ(map.numSelected, 64);
}

TEST(MapSelect, ClearSelectedDeselectsEverything) {
	const TileAtlas atlas = makeAtlas();
	Map map = makeMap(atlas, 8, 8);
	map.select(Vec2i{ 0, 0 }, Vec2i{ 7, 7 }, {});
	map.clearSelected();
	EXPECT_EQ(map.numSelected, 0);
	for (const char state : map.selected) EXPECT_EQ(state, 0);
}

/* --- Connected regions --- */

TEST(MapRegions, LabelsSeparateGroupsInTheOrderTheyAreFound) {
	const TileAtlas atlas = makeAtlas();
	Map map = makeMap(atlas, 7, 3);
	/* Row 1: three roads, a gap, three roads. A house above the first group joins it. */
	for (int x : { 0, 1, 2, 4, 5, 6 }) setTile(map, atlas, x, 1, TileType::ROAD);
	setTile(map, atlas, 1, 0, TileType::RESIDENTIAL);
	tileAt(map, 3, 2).region = 99;   // stale label: must be reset

	map.findConnectedRegions(transportWhitelist);

	EXPECT_EQ(tileAt(map, 1, 0).region, 1);      // met first (row 0)
	for (int x : { 0, 1, 2 }) EXPECT_EQ(tileAt(map, x, 1).region, 1);
	for (int x : { 4, 5, 6 }) EXPECT_EQ(tileAt(map, x, 1).region, 2);
	EXPECT_EQ(tileAt(map, 3, 1).region, 0);      // grass: in no region
	EXPECT_EQ(tileAt(map, 3, 2).region, 0);
	EXPECT_EQ(map.numRegions, 3);                // labels 1 and 2 used
}

TEST(MapRegions, HandlesAVeryLargeConnectedArea) {
	/* The old recursive search ran out of stack on this */
	const TileAtlas atlas = makeAtlas();
	Map map = makeMap(atlas, 512, 512, TileType::ROAD);
	map.findConnectedRegions(transportWhitelist);
	EXPECT_EQ(map.numRegions, 2);
	EXPECT_EQ(tileAt(map, 0, 0).region, 1);
	EXPECT_EQ(tileAt(map, 511, 511).region, 1);
}

/* --- Road directions --- */

TEST(MapRoads, VariantsFollowTheNeighbouringRoads) {
	const TileAtlas atlas = makeAtlas();
	Map map = makeMap(atlas, 7, 7);
	/* A plus: centre (2, 2) with arms left, right, up, and down */
	for (auto [x, y] : { std::pair{ 2, 2 }, { 1, 2 }, { 3, 2 }, { 2, 1 }, { 2, 3 } })
		setTile(map, atlas, x, y, TileType::ROAD);
	/* An isolated road keeps its variant */
	setTile(map, atlas, 6, 6, TileType::ROAD);
	tileAt(map, 6, 6).tileVariant = 5;

	map.updateDirection(TileType::ROAD);

	EXPECT_EQ(tileAt(map, 2, 2).tileVariant, 2);   // crossroads
	EXPECT_EQ(tileAt(map, 1, 2).tileVariant, 0);   // only a right neighbour: straight along x
	EXPECT_EQ(tileAt(map, 3, 2).tileVariant, 0);
	EXPECT_EQ(tileAt(map, 2, 1).tileVariant, 1);   // only a down neighbour: straight along y
	EXPECT_EQ(tileAt(map, 2, 3).tileVariant, 1);
	EXPECT_EQ(tileAt(map, 6, 6).tileVariant, 5);
}

TEST(MapRoads, CornersAndJunctions) {
	const TileAtlas atlas = makeAtlas();
	Map map = makeMap(atlas, 5, 5);
	/* (1, 1) has neighbours right (2, 1) and down (1, 2): a corner */
	for (auto [x, y] : { std::pair{ 1, 1 }, { 2, 1 }, { 1, 2 } }) setTile(map, atlas, x, y, TileType::ROAD);
	map.updateDirection(TileType::ROAD);
	EXPECT_EQ(tileAt(map, 1, 1).tileVariant, 6);   // right + down

	/* Add a left neighbour (0, 1): a T-junction with no road above */
	setTile(map, atlas, 0, 1, TileType::ROAD);
	map.updateDirection(TileType::ROAD);
	EXPECT_EQ(tileAt(map, 1, 1).tileVariant, 8);   // left + right + down
}

/* --- Loading and saving --- */

class MapFileTest : public TempFolderTest {};

TEST_F(MapFileTest, SaveThenLoadGivesTheSameTiles) {
	const TileAtlas atlas = makeAtlas();
	Map map = makeMap(atlas, 4, 3);
	setTile(map, atlas, 0, 0, TileType::WATER);
	setTile(map, atlas, 1, 0, TileType::ROAD);       tileAt(map, 1, 0).tileVariant = 7;
	setTile(map, atlas, 2, 1, TileType::RESIDENTIAL); tileAt(map, 2, 1).population = 37.25;
	setTile(map, atlas, 3, 2, TileType::INDUSTRIAL);  tileAt(map, 3, 2).storedGoods = 12.5f;
	tileAt(map, 3, 2).region = 4;

	ASSERT_TRUE(map.save("map.dat"));
	EXPECT_EQ(std::filesystem::file_size("map.dat"), 4u * 3u * 24u);   // 24 bytes per tile

	const Map loaded("map.dat", 4, 3, atlas);
	ASSERT_EQ(loaded.tiles.size(), map.tiles.size());
	for (std::size_t i = 0; i < map.tiles.size(); ++i) {
		EXPECT_EQ(loaded.tiles[i].tileType, map.tiles[i].tileType) << "tile " << i;
		EXPECT_EQ(loaded.tiles[i].tileVariant, map.tiles[i].tileVariant) << "tile " << i;
		EXPECT_EQ(loaded.tiles[i].region, map.tiles[i].region) << "tile " << i;
		EXPECT_EQ(loaded.tiles[i].population, map.tiles[i].population) << "tile " << i;
		EXPECT_EQ(loaded.tiles[i].storedGoods, map.tiles[i].storedGoods) << "tile " << i;
		EXPECT_EQ(loaded.tiles[i].cost, map.tiles[i].cost) << "tile " << i;   // copied from the atlas
	}
}

TEST_F(MapFileTest, MissingTilesInAShortFileLoadAsGrass) {
	const TileAtlas atlas = makeAtlas();
	Map map = makeMap(atlas, 2, 1, TileType::FOREST);
	ASSERT_TRUE(map.save("short.dat"));   // 2 tiles of forest...

	const Map loaded("short.dat", 3, 3, atlas);   // ...loaded as a 3 x 3 map
	ASSERT_EQ(loaded.tiles.size(), 9u);
	EXPECT_EQ(loaded.tiles[0].tileType, TileType::FOREST);
	EXPECT_EQ(loaded.tiles[1].tileType, TileType::FOREST);
	for (int i = 2; i < 9; ++i) EXPECT_EQ(loaded.tiles[i].tileType, TileType::GRASS) << "tile " << i;
}

TEST_F(MapFileTest, AnUnknownTileTypeLoadsAsGrass) {
	{
		std::ofstream file("odd.dat", std::ios::binary);
		const int type = 99, variant = 0, region = 0;
		const double population = 0;
		const float goods = 0;
		file.write(reinterpret_cast<const char*>(&type), 4);
		file.write(reinterpret_cast<const char*>(&variant), 4);
		file.write(reinterpret_cast<const char*>(&region), 4);
		file.write(reinterpret_cast<const char*>(&population), 8);
		file.write(reinterpret_cast<const char*>(&goods), 4);
	}
	const Map loaded("odd.dat", 1, 1, makeAtlas());
	ASSERT_EQ(loaded.tiles.size(), 1u);
	EXPECT_EQ(loaded.tiles[0].tileType, TileType::GRASS);
}

TEST_F(MapFileTest, AMissingFileGivesAnEmptyMap) {
	const Map loaded("no_such_file.dat", 64, 64, makeAtlas());
	EXPECT_EQ(loaded.width, 0);
	EXPECT_EQ(loaded.height, 0);
	EXPECT_TRUE(loaded.tiles.empty());
}
