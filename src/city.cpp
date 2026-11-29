#include <cmath>
#include <cstdlib>
#include <iostream>
#include <algorithm>
#include <vector>
#include <fstream>
#include <sstream>
#include <numeric>
#include <random>
#include <iomanip>
#include <filesystem>

#include "city.h"
#include "tile.h"

/* The supplied (starting) cities live in media/, which the build copies next to the exe on
 * every build. Saved cities go to saves/ instead, which the build never touches. */
static const std::string mediaDir = "media/";
static const std::string savesDir = "saves/";

/* True if both files of a city exist in the folder */
static bool cityFilesExist(const std::string& dir, const std::string& cityName) {
    return std::filesystem::exists(dir + cityName + "_cfg.dat")
        && std::filesystem::exists(dir + cityName + "_map.dat");
}

City::City()
    : currentTime(0.0), timePerDay(1.0), gen(std::random_device{}()),
    populationPool(0), employmentPool(0), propCanWork(0.50),
    birthRate(0.00055), deathRate(0.00023), tileAtlas(nullptr),
    population(0), employable(0),
    residentialTax(0.05), commercialTax(0.05), industrialTax(0.05),
    earnings(0), funds(0), day(0)
{}

City::City(std::string cityName, int tileSize, const TileAtlas& tileAtlas)
    : City() {
    this->map.tileSize = tileSize;
    load(cityName, tileAtlas);
}

void City::load(std::string cityName, const TileAtlas& tileAtlas) {
    this->tileAtlas = &tileAtlas;

    int width = 0;
    int height = 0;

    /* Load the saved city if there is one, otherwise the supplied one */
    const std::string dir = cityFilesExist(savesDir, cityName) ? savesDir : mediaDir;
    std::cout << "Loading city \"" << cityName << "\" from " << dir << "\n";

    std::ifstream inputFile(dir + cityName + "_cfg.dat", std::ios::in);
    if (!inputFile) {
        std::cerr << "Failed to open city file \"" << dir << cityName << "_cfg.dat\"; the map will be empty\n";
    }

    std::string line;

    while (std::getline(inputFile, line)) {
        std::istringstream lineStream(line);
        std::string key;
        if (std::getline(lineStream, key, '=')) {
            std::string value;
            if (std::getline(lineStream, value)) {
                if (key == "width")                  width = std::stoi(value);
                else if (key == "height")            height = std::stoi(value);
                else if (key == "day")               this->day = std::stoi(value);
                else if (key == "populationPool")    this->populationPool = std::stod(value);
                else if (key == "employmentPool")    this->employmentPool = std::stod(value);
                else if (key == "population")        this->population = std::stod(value);
                else if (key == "employable")        this->employable = std::stod(value);
                else if (key == "birthRate")         this->birthRate = std::stod(value);
                else if (key == "deathRate")         this->deathRate = std::stod(value);
                else if (key == "residentialTax")    this->residentialTax = std::stod(value);
                else if (key == "commercialTax")     this->commercialTax = std::stod(value);
                else if (key == "industrialTax")     this->industrialTax = std::stod(value);
                else if (key == "funds")             this->funds = std::stod(value);
                else if (key == "earnings")          this->earnings = std::stod(value);
            }
            else {
                std::cerr << "Error, no value for key " << key << std::endl;
            }
        }
    }

    inputFile.close();

    this->map.load(dir + cityName + "_map.dat", width, height, tileAtlas);
    tileChanged();
}

bool City::save(std::string cityName) {
    /* Never overwrite the city files with an empty map (e.g. after a failed load) */
    if (this->map.tiles.empty()) {
        std::cerr << "Not saving city \"" << cityName << "\": the map is empty\n";
        return false;
    }

    std::error_code ec;
    std::filesystem::create_directories(savesDir, ec);
    if (ec) {
        std::cerr << "Failed to create folder \"" << savesDir << "\": " << ec.message() << "\n";
        return false;
    }

    const std::string cfgFile = savesDir + cityName + "_cfg.dat";
    const std::string mapFile = savesDir + cityName + "_map.dat";

    std::ofstream outputFile(cfgFile, std::ios::out);
    if (!outputFile) {
        std::cerr << "Failed to open city file \"" << cfgFile << "\" for writing\n";
        return false;
    }
    outputFile << std::setprecision(10);   // the default (6 digits) would round funds and populations

    outputFile << "width=" << this->map.width << std::endl;
    outputFile << "height=" << this->map.height << std::endl;
    outputFile << "day=" << this->day << std::endl;
    outputFile << "populationPool=" << this->populationPool << std::endl;
    outputFile << "employmentPool=" << this->employmentPool << std::endl;
    outputFile << "population=" << this->population << std::endl;
    outputFile << "employable=" << this->employable << std::endl;
    outputFile << "birthRate=" << this->birthRate << std::endl;
    outputFile << "deathRate=" << this->deathRate << std::endl;
    outputFile << "residentialTax=" << this->residentialTax << std::endl;
    outputFile << "commercialTax=" << this->commercialTax << std::endl;
    outputFile << "industrialTax=" << this->industrialTax << std::endl;
    outputFile << "funds=" << this->funds << std::endl;
    outputFile << "earnings=" << this->earnings << std::endl;

    outputFile.close();
    if (!outputFile) {
        std::cerr << "Failed to write city file \"" << cfgFile << "\"\n";
        return false;
    }

    if (!this->map.save(mapFile)) return false;

    std::cout << "Saved city to " << cfgFile << " and " << mapFile << std::endl;
    return true;
}

void City::update(float dt) {
    double popTotal = 0;
    double commercialRevenue = 0;
    double industrialRevenue = 0;

    /* Update the game time */
    this->currentTime += dt;
    if (this->currentTime < this->timePerDay) return;
    ++day;
    this->currentTime = 0.0;
    if (day % 30 == 0) {
        this->funds += this->earnings;
        this->earnings = 0;
    }
    /* Run first pass of tile updates. Mostly handles pool distribution */
    for (int i = 0; i < this->map.tiles.size(); ++i) {
        Tile& tile = this->map.tiles[this->shuffledTiles[i]];

        if (tile.tileType == TileType::RESIDENTIAL) {
            /* Redistribute the pool and increase the population total by the tile's population */
            this->distributePool(this->populationPool, tile, this->birthRate - this->deathRate);

            popTotal += tile.population;
        }
        else if (tile.tileType == TileType::COMMERCIAL) {
            /* Hire people */
            if (rand() % 100 < 15 * (1.0 - this->commercialTax))
                this->distributePool(this->employmentPool, tile, 0.00);
        }
        else if (tile.tileType == TileType::INDUSTRIAL) {
            /* Extract resources from the ground */
            const int pos = this->shuffledTiles[i];   // this tile's index (the loop visits tiles in shuffled order)
            if (this->map.resources[pos] > 0 && rand() % 100 < this->population) {
                ++tile.production;
                --this->map.resources[pos];
            }
            /* Hire people */
            if (rand() % 100 < 15 * (1.0 - this->industrialTax))
                this->distributePool(this->employmentPool, tile, 0.0);
        }

        tile.update();
    }

    /* Group the tiles the next two passes look at by region, in map order, so each zone
     * only walks the tiles in its own region instead of the whole map. The passes visit
     * the same tiles in the same order as scanning the whole map did, so the results are
     * the same. (Tile types and regions don't change during the day. Regions are always
     * >= 0: tileChanged() recomputes them on load and whenever tiles change.) */
    int maxRegion = 0;
    for (const Tile& tile : this->map.tiles) maxRegion = std::max(maxRegion, tile.region);
    std::vector<std::vector<int>> industryByRegion(maxRegion + 1);              // pass 2
    std::vector<std::vector<int>> industryAndHomesByRegion(maxRegion + 1);      // pass 3
    for (int pos = 0; pos < int(this->map.tiles.size()); ++pos) {
        const Tile& tile = this->map.tiles[pos];
        if (tile.tileType == TileType::INDUSTRIAL) {
            industryByRegion[tile.region].push_back(pos);
            industryAndHomesByRegion[tile.region].push_back(pos);
        }
        else if (tile.tileType == TileType::RESIDENTIAL) {
            industryAndHomesByRegion[tile.region].push_back(pos);
        }
    }

    /* Run second pass. Mostly handles goods manufacture */
    for (int i = 0; i < this->map.tiles.size(); ++i) {
        Tile& tile = this->map.tiles[this->shuffledTiles[i]];

        if (tile.tileType == TileType::INDUSTRIAL) {
            int receivedResources = 0;
            /* Receive resources from smaller and connected zones (industry in the same region) */
            for (const int pos2 : industryByRegion[tile.region]) {
                Tile& tile2 = this->map.tiles[pos2];
                if (tile2.production > 0) {
                    ++receivedResources;
                    --tile2.production;
                }
                if (receivedResources >= tile.tileVariant + 1) break;
            }
            /* Turn resources into goods */
            tile.storedGoods += (receivedResources + tile.production) * (tile.tileVariant + 1);
        }
    }
    /* Run third pass. Mostly handles goods distribution */
    for (int i = 0; i < this->map.tiles.size(); ++i) {
        Tile& tile = this->map.tiles[this->shuffledTiles[i]];

        if (tile.tileType == TileType::COMMERCIAL) {
            int receivedGoods = 0;
            double maxCustomers = 0.0;
            /* Buy goods from connected industry, and count connected residents as customers,
             * until the shop has all the goods it can take (industry and homes in the same
             * region, in map order: residents after that point are not counted) */
            for (const int pos2 : industryAndHomesByRegion[tile.region]) {
                Tile& tile2 = this->map.tiles[pos2];
                if (tile2.tileType == TileType::INDUSTRIAL && tile2.storedGoods > 0) {
                    while (tile2.storedGoods > 0 && receivedGoods != tile.tileVariant + 1) {
                        --tile2.storedGoods;
                        ++receivedGoods;
                        industrialRevenue += 100 * (1.0 - industrialTax);
                    }
                }
                else if (tile2.tileType == TileType::RESIDENTIAL) {
                    maxCustomers += tile2.population;
                }
                if (receivedGoods == tile.tileVariant + 1) break;
            }
            /* Calculate the overall revenue for the tile */
            tile.production = (receivedGoods * 100.0 + rand() % 20) * (1.0 - this->commercialTax);

            double revenue = tile.production * maxCustomers * tile.population / 100.0;
            commercialRevenue += revenue;
        }
    }
    /* Adjust population pool for births and deaths */
    this->populationPool += this->populationPool * (this->birthRate - this->deathRate);
    popTotal += this->populationPool;

    /* Adjust the employment pool for the changing population */
    float newWorkers = (popTotal - this->population) * this->propCanWork;
    newWorkers *= newWorkers < 0 ? -1 : 1;
    this->employmentPool += newWorkers;
    this->employable += newWorkers;
    if (this->employmentPool < 0) this->employmentPool = 0;
    if (this->employable < 0) this->employable = 0;

    /* Update the city population */
    this->population = popTotal;

    /* Calculate city income from tax */
    this->earnings = (this->population - this->populationPool) * 15 * this->residentialTax;
    this->earnings += commercialRevenue * this->commercialTax;
    this->earnings += industrialRevenue * this->industrialTax;
}

/* Placement rules: the tile types a tile of the given type may NOT be placed on.
 * Flatten (grass) clears anything except water (and grass itself); everything else
 * can only go on grass. */
static std::vector<TileType> placementBlacklist(TileType type) {
    if (type == TileType::GRASS) {
        return { type, TileType::WATER };
    }
    return {
        type,                   TileType::FOREST,
        TileType::WATER,        TileType::ROAD,
        TileType::RESIDENTIAL,  TileType::COMMERCIAL,
        TileType::INDUSTRIAL
    };
}

void City::selectForPlacing(sf::Vector2i start, sf::Vector2i end, TileType type) {
    this->map.clearSelected();
    this->map.select(start, end, placementBlacklist(type));
}

int City::selectionCost(TileType type) const {
    return this->tileAtlas->at(type).cost * this->map.numSelected;
}

bool City::placeOnSelection(TileType type) {
    const int cost = this->selectionCost(type);
    if (this->funds < cost) return false;

    this->bulldoze(this->tileAtlas->at(type));
    this->funds -= cost;
    this->tileChanged();
    return true;
}

void City::bulldoze(const Tile & tile) {
    // Replace the selected tiles on the map with the tile and
    // update populations etc accordingly 
    for (int pos = 0; pos < this->map.width * this->map.height; ++pos) {
        if (this->map.selected[pos] == 1) {
            if (this->map.tiles[pos].tileType == TileType::RESIDENTIAL) {
                this->populationPool += this->map.tiles[pos].population;
            }
            else if (this->map.tiles[pos].tileType == TileType::COMMERCIAL) {
                this->employmentPool += this->map.tiles[pos].population;
            }
            else if (this->map.tiles[pos].tileType == TileType::INDUSTRIAL) {
                this->employmentPool += this->map.tiles[pos].population;
            }
            this->map.tiles[pos] = tile;
        }
    }
}

void City::shuffleTiles() {
    while (this->shuffledTiles.size() < this->map.tiles.size()) {
        this->shuffledTiles.push_back(0);
    }
    std::iota(shuffledTiles.begin(), shuffledTiles.end(), 0);   // tile indices 0 .. size-1
    std::shuffle(shuffledTiles.begin(), shuffledTiles.end(), gen);
}

void City::tileChanged() {
    this->map.updateDirection(TileType::ROAD);
    this->map.findConnectedRegions(
        {
            TileType::ROAD, TileType::RESIDENTIAL,
            TileType::COMMERCIAL, TileType::INDUSTRIAL
        });
}

double City::getHomeless() {
    return this->populationPool;
}

double City::getUnemployed() {
    return this->employmentPool;
}

double City::distributePool(double& pool, Tile& tile, double rate) {
    const static int moveRate = 4;

    int maxPop = tile.maxPopPerLevel * (tile.tileVariant + 1);

    /* If there is room in the zone, move up to 4 people from the pool into the zone */
    if (pool > 0) {
        int moving = maxPop - tile.population;
        if (moving > moveRate) moving = moveRate;
        if (pool - moving < 0) moving = pool;
        pool -= moving;
        tile.population += moving;
    }

    /* Adjust the tile population for births and deaths */
    tile.population += tile.population * rate;

    /* Move population that cannot be sustained by the tile into the pool */
    if (tile.population > maxPop) {
        pool += tile.population - maxPop;
        tile.population = maxPop;
    }

    return tile.population;
}
