#ifndef CITY_H
#define CITY_H

#include <vector>
#include <random>
#include <map>

#include "map.h"

class City {
private:
	float currentTime;
	float timePerDay;

	std::vector<int> shuffledTiles;
	std::mt19937 gen;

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

	double distributePool(double& pool, Tile& tile, double rate);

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

	City(std::string cityName, int tileSize, std::map<std::string, Tile>& tileAtlas);

	// Load saves/<cityName>_cfg.dat and _map.dat if both exist, otherwise the supplied city in media/
	void load(std::string cityName, std::map<std::string, Tile>& tileAtlas);

	// Write saves/<cityName>_cfg.dat and _map.dat (creating saves/); returns false (and prints why) on failure
	bool save(std::string cityName);

	void update(float dt);
	void bulldoze(const Tile& tile);
	void shuffleTiles();
	void tileChanged();

	double getHomeless();
	double getUnemployed();
};


#endif /* CITY_H */