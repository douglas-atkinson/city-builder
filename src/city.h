#ifndef CITY_H
#define CITY_H

#include <vector>
#include <random>
#include <map>
#include <string>
#include <variant>
#include <optional>

#include "map.h"

/* How fast game time passes (seconds per game day: slow 10, normal 5, fast 1) */
enum class GameSpeed { PAUSED, SLOW, NORMAL, FAST };

/* How much the city wants more of each kind of zone: from -1 (far too much) through 0
 * (about right) to +1 (badly needed) */
struct Demand {
	double residential = 0;   // homeless people and would-be newcomers, minus empty homes
	double commercial = 0;    // shop jobs the population wants, minus the shop jobs there are
	double industrial = 0;    // unemployed workers, minus free jobs
};

/* Problems a zone can have, as bit flags (a tile's problems are these values or'ed together) */
namespace ZoneProblem {
	constexpr int None = 0;
	constexpr int NoGoods = 1;        // a shop with no industry in its region: nothing to sell
	constexpr int FewCustomers = 2;   // a shop with fewer than 100 residents in its region
	constexpr int NoShops = 4;        // industry with no shops in its region: its goods can't be sold
	constexpr int NoResources = 8;    // industry that has used up the resources in its ground (works at 1/4 speed)
	constexpr int NoRoad = 16;        // a zone with no road within 2 tiles: it can't take people or grow
}

/* How many zones have each problem */
struct ProblemCounts {
	int noGoods = 0;
	int fewCustomers = 0;
	int noShops = 0;
	int noResources = 0;
	int noRoad = 0;
};

/* How pleasant a place is to live: nature nearby makes homes fill and grow faster, industry
 * nearby makes them slower (only homes are affected) */
struct Desirability {
	int nature = 0;     // +1 per forest or water tile, +2 per park, within 2 tiles
	int industry = 0;   // 2 per industrial tile within 2 tiles
	int score = 0;      // nature - industry, kept between -4 and +4
};

/* What a connected region (see Tile::region) contains */
struct RegionInfo {
	double residents = 0;   // living in its residential zones
	int shops = 0;          // commercial zone tiles
	int industry = 0;       // industrial zone tiles
};

/* A month's money: taxes that came in, and upkeep that went out */
struct Budget {
	double residentialIncome = 0;   // residential tax
	double commercialIncome = 0;    // commercial tax
	double industrialIncome = 0;    // industrial tax
	double roadUpkeep = 0;          // per road tile
	double serviceUpkeep = 0;       // city services, per resident

	double income() const { return residentialIncome + commercialIncome + industrialIncome; }
	double upkeep() const { return roadUpkeep + serviceUpkeep; }
	double net() const { return income() - upkeep(); }
};

/* A date on the game calendar: 12 months of 30 days */
struct GameDate {
	int day;     // 1 - 30
	int month;   // 1 - 12
	int year;    // from 1
};

class City {
private:
	GameSpeed speed;

	/* How far through the current day we are (0 = just started, 1 = the next day starts) */
	double dayProgress;

	std::vector<int> shuffledTiles;

	/* All the simulation's random numbers come from this generator (seeded randomly) */
	std::mt19937 gen;
	int randomBelow(int n);   // a random whole number from 0 to n - 1

	// Number of residents who are not in a residential zone
	double populationPool;

	// Number of residents who are not currently employed but can work
	double employmentPool;

	// Proportion of citizens who can work
	float propCanWork;

	/* Proportion of residents who die/give birth each day
	 * Estimate for death rate = 1 / (life expectancy * 360)
	 * Current world values are 0.000055 and 0.000023, respectively */
	double birthRate;
	double deathRate;

	/* Migration, once a day (settings, so they can be tuned in the settings file) */
	double baseArrivals;          // newcomers per day, when there are spare homes
	double jobAttraction;         // extra newcomers per day for each spare job
	double homelessLeaveRate;     // share of the homeless who give up and leave each day
	double unemployedLeaveRate;   // share of the unemployed who can't find a job and leave each day

	/* The city's demand for each kind of zone, recalculated each day and whenever tiles change */
	Demand demand;

	/* Taxes collected so far this month (settings, so a saved city keeps them); they are paid
	 * into funds on the 1st of the next month, less that month's upkeep */
	double monthResidentialIncome;
	double monthCommercialIncome;
	double monthIndustrialIncome;

	/* Last month's budget, once a month has ended */
	Budget lastMonth;
	bool hasLastMonth;

	/* Months in a row that ended with funds below zero (a setting, so it is saved) */
	int monthsInDebt;

	/* The most people the city has ever had (a setting, so it is saved): unlocks parks */
	double peakPopulation;

	// On the 1st of each month: pay the month's taxes into funds, take the upkeep, and
	// count months in debt
	void payMonth();

	// How the residential tax changes migration: x1 at 5%; fewer arrivals and more people
	// leaving above it, the reverse below it
	double arrivalFactor() const;
	double leaveFactor() const;

	/* Prototype tiles, set by load(); placed tiles are copies of these */
	const TileAtlas* tileAtlas;

	/* Homes, jobs, and the people in them, counted over the map */
	struct Occupancy {
		double housed = 0;     // residents living in residential zones
		double homes = 0;      // room for residents at the zones' current building levels
		double workers = 0;    // people working in commercial and industrial zones
		double jobs = 0;       // room for workers in commercial and industrial zones
		double shopJobs = 0;   // room for workers in commercial zones only
	};
	Occupancy occupancy() const;

	// People arrive when there are spare homes (more if there are spare jobs), and some of
	// the homeless and the unemployed leave
	void migrate();

	// Remove this many residents: from the homeless first, then from residential zones
	void removeResidents(double count);

	void updateDemand();

	/* Each region's contents, and each tile's problems (ZoneProblem flags); recalculated each
	 * day and whenever tiles change */
	std::vector<RegionInfo> regions;
	std::vector<int> problemFlags;
	void updateProblems();

	/* For each tile: whether there is a road within 2 tiles, and its desirability score;
	 * recalculated each day and whenever tiles change (before demand and problems) */
	std::vector<char> roadAccess;
	std::vector<int> desirabilityScores;
	void updateSurroundings();
	bool hasRoadAccess(std::size_t pos) const;
	int desirabilityScore(std::size_t pos) const;

	// Move up to maxMoving people from pool into tile (if it has room), apply the rate of
	// births minus deaths to the tile, and move anyone over its limit back to the pool
	double distributePool(double& pool, Tile& tile, double rate, double maxMoving);

	/* --- The day's passes, in the order update() runs them --- */

	// 1. People and jobs: residential zones take people from the population pool,
	//    shops and industry hire from the employment pool, industry extracts resources,
	//    and full zones may grow
	void distributePeople();
	void growZone(Tile& tile, std::size_t pos);

	// Group industry (and industry + homes) by region for passes 2 and 3
	void groupZonesByRegion();
	std::vector<std::vector<int>> industryByRegion;            // tile indices, in map order
	std::vector<std::vector<int>> industryAndHomesByRegion;

	// 2. Manufacturing: industry collects resources from connected industry and makes goods
	void manufacture();

	// 3. Trade: shops buy goods from connected industry and sell to connected residents.
	//    Returns the day's revenue (before tax)
	struct Revenue {
		double commercial = 0;
		double industrial = 0;
	};
	Revenue trade();

	/* A value in the settings file (<city>_cfg.dat): its key, and the member it is read
	 * into by load() and written from by save() */
	struct Setting {
		const char* key;
		std::variant<int City::*, double City::*> member;
	};

	/* Every setting in the file apart from width and height (which describe the map and
	 * are handled separately), in the order save() writes them. To add a setting, add it here. */
	static const std::vector<Setting>& settings();

public:
	Map map;

	double population;
	double employable;

	double residentialTax;
	double commercialTax;
	double industrialTax;

	double funds;

	/* Days since the city started (day 0 = 1 Jan, Year 1) */
	int day;

	City();

	City(std::string cityName, int tileSize, const TileAtlas& tileAtlas);

	// Load saves/<cityName>_cfg.dat and _map.dat if both exist, otherwise the supplied city in media/
	void load(std::string cityName, const TileAtlas& atlas);

	// Write saves/<cityName>_cfg.dat and _map.dat (creating saves/); returns false (and prints why) on failure
	bool save(std::string cityName);

	/* Advance game time by dt real seconds; at the start of each new day, run the day's
	 * simulation. Does nothing while paused. */
	void update(float dt);

	void setSpeed(GameSpeed newSpeed);   // takes effect immediately; the current day's progress is kept
	GameSpeed getSpeed() const;

	/* Today's date on the game calendar */
	GameDate date() const;

	/* --- Placing tiles --- */

	// Select the rectangle of tiles from start to end (map tile coordinates, any order, may be
	// off the map) for placing a tile of this type. Clears the previous selection first. Tiles
	// the type can't be placed on are marked invalid and don't count (see placementBlacklist)
	void selectForPlacing(Vec2i start, Vec2i end, TileType type);

	// Total cost of placing a tile of this type on every valid selected tile
	int selectionCost(TileType type) const;

	// Place a tile of this type on every valid selected tile, if the city can afford it:
	// replaces the tiles, takes the cost from funds, and updates roads and regions.
	// Returns false (and changes nothing) if funds are short. Does not clear the selection
	bool placeOnSelection(TileType type);

	// Replace every valid selected tile with a copy of tile (people living or working there
	// go back to the pools). Does not charge anything; placeOnSelection() does
	void bulldoze(const Tile& tile);
	void shuffleTiles();   // new random order for update() to visit the tiles in (load() calls it)
	void tileChanged();

	double getHomeless() const;    // the population pool: residents not living in a zone
	double getUnemployed() const;  // the employment pool: workers without a job

	/* How much the city wants more of each kind of zone (for the R/C/I meters) */
	Demand getDemand() const;

	/* --- Budget --- */

	// The tax rate (the residential, commercial, and industrial taxes are set together)
	double getTaxRate() const;
	void setTaxRate(double rate);        // limited to 0 - 20%
	void changeTaxRate(double change);   // e.g. +0.01 for one point more; limited to 0 - 20%

	// Last month's budget, or nothing before the first month has ended
	std::optional<Budget> getLastMonth() const;

	// Taxes collected so far this month (paid on the 1st)
	Budget getThisMonth() const;

	int getMonthsInDebt() const;

	// In debt at the end of 3 months in a row: time stops for good
	bool isBankrupt() const;

	/* --- Problems (for the tile info, the red highlighting, and the advice) --- */

	// The problems of the tile at (x, y): ZoneProblem flags, 0 if none (or off the map)
	int zoneProblems(int x, int y) const;

	// Every tile's problems, by tile index (y * width + x)
	const std::vector<int>& getProblemFlags() const;

	// How many zone tiles have each problem
	ProblemCounts getProblemCounts() const;

	// What the region with this label contains (an empty RegionInfo for region 0 or unknown)
	RegionInfo regionInfo(int region) const;

	// Resources left in the ground under the tile at (x, y)
	int resourcesLeft(int x, int y) const;

	/* --- Growth --- */

	// Whether there is a road within 2 tiles of (x, y): zones need one to take people and grow
	bool roadNearby(int x, int y) const;

	// How pleasant (x, y) is for homes (see Desirability)
	Desirability desirabilityAt(int x, int y) const;

	// Parks can be built once the city has had 1,000 people
	bool parksUnlocked() const;
	static double parkUnlockPopulation();
};


#endif /* CITY_H */