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

	/* Run the simulation for this many game days (at fast speed: a day per second) */
	static void advanceDays(City& city, int days) {
		city.setSpeed(GameSpeed::FAST);
		for (int i = 0; i < days; ++i) city.update(1.0f);
	}

	/* Settings that switch off births, deaths, and migration, so numbers are exact
	 * (a test can switch any of them back on by setting it again later in its settings) */
	static constexpr const char* noBirthsDeathsOrMigration =
		"birthRate=0\ndeathRate=0\nbaseArrivals=0\njobAttraction=0\nhomelessLeaveRate=0\nunemployedLeaveRate=0\n";

	/* A city on an all-grass map, with no births, deaths, or migration (so numbers are exact) */
	void writeGrassCity(const std::string& settings) {
		writeCity(makeMap(atlas, 8, 8), std::string(noBirthsDeathsOrMigration) + settings);
	}

	/* Place a zone (or road) of this type on one tile; the city must have the funds */
	static void place(City& city, int x, int y, TileType type) {
		city.selectForPlacing(Vec2i{ x, y }, Vec2i{ x, y }, type);
		ASSERT_TRUE(city.placeOnSelection(type));
		city.map.clearSelected();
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
		"funds=123456.789\nresidentialIncome=42.5\ncommercialIncome=7.25\nindustrialIncome=3\nmonthsInDebt=1\n");
	City city("city", 8, atlas);
	ASSERT_TRUE(city.save("city"));

	EXPECT_EQ(readText("saves/city_cfg.dat"),
		"width=8\nheight=8\nday=17\npopulationPool=777.125\nemploymentPool=12.5\n"
		"population=1000.0625\nemployable=480.75\nbirthRate=0\ndeathRate=0\n"
		"baseArrivals=0\njobAttraction=0\nhomelessLeaveRate=0\nunemployedLeaveRate=0\n"
		"residentialTax=0.07\ncommercialTax=0.04\nindustrialTax=0.11\n"
		"funds=123456.789\nresidentialIncome=42.5\ncommercialIncome=7.25\nindustrialIncome=3\nmonthsInDebt=1\n"
		"peakPopulation=1000.0625\n");   // the most people so far: the loaded population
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

/* --- Game time --- */

TEST_F(CityTest, ADayLastsFiveSecondsAtNormalSpeed) {
	writeGrassCity("");
	City city("city", 8, atlas);
	EXPECT_EQ(city.getSpeed(), GameSpeed::NORMAL);
	city.update(2.5f);
	EXPECT_EQ(city.day, 0);
	city.update(2.5f);
	EXPECT_EQ(city.day, 1);
}

TEST_F(CityTest, SlowIsTenSecondsADayAndFastIsOne) {
	writeGrassCity("");
	City city("city", 8, atlas);
	city.setSpeed(GameSpeed::SLOW);
	city.update(5.0f);
	EXPECT_EQ(city.day, 0);
	city.update(5.0f);
	EXPECT_EQ(city.day, 1);

	city.setSpeed(GameSpeed::FAST);
	city.update(1.0f);
	EXPECT_EQ(city.day, 2);
}

TEST_F(CityTest, NothingHappensWhilePaused) {
	writeGrassCity("funds=10000\npopulationPool=10\n");
	City city("city", 8, atlas);
	city.selectForPlacing(Vec2i{ 1, 1 }, Vec2i{ 1, 1 }, TileType::RESIDENTIAL);
	ASSERT_TRUE(city.placeOnSelection(TileType::RESIDENTIAL));

	city.setSpeed(GameSpeed::PAUSED);
	for (int i = 0; i < 100; ++i) city.update(1.0f);
	EXPECT_EQ(city.day, 0);
	EXPECT_DOUBLE_EQ(tileAt(city.map, 1, 1).population, 0);   // nobody moved in
	EXPECT_DOUBLE_EQ(city.getHomeless(), 10);
}

TEST_F(CityTest, ChangingSpeedKeepsTheProgressThroughTheDay) {
	writeGrassCity("");
	City city("city", 8, atlas);
	city.update(2.5f);                     // half a day at normal speed
	city.setSpeed(GameSpeed::PAUSED);
	city.update(10.0f);                    // paused: no progress
	city.setSpeed(GameSpeed::FAST);
	city.update(0.25f);                    // three quarters of the day
	EXPECT_EQ(city.day, 0);
	city.update(0.25f);                    // the rest of the day
	EXPECT_EQ(city.day, 1);
}

TEST_F(CityTest, TheCalendarHasTwelveMonthsOfThirtyDays) {
	writeGrassCity("");
	City city("city", 8, atlas);
	auto expectDate = [&](int day, int dayOfMonth, int month, int year) {
		city.day = day;
		const GameDate date = city.date();
		EXPECT_EQ(date.day, dayOfMonth) << "day " << day;
		EXPECT_EQ(date.month, month) << "day " << day;
		EXPECT_EQ(date.year, year) << "day " << day;
	};
	expectDate(0, 1, 1, 1);        // the first day: 1 Jan, Year 1
	expectDate(29, 30, 1, 1);      // 30 Jan
	expectDate(30, 1, 2, 1);       // 1 Feb
	expectDate(359, 30, 12, 1);    // 30 Dec, Year 1
	expectDate(360, 1, 1, 2);      // 1 Jan, Year 2
	expectDate(400, 11, 2, 2);     // 11 Feb, Year 2
}

/* --- People --- */

TEST_F(CityTest, ResidentsMoveIntoAZoneOneADay) {
	writeGrassCity("funds=10000\npopulationPool=3\n");
	City city("city", 8, atlas);
	city.selectForPlacing(Vec2i{ 1, 1 }, Vec2i{ 1, 1 }, TileType::RESIDENTIAL);
	ASSERT_TRUE(city.placeOnSelection(TileType::RESIDENTIAL));
	place(city, 2, 2, TileType::ROAD);   // zones need a road within 2 tiles

	const double expectedHoused[] = { 1, 2, 3, 3 };
	for (double housed : expectedHoused) {
		advanceDays(city, 1);
		EXPECT_DOUBLE_EQ(tileAt(city.map, 1, 1).population, housed) << "day " << city.day;
		EXPECT_DOUBLE_EQ(city.getHomeless(), 3 - housed) << "day " << city.day;
		EXPECT_DOUBLE_EQ(city.population, 3) << "day " << city.day;   // housed + homeless
	}
}


/* --- Totals when a city loads --- */

TEST_F(CityTest, TotalsAreCountedWhenANewCityLoads) {
	/* Like the supplied city: only a population pool, no population or employment totals */
	writeGrassCity("populationPool=500\n");
	const City city("city", 8, atlas);
	EXPECT_DOUBLE_EQ(city.population, 500);       // right away, before the first day
	EXPECT_DOUBLE_EQ(city.employable, 250);       // half can work...
	EXPECT_DOUBLE_EQ(city.getUnemployed(), 250);  // ...and none of them has a job yet
}

TEST_F(CityTest, TotalsFromASavedCityAreKept) {
	writeGrassCity("populationPool=10\npopulation=7\nemployable=3\nemploymentPool=1\n");
	const City city("city", 8, atlas);
	EXPECT_DOUBLE_EQ(city.population, 7);
	EXPECT_DOUBLE_EQ(city.employable, 3);
	EXPECT_DOUBLE_EQ(city.getUnemployed(), 1);
}

/* --- Demand --- */

TEST_F(CityTest, ANewCityWantsEveryKindOfZone) {
	writeGrassCity("populationPool=500\n");
	const Demand demand = City("city", 8, atlas).getDemand();
	EXPECT_DOUBLE_EQ(demand.residential, 1);   // 500 homeless, no homes
	EXPECT_DOUBLE_EQ(demand.commercial, 1);    // 500 residents, no shops
	EXPECT_DOUBLE_EQ(demand.industrial, 1);    // 250 unemployed, no jobs
}

TEST_F(CityTest, EmptyHomesMakeResidentialDemandNegative) {
	writeGrassCity("funds=10000\n");
	City city("city", 8, atlas);
	place(city, 1, 1, TileType::RESIDENTIAL);
	place(city, 3, 3, TileType::RESIDENTIAL);      // 100 empty homes, nobody to live in them
	place(city, 2, 2, TileType::ROAD);                // a road for both
	const Demand demand = city.getDemand();         // updated straight away, without a day passing
	EXPECT_DOUBLE_EQ(demand.residential, -1);
	EXPECT_DOUBLE_EQ(demand.commercial, 0);
	EXPECT_DOUBLE_EQ(demand.industrial, 0);
}

TEST_F(CityTest, ShopsAndJobsMeetDemand) {
	writeGrassCity("funds=10000\npopulationPool=100\n");
	City city("city", 8, atlas);
	EXPECT_DOUBLE_EQ(city.getDemand().commercial, 0.5);    // 100 residents want 25 shop jobs (of 50 for a full meter)
	EXPECT_DOUBLE_EQ(city.getDemand().industrial, 1);      // 50 unemployed, no jobs

	place(city, 3, 3, TileType::COMMERCIAL);                // 50 shop jobs
	place(city, 4, 3, TileType::ROAD);
	EXPECT_DOUBLE_EQ(city.getDemand().commercial, -0.5);    // 25 more than wanted
	EXPECT_DOUBLE_EQ(city.getDemand().industrial, 0);      // 50 unemployed, 50 free jobs
}

/* --- Migration --- */

TEST_F(CityTest, SomeHomelessAndUnemployedLeaveEachDay) {
	writeGrassCity("populationPool=100\nhomelessLeaveRate=0.01\nunemployedLeaveRate=0.01\n");
	City city("city", 8, atlas);    // 100 homeless, 50 of them unemployed workers, no jobs
	advanceDays(city, 1);

	/* 1% of the 100 homeless leave (1), and 1% of the 50 jobless workers leave with their
	 * households (0.5 workers = 1 resident) */
	EXPECT_NEAR(city.getHomeless(), 98, 1e-9);
	EXPECT_NEAR(city.population, 98, 1e-9);
	/* A shrinking population loses workers too: half the 2 who left could work */
	EXPECT_NEAR(city.employable, 49, 1e-9);
	EXPECT_NEAR(city.getUnemployed(), 49, 1e-9);
}

TEST_F(CityTest, NewcomersArriveWhenThereAreSpareHomes) {
	writeGrassCity("funds=10000\nbaseArrivals=2\n");
	City city("city", 8, atlas);    // nobody here yet
	place(city, 1, 1, TileType::RESIDENTIAL);
	place(city, 2, 2, TileType::ROAD);

	advanceDays(city, 1);
	EXPECT_DOUBLE_EQ(city.getHomeless(), 2);                   // they arrive homeless...
	EXPECT_DOUBLE_EQ(city.getUnemployed(), 1);                 // ...and one of them can work
	advanceDays(city, 1);
	EXPECT_DOUBLE_EQ(tileAt(city.map, 1, 1).population, 1);   // ...then move in, one a day
	EXPECT_DOUBLE_EQ(city.getHomeless(), 1 + 2);               // while more arrive
	EXPECT_DOUBLE_EQ(city.population, 4);
}

TEST_F(CityTest, SpareJobsAttractMoreNewcomers) {
	writeGrassCity("funds=10000\nbaseArrivals=2\njobAttraction=0.1\n");
	City city("city", 8, atlas);
	place(city, 1, 1, TileType::RESIDENTIAL);   // 50 homes
	place(city, 3, 3, TileType::COMMERCIAL);    // 50 jobs
	place(city, 2, 2, TileType::ROAD);                  // a road for both
	advanceDays(city, 1);
	EXPECT_NEAR(city.getHomeless(), 2 + 0.1 * 50, 1e-9);
}

TEST_F(CityTest, NobodyArrivesWhileTheHomelessStillNeedTheHomes) {
	writeGrassCity("funds=10000\npopulationPool=60\nbaseArrivals=2\n");
	City city("city", 8, atlas);
	place(city, 1, 1, TileType::RESIDENTIAL);   // 50 homes for 60 homeless
	place(city, 2, 2, TileType::ROAD);
	advanceDays(city, 1);
	EXPECT_DOUBLE_EQ(tileAt(city.map, 1, 1).population, 1);
	EXPECT_DOUBLE_EQ(city.getHomeless(), 59);   // one moved in, nobody new came
}

/* --- Budget --- */

TEST_F(CityTest, TaxesAndUpkeepArePaidOnTheFirstOfTheMonth) {
	writeGrassCity("funds=10000\n");
	City city("city", 8, atlas);
	place(city, 1, 1, TileType::RESIDENTIAL);
	place(city, 3, 1, TileType::ROAD);
	place(city, 4, 1, TileType::ROAD);
	tileAt(city.map, 1, 1).population = 50;   // a full residential zone
	EXPECT_FALSE(city.getLastMonth());          // no month has ended yet

	advanceDays(city, 30);                      // 1 Feb: January is paid (days 1 - 29)
	ASSERT_TRUE(city.getLastMonth());
	EXPECT_NEAR(city.getLastMonth()->residentialIncome, 29 * 5.0, 1e-9);

	const double fundsOnFirstOfFebruary = city.funds;
	advanceDays(city, 30);                      // 1 Mar: all of February is paid
	const Budget february = *city.getLastMonth();
	/* 50 residents x $2 a day x 5% tax = $5 a day, for 30 days */
	EXPECT_NEAR(february.residentialIncome, 150, 1e-9);
	EXPECT_NEAR(february.commercialIncome, 0, 1e-9);
	EXPECT_NEAR(february.industrialIncome, 0, 1e-9);
	EXPECT_NEAR(february.roadUpkeep, 2 * 5.0, 1e-9);        // 2 roads x $5
	EXPECT_NEAR(february.serviceUpkeep, 50 * 2.0, 1e-9);    // 50 residents x $2
	EXPECT_NEAR(february.net(), 150 - 10 - 100, 1e-9);
	EXPECT_NEAR(city.funds, fundsOnFirstOfFebruary + 40, 1e-9);
	EXPECT_NEAR(city.getThisMonth().income(), 5, 1e-9);     // a new month: so far just the 1st's taxes
}

TEST_F(CityTest, TheTaxRateIsSetForAllThreeTaxesAndLimited) {
	writeGrassCity("");
	City city("city", 8, atlas);
	EXPECT_DOUBLE_EQ(city.getTaxRate(), 0.05);
	city.setTaxRate(0.10);
	city.changeTaxRate(+0.01);
	city.changeTaxRate(+0.01);
	city.changeTaxRate(+0.01);
	EXPECT_DOUBLE_EQ(city.getTaxRate(), 0.13);   // whole points, no rounding drift
	EXPECT_DOUBLE_EQ(city.commercialTax, 0.13);
	EXPECT_DOUBLE_EQ(city.industrialTax, 0.13);
	city.changeTaxRate(+1.0);
	EXPECT_DOUBLE_EQ(city.getTaxRate(), 0.20);   // at most 20%
	city.setTaxRate(-5.0);
	EXPECT_DOUBLE_EQ(city.getTaxRate(), 0.0);    // at least 0%
}

TEST_F(CityTest, HigherTaxesBringFewerNewcomers) {
	writeGrassCity("funds=10000\nbaseArrivals=2\n");
	auto homelessAfterADayAt = [&](double taxRate) {
		City city("city", 8, atlas);
		place(city, 1, 1, TileType::RESIDENTIAL);
		place(city, 2, 2, TileType::ROAD);
		city.setTaxRate(taxRate);
		advanceDays(city, 1);
		return city.getHomeless();   // newcomers arrive homeless
	};
	EXPECT_NEAR(homelessAfterADayAt(0.05), 2, 1e-9);   // as set
	EXPECT_NEAR(homelessAfterADayAt(0.10), 1, 1e-9);   // half as many
	EXPECT_NEAR(homelessAfterADayAt(0.15), 0, 1e-9);   // nobody
	EXPECT_NEAR(homelessAfterADayAt(0.00), 3, 1e-9);   // half as many again
}

TEST_F(CityTest, HigherTaxesMakeMorePeopleLeave) {
	writeGrassCity("populationPool=100\nhomelessLeaveRate=0.01\n");
	City city("city", 8, atlas);
	city.setTaxRate(0.15);
	advanceDays(city, 1);
	EXPECT_NEAR(city.getHomeless(), 98, 1e-9);   // 2% leave instead of 1%
}

/* A city with 8 roads ($40 upkeep a month), no people, and no money */
class DebtTest : public CityTest {
protected:
	void SetUp() override {
		CityTest::SetUp();
		writeGrassCity("funds=10000\n");
	}
	City makeCityWithRoadsAndNoMoney() {
		City city("city", 8, atlas);
		city.selectForPlacing(Vec2i{ 0, 0 }, Vec2i{ 7, 0 }, TileType::ROAD);
		EXPECT_TRUE(city.placeOnSelection(TileType::ROAD));
		city.map.clearSelected();
		city.funds = 0;
		return city;
	}
};

TEST_F(DebtTest, ACityInDebtForThreeMonthsInARowGoesBankrupt) {
	City city = makeCityWithRoadsAndNoMoney();
	advanceDays(city, 30);
	EXPECT_NEAR(city.funds, -40, 1e-9);
	EXPECT_EQ(city.getMonthsInDebt(), 1);
	EXPECT_FALSE(city.isBankrupt());
	advanceDays(city, 30);
	EXPECT_EQ(city.getMonthsInDebt(), 2);
	EXPECT_FALSE(city.isBankrupt());
	advanceDays(city, 30);
	EXPECT_EQ(city.getMonthsInDebt(), 3);
	EXPECT_TRUE(city.isBankrupt());

	advanceDays(city, 10);
	EXPECT_EQ(city.day, 90);   // time has stopped
}

TEST_F(DebtTest, PayingOffTheDebtResetsTheCount) {
	City city = makeCityWithRoadsAndNoMoney();
	advanceDays(city, 30);
	EXPECT_EQ(city.getMonthsInDebt(), 1);
	city.funds += 1000;        // e.g. after raising taxes
	advanceDays(city, 30);
	EXPECT_EQ(city.getMonthsInDebt(), 0);
}

/* --- Problems --- */

TEST_F(CityTest, AShopWithoutIndustryOrCustomersHasProblems) {
	writeGrassCity("funds=10000\n");
	City city("city", 8, atlas);
	place(city, 2, 2, TileType::COMMERCIAL);   // alone: nothing connected
	const int problems = city.zoneProblems(2, 2);
	EXPECT_TRUE(problems & ZoneProblem::NoGoods);
	EXPECT_TRUE(problems & ZoneProblem::FewCustomers);
	EXPECT_EQ(city.getProblemCounts().noGoods, 1);
	EXPECT_EQ(city.getProblemFlags()[2 * 8 + 2], problems);
}

TEST_F(CityTest, ConnectingIndustryAndHomesSolvesAShopsProblems) {
	writeGrassCity("funds=10000\n");
	City city("city", 8, atlas);
	place(city, 2, 2, TileType::COMMERCIAL);
	place(city, 3, 2, TileType::INDUSTRIAL);    // next to it: the same region
	EXPECT_FALSE(city.zoneProblems(2, 2) & ZoneProblem::NoGoods);
	EXPECT_FALSE(city.zoneProblems(3, 2) & ZoneProblem::NoShops);
	EXPECT_TRUE(city.zoneProblems(2, 2) & ZoneProblem::FewCustomers);

	place(city, 1, 2, TileType::RESIDENTIAL);   // homes in the same region...
	place(city, 1, 3, TileType::RESIDENTIAL);
	place(city, 2, 4, TileType::ROAD);         // a road within 2 tiles of them all
	tileAt(city.map, 1, 2).population = 50;     // ...with 100 residents (50 is a zone's limit at level 1)
	tileAt(city.map, 1, 3).population = 50;
	advanceDays(city, 1);                       // problems are recalculated each day
	EXPECT_DOUBLE_EQ(city.regionInfo(tileAt(city.map, 2, 2).region).residents, 100);
	EXPECT_EQ(city.zoneProblems(2, 2), ZoneProblem::None);
}

TEST_F(CityTest, IndustryWithoutShopsOrResourcesHasProblems) {
	writeGrassCity("funds=10000\n");
	City city("city", 8, atlas);
	place(city, 5, 5, TileType::INDUSTRIAL);
	place(city, 5, 7, TileType::ROAD);
	EXPECT_EQ(city.zoneProblems(5, 5), ZoneProblem::NoShops);
	EXPECT_EQ(city.resourcesLeft(5, 5), 255);

	city.map.resources[5 * 8 + 5] = 0;          // used up
	advanceDays(city, 1);
	EXPECT_EQ(city.zoneProblems(5, 5), ZoneProblem::NoShops | ZoneProblem::NoResources);
	EXPECT_EQ(city.getProblemCounts().noResources, 1);
}

TEST_F(CityTest, GrassHomesAndRoadsHaveNoProblems) {
	writeGrassCity("funds=10000\n");
	City city("city", 8, atlas);
	place(city, 1, 1, TileType::RESIDENTIAL);
	place(city, 2, 1, TileType::ROAD);
	EXPECT_EQ(city.zoneProblems(0, 0), ZoneProblem::None);
	EXPECT_EQ(city.zoneProblems(1, 1), ZoneProblem::None);
	EXPECT_EQ(city.zoneProblems(2, 1), ZoneProblem::None);
	EXPECT_EQ(city.zoneProblems(-1, 99), ZoneProblem::None);   // off the map
}

/* --- Growth rules --- */

TEST_F(CityTest, ZonesNeedARoadWithinTwoTiles) {
	writeGrassCity("funds=10000\npopulationPool=10\n");
	City city("city", 8, atlas);
	place(city, 1, 1, TileType::RESIDENTIAL);
	place(city, 1, 4, TileType::ROAD);                       // 3 tiles away: too far
	EXPECT_FALSE(city.roadNearby(1, 1));
	EXPECT_TRUE(city.zoneProblems(1, 1) & ZoneProblem::NoRoad);
	advanceDays(city, 3);
	EXPECT_DOUBLE_EQ(tileAt(city.map, 1, 1).population, 0);  // nobody can move in

	place(city, 1, 3, TileType::ROAD);                       // 2 tiles away: close enough
	EXPECT_TRUE(city.roadNearby(1, 1));
	EXPECT_FALSE(city.zoneProblems(1, 1) & ZoneProblem::NoRoad);
	advanceDays(city, 1);
	EXPECT_DOUBLE_EQ(tileAt(city.map, 1, 1).population, 1);
}

TEST_F(CityTest, DesirabilityCountsNatureAndIndustryNearby) {
	Map map = makeMap(atlas, 8, 8);
	setTile(map, atlas, 2, 2, TileType::FOREST);       // +1
	setTile(map, atlas, 4, 4, TileType::FOREST);       // +1
	setTile(map, atlas, 3, 1, TileType::WATER);        // +1
	setTile(map, atlas, 5, 3, TileType::PARK);         // +2
	setTile(map, atlas, 5, 5, TileType::INDUSTRIAL);   // -2
	setTile(map, atlas, 7, 7, TileType::FOREST);       // too far from (3, 3)
	writeCity(map, std::string(noBirthsDeathsOrMigration));
	const City city("city", 8, atlas);

	const Desirability nice = city.desirabilityAt(3, 3);
	EXPECT_EQ(nice.nature, 5);
	EXPECT_EQ(nice.industry, 2);
	EXPECT_EQ(nice.score, 3);
}

TEST_F(CityTest, DesirabilityIsKeptBetweenMinusFourAndFour) {
	writeCity(makeMap(atlas, 8, 8, TileType::FOREST), std::string(noBirthsDeathsOrMigration));
	EXPECT_EQ(City("city", 8, atlas).desirabilityAt(3, 3).score, 4);       // 24 forest tiles around
	writeCity(makeMap(atlas, 8, 8, TileType::INDUSTRIAL), std::string(noBirthsDeathsOrMigration));
	EXPECT_EQ(City("city", 8, atlas).desirabilityAt(3, 3).score, -4);
}

TEST_F(CityTest, NiceHomesFillFasterAndHomesNearIndustrySlower) {
	Map map = makeMap(atlas, 8, 8);
	for (auto [x, y] : { std::pair{ 0, 0 }, { 1, 0 }, { 2, 0 }, { 0, 1 } })
		setTile(map, atlas, x, y, TileType::FOREST);         // 4 forest next to (1, 1): desirability +4
	setTile(map, atlas, 4, 6, TileType::INDUSTRIAL);
	setTile(map, atlas, 6, 6, TileType::INDUSTRIAL);         // 2 industrial next to (5, 5): desirability -4
	writeCity(map, std::string(noBirthsDeathsOrMigration) + "funds=10000\npopulationPool=100\n");
	City city("city", 8, atlas);
	place(city, 1, 1, TileType::RESIDENTIAL);
	place(city, 3, 1, TileType::ROAD);
	place(city, 5, 5, TileType::RESIDENTIAL);
	place(city, 5, 7, TileType::ROAD);

	advanceDays(city, 2);
	EXPECT_DOUBLE_EQ(tileAt(city.map, 1, 1).population, 3);   // 1.5 a day
	EXPECT_DOUBLE_EQ(tileAt(city.map, 5, 5).population, 1);   // 0.5 a day
}

TEST_F(CityTest, ParksUnlockAtAThousandPeople) {
	writeGrassCity("funds=10000\npopulationPool=999\n");
	{
		City city("city", 8, atlas);
		EXPECT_FALSE(city.parksUnlocked());
		city.selectForPlacing(Vec2i{ 2, 2 }, Vec2i{ 2, 2 }, TileType::PARK);
		EXPECT_FALSE(city.placeOnSelection(TileType::PARK));      // not yet
		EXPECT_EQ(tileAt(city.map, 2, 2).tileType, TileType::GRASS);
	}
	writeGrassCity("funds=10000\npopulationPool=1000\n");
	City city("city", 8, atlas);
	EXPECT_TRUE(city.parksUnlocked());
	place(city, 2, 2, TileType::PARK);
	EXPECT_EQ(tileAt(city.map, 2, 2).tileType, TileType::PARK);
	EXPECT_DOUBLE_EQ(city.funds, 10000 - 200);
	EXPECT_EQ(city.desirabilityAt(3, 3).nature, 2);               // a park counts double
}
