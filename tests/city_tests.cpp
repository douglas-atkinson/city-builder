#include <gtest/gtest.h>

#include <filesystem>
#include <string>

#include "city.h"
#include "test_helpers.h"

/* Each test writes a small city to a temporary folder and loads it */
class CityTest : public TempFolderTest {
protected:
	TileAtlas atlas = makeAtlas();

	/* Write the city "city" (map + settings) into a folder ("media" = the supplied city) */
	void writeCity(const Map& map, const std::string& settings, const std::string& into = "media") {
		std::filesystem::create_directories(into);
		Map copy = map;
		ASSERT_TRUE(copy.save(into + "/city_map.dat"));
		writeText(into + "/city_cfg.dat",
			"width=" + std::to_string(map.width) + "\nheight=" + std::to_string(map.height) + "\n" + settings);
	}

	/* A city on an all-grass map, with no births or deaths (so numbers are exact) */
	void writeGrassCity(const std::string& settings) {
		writeCity(makeMap(atlas, 8, 8), "birthRate=0\ndeathRate=0\n" + settings);
	}
};

/* --- Loading and saving --- */

TEST_F(CityTest, LoadsTheSettingsAndTheMap) {
	writeGrassCity("funds=1234.5\nday=7\npopulationPool=10\nunknownKey=1\n");
	const City city("city", 8, atlas);
	EXPECT_DOUBLE_EQ(city.funds, 1234.5);
	EXPECT_EQ(city.day, 7);
	EXPECT_DOUBLE_EQ(city.getHomeless(), 10);
	EXPECT_EQ(city.map.width, 8);
	EXPECT_EQ(city.map.tiles.size(), 64u);
}

TEST_F(CityTest, SavesEverySettingInOrder) {
	writeGrassCity("day=17\npopulationPool=777.125\nemploymentPool=12.5\npopulation=1000.0625\n"
		"employable=480.75\nresidentialTax=0.07\ncommercialTax=0.04\nindustrialTax=0.11\n"
		"funds=123456.789\nearnings=-42.5\n");
	City city("city", 8, atlas);
	ASSERT_TRUE(city.save("city"));

	EXPECT_EQ(readText("saves/city_cfg.dat"),
		"width=8\nheight=8\nday=17\npopulationPool=777.125\nemploymentPool=12.5\n"
		"population=1000.0625\nemployable=480.75\nbirthRate=0\ndeathRate=0\n"
		"residentialTax=0.07\ncommercialTax=0.04\nindustrialTax=0.11\n"
		"funds=123456.789\nearnings=-42.5\n");
	EXPECT_EQ(std::filesystem::file_size("saves/city_map.dat"), 64u * 24u);
}

TEST_F(CityTest, LoadsASavedCityInsteadOfTheSuppliedOne) {
	writeGrassCity("funds=10000\n");
	writeCity(makeMap(atlas, 8, 8), "funds=5\n", "saves");
	const City city("city", 8, atlas);
	EXPECT_DOUBLE_EQ(city.funds, 5);
}

TEST_F(CityTest, RefusesToSaveAnEmptyMap) {
	City city("city", 8, atlas);   // no files: the map is empty
	EXPECT_TRUE(city.map.tiles.empty());
	EXPECT_FALSE(city.save("city"));
	EXPECT_FALSE(std::filesystem::exists("saves/city_cfg.dat"));
}

/* --- Placing tiles --- */

/* A row of forest (1, 1), water (2, 1), and grass (3, 1) on a grass map */
class PlacingTest : public CityTest {
protected:
	void SetUp() override {
		CityTest::SetUp();
		Map map = makeMap(atlas, 8, 8);
		setTile(map, atlas, 1, 1, TileType::FOREST);
		setTile(map, atlas, 2, 1, TileType::WATER);
		writeCity(map, "funds=10000\n");
	}
};

TEST_F(PlacingTest, FlattenClearsForestButNotWater) {
	City city("city", 8, atlas);
	city.selectForPlacing(Vec2i{ 1, 1 }, Vec2i{ 3, 1 }, TileType::GRASS);
	EXPECT_EQ(city.map.numSelected, 1);                       // only the forest
	EXPECT_EQ(city.selectionCost(TileType::GRASS), 50);

	EXPECT_TRUE(city.placeOnSelection(TileType::GRASS));
	EXPECT_DOUBLE_EQ(city.funds, 10000 - 50);
	EXPECT_EQ(tileAt(city.map, 1, 1).tileType, TileType::GRASS);
	EXPECT_EQ(tileAt(city.map, 2, 1).tileType, TileType::WATER);
}

TEST_F(PlacingTest, RoadsAndZonesOnlyGoOnGrass) {
	City city("city", 8, atlas);
	city.selectForPlacing(Vec2i{ 1, 1 }, Vec2i{ 3, 1 }, TileType::ROAD);
	EXPECT_EQ(city.map.numSelected, 1);                       // only the grass
	EXPECT_EQ(city.selectionCost(TileType::ROAD), 100);

	EXPECT_TRUE(city.placeOnSelection(TileType::ROAD));
	EXPECT_EQ(tileAt(city.map, 1, 1).tileType, TileType::FOREST);
	EXPECT_EQ(tileAt(city.map, 3, 1).tileType, TileType::ROAD);

	/* A tile can't be placed on its own type */
	city.selectForPlacing(Vec2i{ 3, 1 }, Vec2i{ 3, 1 }, TileType::ROAD);
	EXPECT_EQ(city.map.numSelected, 0);
}

TEST_F(PlacingTest, NothingChangesWithoutEnoughFunds) {
	City city("city", 8, atlas);
	city.funds = 10;
	city.selectForPlacing(Vec2i{ 4, 4 }, Vec2i{ 4, 4 }, TileType::RESIDENTIAL);
	EXPECT_FALSE(city.placeOnSelection(TileType::RESIDENTIAL));   // costs 300
	EXPECT_DOUBLE_EQ(city.funds, 10);
	EXPECT_EQ(tileAt(city.map, 4, 4).tileType, TileType::GRASS);
}

TEST_F(PlacingTest, PlacedRoadsGetDirectionsAndARegion) {
	City city("city", 8, atlas);
	city.selectForPlacing(Vec2i{ 1, 3 }, Vec2i{ 4, 3 }, TileType::ROAD);
	ASSERT_TRUE(city.placeOnSelection(TileType::ROAD));
	for (int x = 1; x <= 4; ++x) {
		EXPECT_EQ(tileAt(city.map, x, 3).tileVariant, 0) << "x " << x;   // straight along x
		EXPECT_EQ(tileAt(city.map, x, 3).region, 1) << "x " << x;
	}
}

TEST_F(CityTest, BulldozingAZoneSendsItsResidentsBackToThePool) {
	writeGrassCity("funds=10000\npopulationPool=0\n");
	City city("city", 8, atlas);
	city.selectForPlacing(Vec2i{ 2, 2 }, Vec2i{ 2, 2 }, TileType::RESIDENTIAL);
	ASSERT_TRUE(city.placeOnSelection(TileType::RESIDENTIAL));
	tileAt(city.map, 2, 2).population = 20;

	city.selectForPlacing(Vec2i{ 2, 2 }, Vec2i{ 2, 2 }, TileType::GRASS);
	ASSERT_TRUE(city.placeOnSelection(TileType::GRASS));
	EXPECT_DOUBLE_EQ(city.getHomeless(), 20);
}

/* --- The simulation --- */

TEST_F(CityTest, ADayPassesEverySecond) {
	writeGrassCity("");
	City city("city", 8, atlas);
	city.update(0.5f);
	EXPECT_EQ(city.day, 0);
	city.update(0.5f);
	EXPECT_EQ(city.day, 1);
}

TEST_F(CityTest, ResidentsMoveIntoAZoneUpToFourADay) {
	writeGrassCity("funds=10000\npopulationPool=10\n");
	City city("city", 8, atlas);
	city.selectForPlacing(Vec2i{ 1, 1 }, Vec2i{ 1, 1 }, TileType::RESIDENTIAL);
	ASSERT_TRUE(city.placeOnSelection(TileType::RESIDENTIAL));

	const double expectedHoused[] = { 4, 8, 10, 10 };
	for (double housed : expectedHoused) {
		city.update(1.0f);
		EXPECT_DOUBLE_EQ(tileAt(city.map, 1, 1).population, housed) << "day " << city.day;
		EXPECT_DOUBLE_EQ(city.getHomeless(), 10 - housed) << "day " << city.day;
		EXPECT_DOUBLE_EQ(city.population, 10) << "day " << city.day;   // housed + homeless
	}
}

TEST_F(CityTest, EarningsArePaidIntoFundsAtTheStartOfEachMonth) {
	writeGrassCity("funds=10000\npopulationPool=10\n");
	City city("city", 8, atlas);
	city.selectForPlacing(Vec2i{ 1, 1 }, Vec2i{ 1, 1 }, TileType::RESIDENTIAL);
	ASSERT_TRUE(city.placeOnSelection(TileType::RESIDENTIAL));   // funds 9700

	for (int day = 1; day <= 29; ++day) city.update(1.0f);
	EXPECT_DOUBLE_EQ(city.funds, 9700);   // nothing paid yet

	/* 10 housed residents x 15 income x 5% residential tax = 7.5 a day */
	EXPECT_DOUBLE_EQ(city.earnings, 7.5);
	city.update(1.0f);                    // day 30: the month's earnings are paid
	EXPECT_EQ(city.day, 30);
	EXPECT_DOUBLE_EQ(city.funds, 9700 + 7.5);
}
