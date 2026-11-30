#ifndef CITY_H
#define CITY_H

#include <vector>
#include <random>
#include <map>
#include <string>
#include <variant>

#include "map.h"

class City {
private:
	float currentTime;
	float timePerDay;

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

	/* Prototype tiles, set by load(); placed tiles are copies of these */
	const TileAtlas* tileAtlas;

	double distributePool(double& pool, Tile& tile, double rate);

	/* --- The day's passes, in the order update() runs them --- */

	// 1. People and jobs: residential zones take people from the population pool,
	//    shops and industry hire from the employment pool, industry extracts resources,
	//    and full zones may grow. Returns the population living in zones
	double distributePeople();
	void growZone(Tile& tile);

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

	/* Running total of city earnings (from tax etc) this month */
	double earnings;
	double funds;

	int day;

	City();

	City(std::string cityName, int tileSize, const TileAtlas& tileAtlas);

	// Load saves/<cityName>_cfg.dat and _map.dat if both exist, otherwise the supplied city in media/
	void load(std::string cityName, const TileAtlas& atlas);

	// Write saves/<cityName>_cfg.dat and _map.dat (creating saves/); returns false (and prints why) on failure
	bool save(std::string cityName);

	void update(float dt);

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
};


#endif /* CITY_H */