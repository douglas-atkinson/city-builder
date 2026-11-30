#include <cmath>
#include <iostream>
#include <algorithm>
#include <vector>
#include <fstream>
#include <sstream>
#include <numeric>
#include <random>
#include <iomanip>
#include <filesystem>
#include <type_traits>
#include <variant>
#include <set>

#include "city.h"
#include "tile.h"

/* --- Simulation constants --- */

/* Days in a month: taxes are paid into funds, and upkeep taken, on the 1st of each month */
static constexpr int daysPerMonth = 30;

/* Months in a year (the calendar has 12 months of daysPerMonth days) */
static constexpr int monthsPerYear = 12;

/* Real seconds per game day at each speed */
static constexpr double secondsPerDaySlow = 10.0;
static constexpr double secondsPerDayNormal = 5.0;
static constexpr double secondsPerDayFast = 1.0;

/* Per day, a commercial or industrial zone hires with this % chance, reduced by its tax
 * (e.g. 15% x (1 - 5% tax) = 14.25%) */
static constexpr int hireChancePercent = 15;

/* Most people that move into one zone per day: homeless residents into a residential zone,
 * and (when a zone hires) unemployed workers into a commercial or industrial zone */
static constexpr int maxResidentsMovingInPerDay = 1;
static constexpr int maxWorkersHiredPerDay = 4;

/* Demand of this many people (homes, shop jobs, or jobs short) shows as a full meter */
static constexpr double demandScale = 50.0;

/* Residents want one shop job for every 4 residents (half the people can work, and about
 * half the jobs are in shops) */
static constexpr double shopJobsPerResident = 0.25;

/* Value of one unit of goods, when industry sells it and when a shop sells it on */
static constexpr double goodsPrice = 100.0;

/* A shop's daily revenue varies by up to this much (0 .. value-1) on top of its goods */
static constexpr int shopRevenueNoise = 20;

/* A shop needs this many residents in its region to sell all it can; fewer customers, fewer sales */
static constexpr double customersPerShop = 100.0;

/* Residential tax is a share of this much income per housed resident per day */
static constexpr double residentIncomePerDay = 2.0;

/* Upkeep, paid on the 1st of each month: per road tile, and for city services per resident */
static constexpr double roadUpkeepPerMonth = 5.0;
static constexpr double serviceCostPerResidentPerMonth = 2.0;

/* Tax rates go from 0 to this */
static constexpr double maxTaxRate = 0.20;

/* At this residential tax rate migration is as set in the settings; each point above it (or
 * below it) changes arrivals and departures by taxSensitivity percent */
static constexpr double neutralTaxRate = 0.05;
static constexpr double taxSensitivity = 10.0;

/* A city in debt at the end of this many months in a row goes bankrupt */
static constexpr int monthsInDebtToGoBankrupt = 3;

/* --- Growth rules --- */

/* A zone needs a road within this many tiles (in the square around it) to take people and grow */
static constexpr int roadAccessRadius = 2;

/* Desirability looks at the tiles within this many tiles of a home */
static constexpr int desirabilityRadius = 2;
static constexpr int naturePerForestOrWater = 1;
static constexpr int naturePerPark = 2;
static constexpr int industryPenalty = 2;      // per industrial tile
static constexpr int maxDesirability = 4;      // the score is kept between -4 and +4

/* Each point of desirability changes how fast people move into a home (1 a day at 0) and how
 * likely a full home is to grow a level: +4 means 1.5 a day and twice as likely, -4 means
 * 0.5 a day and never */
static constexpr double moveInChangePerPoint = 0.125;
static constexpr double growthChangePerPoint = 0.25;

/* Parks can be built once the city has had this many people */
static constexpr double parksUnlockAt = 1000.0;

/* Industry that has used up its resources still makes something on 1 day in this many */
static constexpr int depletedIndustryOneDayIn = 4;

/* A full zone grows one building level with a chance of
 * zoneGrowthChance / (current level + 1) in zoneGrowthRollRange per day (1% at level 0) */
static constexpr int zoneGrowthRollRange = 10000;
static constexpr double zoneGrowthChance = 100.0;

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
    : speed(GameSpeed::NORMAL), dayProgress(0.0), gen(std::random_device{}()),
    populationPool(0), employmentPool(0), propCanWork(0.50),
    birthRate(0.00055), deathRate(0.00023),
    baseArrivals(2.0), jobAttraction(0.1), homelessLeaveRate(0.01), unemployedLeaveRate(0.01),
    monthResidentialIncome(0), monthCommercialIncome(0), monthIndustrialIncome(0),
    hasLastMonth(false), monthsInDebt(0), peakPopulation(0),
    tileAtlas(nullptr),
    population(0), employable(0),
    residentialTax(0.05), commercialTax(0.05), industrialTax(0.05),
    funds(0), day(0)
{}

City::City(std::string cityName, int tileSize, const TileAtlas& tileAtlas)
    : City() {
    map.tileSize = tileSize;
    load(cityName, tileAtlas);
}

const std::vector<City::Setting>& City::settings() {
    static const std::vector<Setting> table = {
        { "day",            &City::day },
        { "populationPool", &City::populationPool },
        { "employmentPool", &City::employmentPool },
        { "population",     &City::population },
        { "employable",     &City::employable },
        { "birthRate",      &City::birthRate },
        { "deathRate",      &City::deathRate },
        { "baseArrivals",        &City::baseArrivals },
        { "jobAttraction",       &City::jobAttraction },
        { "homelessLeaveRate",   &City::homelessLeaveRate },
        { "unemployedLeaveRate", &City::unemployedLeaveRate },
        { "residentialTax", &City::residentialTax },
        { "commercialTax",  &City::commercialTax },
        { "industrialTax",  &City::industrialTax },
        { "funds",          &City::funds },
        { "residentialIncome",   &City::monthResidentialIncome },
        { "commercialIncome",    &City::monthCommercialIncome },
        { "industrialIncome",    &City::monthIndustrialIncome },
        { "monthsInDebt",        &City::monthsInDebt },
        { "peakPopulation",      &City::peakPopulation },
    };
    return table;
}

void City::load(std::string cityName, const TileAtlas& atlas) {
    tileAtlas = &atlas;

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
    std::set<std::string> loadedKeys;

    while (std::getline(inputFile, line)) {
        std::istringstream lineStream(line);
        std::string key;
        if (std::getline(lineStream, key, '=')) {
            std::string value;
            if (std::getline(lineStream, value)) {
                loadedKeys.insert(key);
                if (key == "width")       width = std::stoi(value);
                else if (key == "height") height = std::stoi(value);
                else {
                    /* Any other known key sets its member; unknown keys are ignored */
                    for (const Setting& setting : settings()) {
                        if (key != setting.key) continue;
                        std::visit([&](auto member) {
                            if constexpr (std::is_same_v<decltype(member), int City::*>) this->*member = std::stoi(value);
                            else                                                          this->*member = std::stod(value);
                        }, setting.member);
                        break;
                    }
                }
            }
            else {
                std::cerr << "Error, no value for key " << key << std::endl;
            }
        }
    }

    inputFile.close();

    map.load(dir + cityName + "_map.dat", width, height, atlas);
    shuffleTiles();   // update() visits the tiles in this order, so it must cover every tile

    /* Totals the settings don't give (e.g. a new city with only a population pool) are
     * counted from the city's people now, so they are right before the first day */
    const Occupancy counted = occupancy();
    if (!loadedKeys.count("population"))     population = counted.housed + populationPool;
    if (!loadedKeys.count("employable"))     employable = population * propCanWork;
    if (!loadedKeys.count("employmentPool")) employmentPool = std::max(0.0, employable - counted.workers);
    peakPopulation = std::max(peakPopulation, population);

    tileChanged();    // roads, regions, and demand
}

bool City::save(std::string cityName) {
    /* Never overwrite the city files with an empty map (e.g. after a failed load) */
    if (map.tiles.empty()) {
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

    outputFile << "width=" << map.width << std::endl;
    outputFile << "height=" << map.height << std::endl;
    for (const Setting& setting : settings()) {
        std::visit([&](auto member) { outputFile << setting.key << "=" << this->*member << std::endl; }, setting.member);
    }

    outputFile.close();
    if (!outputFile) {
        std::cerr << "Failed to write city file \"" << cfgFile << "\"\n";
        return false;
    }

    if (!map.save(mapFile)) return false;

    std::cout << "Saved city to " << cfgFile << " and " << mapFile << std::endl;
    return true;
}

void City::update(float dt) {
    /* Update the game time: a new day starts every secondsPerDay real seconds */
    double secondsPerDay = secondsPerDayNormal;
    if (isBankrupt()) return;   // time has stopped for good
    switch (speed) {
    case GameSpeed::PAUSED: return;
    case GameSpeed::SLOW:   secondsPerDay = secondsPerDaySlow; break;
    case GameSpeed::NORMAL: secondsPerDay = secondsPerDayNormal; break;
    case GameSpeed::FAST:   secondsPerDay = secondsPerDayFast; break;
    }
    dayProgress += dt / secondsPerDay;
    if (dayProgress < 1.0) return;
    ++day;
    dayProgress = 0.0;
    if (day % daysPerMonth == 0) payMonth();

    /* The day's passes over the tiles (each visits them in the shuffled order) */
    distributePeople();
    groupZonesByRegion();
    manufacture();
    const Revenue revenue = trade();

    /* Adjust population pool for births and deaths */
    populationPool += populationPool * (birthRate - deathRate);

    /* People arrive and leave */
    migrate();

    /* Half the people who arrived (or left) can work: they join (or leave) the unemployed */
    const double popTotal = occupancy().housed + populationPool;
    const double newWorkers = (popTotal - population) * propCanWork;
    employmentPool += newWorkers;
    employable += newWorkers;
    if (employmentPool < 0) employmentPool = 0;
    if (employable < 0) employable = 0;

    /* Update the city population */
    population = popTotal;
    peakPopulation = std::max(peakPopulation, population);

    /* Collect today's taxes (paid into funds on the 1st) */
    monthResidentialIncome += (population - populationPool) * residentIncomePerDay * residentialTax;
    monthCommercialIncome += revenue.commercial * commercialTax;
    monthIndustrialIncome += revenue.industrial * industrialTax;

    updateSurroundings();
    updateDemand();
    updateProblems();
}

City::Occupancy City::occupancy() const {
    Occupancy counted;
    for (std::size_t pos = 0; pos < map.tiles.size(); ++pos) {
        const Tile& tile = map.tiles[pos];
        /* Zones without a road nearby can't take anyone: their room doesn't count */
        const double room = hasRoadAccess(pos) ? double(tile.maxPopPerLevel) * (tile.tileVariant + 1) : 0.0;
        if (tile.tileType == TileType::RESIDENTIAL) {
            counted.housed += tile.population;
            counted.homes += room;
        }
        else if (tile.tileType == TileType::COMMERCIAL || tile.tileType == TileType::INDUSTRIAL) {
            counted.workers += tile.population;
            counted.jobs += room;
            if (tile.tileType == TileType::COMMERCIAL) counted.shopJobs += room;
        }
    }
    return counted;
}

void City::migrate() {
    const Occupancy counted = occupancy();
    const double freeHomes = counted.homes - counted.housed;
    const double freeJobs = counted.jobs - counted.workers;

    /* Leaving: some of the homeless, and some of the unemployed who have no free job to go
     * to. Each worker who leaves takes their household (1 / propCanWork residents). */
    const double homelessLeaving = populationPool * homelessLeaveRate * leaveFactor();
    const double joblessWorkers = std::max(0.0, employmentPool - freeJobs);
    const double householdsLeaving = propCanWork > 0 ? joblessWorkers * unemployedLeaveRate * leaveFactor() / propCanWork : 0.0;

    /* Arriving: only if there are homes the homeless don't already need; a few come anyway,
     * and more if there are jobs the unemployed don't already fill. They arrive homeless and
     * move into zones over the following days. */
    const double spareHomes = freeHomes - populationPool;
    const double spareJobs = freeJobs - employmentPool;
    const double arrivals = spareHomes > 0
        ? std::min(spareHomes, (baseArrivals + std::max(0.0, spareJobs) * jobAttraction) * arrivalFactor())
        : 0.0;

    removeResidents(homelessLeaving + householdsLeaving);
    populationPool += arrivals;
}

void City::removeResidents(double count) {
    const double fromPool = std::min(count, populationPool);
    populationPool -= fromPool;
    count -= fromPool;

    for (std::size_t i = 0; i < shuffledTiles.size() && count > 0; ++i) {
        Tile& tile = map.tiles[shuffledTiles[i]];
        if (tile.tileType != TileType::RESIDENTIAL) continue;
        const double leaving = std::min(count, tile.population);
        tile.population -= leaving;
        count -= leaving;
    }
}

void City::updateDemand() {
    const Occupancy counted = occupancy();
    const double freeHomes = counted.homes - counted.housed;
    const double freeJobs = counted.jobs - counted.workers;
    const double wouldArrive = (baseArrivals + std::max(0.0, freeJobs - employmentPool) * jobAttraction) * arrivalFactor();

    auto scaled = [](double people) { return std::clamp(people / demandScale, -1.0, 1.0); };
    demand.residential = scaled(populationPool + wouldArrive - freeHomes);
    demand.commercial = scaled(population * shopJobsPerResident - counted.shopJobs);
    demand.industrial = scaled(employmentPool - freeJobs);
}

Demand City::getDemand() const {
    return demand;
}

void City::updateProblems() {
    /* What each region contains */
    regions.assign(std::max(map.numRegions, 1), RegionInfo{});
    for (const Tile& tile : map.tiles) {
        if (tile.region <= 0 || tile.region >= int(regions.size())) continue;
        RegionInfo& region = regions[tile.region];
        if (tile.tileType == TileType::RESIDENTIAL) region.residents += tile.population;
        else if (tile.tileType == TileType::COMMERCIAL) ++region.shops;
        else if (tile.tileType == TileType::INDUSTRIAL) ++region.industry;
    }

    /* Each zone's problems */
    problemFlags.assign(map.tiles.size(), ZoneProblem::None);
    for (std::size_t pos = 0; pos < map.tiles.size(); ++pos) {
        const Tile& tile = map.tiles[pos];
        const RegionInfo region = regionInfo(tile.region);
        int& flags = problemFlags[pos];
        if (tile.tileType == TileType::COMMERCIAL) {
            if (region.industry == 0) flags |= ZoneProblem::NoGoods;
            if (region.residents < customersPerShop) flags |= ZoneProblem::FewCustomers;
        }
        else if (tile.tileType == TileType::INDUSTRIAL) {
            if (region.shops == 0) flags |= ZoneProblem::NoShops;
            if (pos < map.resources.size() && map.resources[pos] <= 0) flags |= ZoneProblem::NoResources;
        }
        const bool isZone = tile.tileType == TileType::RESIDENTIAL || tile.tileType == TileType::COMMERCIAL ||
            tile.tileType == TileType::INDUSTRIAL;
        if (isZone && !hasRoadAccess(pos)) flags |= ZoneProblem::NoRoad;
    }
}

int City::zoneProblems(int x, int y) const {
    if (x < 0 || y < 0 || x >= map.width || y >= map.height) return ZoneProblem::None;
    const std::size_t pos = std::size_t(y) * map.width + x;
    return pos < problemFlags.size() ? problemFlags[pos] : ZoneProblem::None;
}

const std::vector<int>& City::getProblemFlags() const {
    return problemFlags;
}

ProblemCounts City::getProblemCounts() const {
    ProblemCounts counts;
    for (const int flags : problemFlags) {
        if (flags & ZoneProblem::NoGoods) ++counts.noGoods;
        if (flags & ZoneProblem::FewCustomers) ++counts.fewCustomers;
        if (flags & ZoneProblem::NoShops) ++counts.noShops;
        if (flags & ZoneProblem::NoResources) ++counts.noResources;
        if (flags & ZoneProblem::NoRoad) ++counts.noRoad;
    }
    return counts;
}

RegionInfo City::regionInfo(int region) const {
    if (region <= 0 || region >= int(regions.size())) return RegionInfo{};
    return regions[region];
}

void City::updateSurroundings() {
    roadAccess.assign(map.tiles.size(), 0);
    desirabilityScores.assign(map.tiles.size(), 0);
    for (int y = 0; y < map.height; ++y) {
        for (int x = 0; x < map.width; ++x) {
            const std::size_t pos = std::size_t(y) * map.width + x;
            roadAccess[pos] = roadNearby(x, y) ? 1 : 0;
            if (map.tiles[pos].tileType == TileType::RESIDENTIAL) desirabilityScores[pos] = desirabilityAt(x, y).score;
        }
    }
}

bool City::hasRoadAccess(std::size_t pos) const {
    return pos < roadAccess.size() && roadAccess[pos] != 0;
}

int City::desirabilityScore(std::size_t pos) const {
    return pos < desirabilityScores.size() ? desirabilityScores[pos] : 0;
}

bool City::roadNearby(int x, int y) const {
    for (int dy = -roadAccessRadius; dy <= roadAccessRadius; ++dy) {
        for (int dx = -roadAccessRadius; dx <= roadAccessRadius; ++dx) {
            const int nx = x + dx, ny = y + dy;
            if (nx < 0 || ny < 0 || nx >= map.width || ny >= map.height) continue;
            if (map.tiles[std::size_t(ny) * map.width + nx].tileType == TileType::ROAD) return true;
        }
    }
    return false;
}

Desirability City::desirabilityAt(int x, int y) const {
    Desirability result;
    for (int dy = -desirabilityRadius; dy <= desirabilityRadius; ++dy) {
        for (int dx = -desirabilityRadius; dx <= desirabilityRadius; ++dx) {
            const int nx = x + dx, ny = y + dy;
            if ((dx == 0 && dy == 0) || nx < 0 || ny < 0 || nx >= map.width || ny >= map.height) continue;
            switch (map.tiles[std::size_t(ny) * map.width + nx].tileType) {
            case TileType::FOREST:
            case TileType::WATER:      result.nature += naturePerForestOrWater; break;
            case TileType::PARK:       result.nature += naturePerPark; break;
            case TileType::INDUSTRIAL: result.industry += industryPenalty; break;
            default: break;
            }
        }
    }
    result.score = std::clamp(result.nature - result.industry, -maxDesirability, maxDesirability);
    return result;
}

bool City::parksUnlocked() const {
    return peakPopulation >= parksUnlockAt;
}

double City::parkUnlockPopulation() {
    return parksUnlockAt;
}

int City::resourcesLeft(int x, int y) const {
    if (x < 0 || y < 0 || x >= map.width || y >= map.height) return 0;
    const std::size_t pos = std::size_t(y) * map.width + x;
    return pos < map.resources.size() ? map.resources[pos] : 0;
}

void City::payMonth() {
    int roads = 0;
    for (const Tile& tile : map.tiles) roads += tile.tileType == TileType::ROAD;

    lastMonth.residentialIncome = monthResidentialIncome;
    lastMonth.commercialIncome = monthCommercialIncome;
    lastMonth.industrialIncome = monthIndustrialIncome;
    lastMonth.roadUpkeep = roads * roadUpkeepPerMonth;
    lastMonth.serviceUpkeep = population * serviceCostPerResidentPerMonth;
    hasLastMonth = true;

    funds += lastMonth.net();
    monthResidentialIncome = monthCommercialIncome = monthIndustrialIncome = 0;
    monthsInDebt = funds < 0 ? monthsInDebt + 1 : 0;
}

double City::arrivalFactor() const {
    return std::max(0.0, 1.0 - (residentialTax - neutralTaxRate) * taxSensitivity);
}

double City::leaveFactor() const {
    return std::max(0.0, 1.0 + (residentialTax - neutralTaxRate) * taxSensitivity);
}

double City::getTaxRate() const {
    return residentialTax;
}

/* Keep rates to whole hundredths (so repeated +1% steps stay exact), between 0 and the maximum */
static double limitTaxRate(double rate) {
    return std::clamp(std::round(rate * 100.0) / 100.0, 0.0, maxTaxRate);
}

void City::setTaxRate(double rate) {
    residentialTax = commercialTax = industrialTax = limitTaxRate(rate);
    updateDemand();   // the residential tax changes how many people would come
}

void City::changeTaxRate(double change) {
    residentialTax = limitTaxRate(residentialTax + change);
    commercialTax = limitTaxRate(commercialTax + change);
    industrialTax = limitTaxRate(industrialTax + change);
    updateDemand();
}

std::optional<Budget> City::getLastMonth() const {
    if (!hasLastMonth) return std::nullopt;
    return lastMonth;
}

Budget City::getThisMonth() const {
    Budget budget;
    budget.residentialIncome = monthResidentialIncome;
    budget.commercialIncome = monthCommercialIncome;
    budget.industrialIncome = monthIndustrialIncome;
    return budget;
}

int City::getMonthsInDebt() const {
    return monthsInDebt;
}

bool City::isBankrupt() const {
    return monthsInDebt >= monthsInDebtToGoBankrupt;
}

void City::distributePeople() {
    for (int i = 0; i < int(map.tiles.size()); ++i) {
        const std::size_t pos = std::size_t(shuffledTiles[i]);   // this tile's index (tiles are visited in shuffled order)
        Tile& tile = map.tiles[pos];
        const bool road = hasRoadAccess(pos);   // zones without a road nearby can't take people

        if (tile.tileType == TileType::RESIDENTIAL) {
            /* People move in from the pool (faster in nicer places), and the tile's population
             * changes with births and deaths */
            const double moveIn = road
                ? maxResidentsMovingInPerDay * (1.0 + moveInChangePerPoint * desirabilityScore(pos))
                : 0.0;
            distributePool(populationPool, tile, birthRate - deathRate, moveIn);
        }
        else if (tile.tileType == TileType::COMMERCIAL && road) {
            /* Hire people */
            if (randomBelow(100) < hireChancePercent * (1.0 - commercialTax))
                distributePool(employmentPool, tile, 0.00, maxWorkersHiredPerDay);
        }
        else if (tile.tileType == TileType::INDUSTRIAL && road) {
            /* Extract resources from the ground (more likely the bigger the city); once they
             * are used up, still make something now and then (as if importing) */
            if (map.resources[pos] > 0) {
                if (randomBelow(100) < population) {
                    ++tile.production;
                    --map.resources[pos];
                }
            }
            else if (randomBelow(depletedIndustryOneDayIn) == 0) {
                ++tile.production;
            }
            /* Hire people */
            if (randomBelow(100) < hireChancePercent * (1.0 - industrialTax))
                distributePool(employmentPool, tile, 0.0, maxWorkersHiredPerDay);
        }

        growZone(tile, pos);
    }
}

void City::growZone(Tile& tile, std::size_t pos) {
    /* A zone at its population limit, with a road nearby, has a small chance of growing a
     * building level (for homes, more likely in nicer places) */
    if ((tile.tileType == TileType::RESIDENTIAL ||
        tile.tileType == TileType::COMMERCIAL ||
        tile.tileType == TileType::INDUSTRIAL) &&
        tile.population == tile.maxPopPerLevel * (tile.tileVariant + 1) &&
        tile.tileVariant < tile.maxLevels &&
        hasRoadAccess(pos)) {

        double chance = zoneGrowthChance / (tile.tileVariant + 1);
        if (tile.tileType == TileType::RESIDENTIAL)
            chance *= std::max(0.0, 1.0 + growthChangePerPoint * desirabilityScore(pos));
        if (randomBelow(zoneGrowthRollRange) < chance) ++tile.tileVariant;
    }
}

void City::groupZonesByRegion() {
    /* Group the tiles the next two passes look at by region, in map order, so each zone
     * only walks the tiles in its own region instead of the whole map. The passes visit
     * the same tiles in the same order as scanning the whole map did, so the results are
     * the same. (Tile types and regions don't change during the day. Regions are always
     * >= 0: tileChanged() recomputes them on load and whenever tiles change.) */
    int maxRegion = 0;
    for (const Tile& tile : map.tiles) maxRegion = std::max(maxRegion, tile.region);

    /* Reuse the lists from the previous day */
    industryByRegion.resize(maxRegion + 1);
    industryAndHomesByRegion.resize(maxRegion + 1);
    for (auto& list : industryByRegion) list.clear();
    for (auto& list : industryAndHomesByRegion) list.clear();

    for (int pos = 0; pos < int(map.tiles.size()); ++pos) {
        const Tile& tile = map.tiles[pos];
        if (tile.tileType == TileType::INDUSTRIAL) {
            industryByRegion[tile.region].push_back(pos);
            industryAndHomesByRegion[tile.region].push_back(pos);
        }
        else if (tile.tileType == TileType::RESIDENTIAL) {
            industryAndHomesByRegion[tile.region].push_back(pos);
        }
    }
}

void City::manufacture() {
    for (int i = 0; i < map.tiles.size(); ++i) {
        Tile& tile = map.tiles[shuffledTiles[i]];

        if (tile.tileType == TileType::INDUSTRIAL) {
            int receivedResources = 0;
            /* Receive resources from smaller and connected zones (industry in the same region) */
            for (const int pos2 : industryByRegion[tile.region]) {
                Tile& tile2 = map.tiles[pos2];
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
}

City::Revenue City::trade() {
    Revenue revenue;

    for (int i = 0; i < map.tiles.size(); ++i) {
        Tile& tile = map.tiles[shuffledTiles[i]];

        if (tile.tileType == TileType::COMMERCIAL) {
            int receivedGoods = 0;
            double maxCustomers = 0.0;
            /* Buy goods from connected industry, and count connected residents as customers,
             * until the shop has all the goods it can take (industry and homes in the same
             * region, in map order: residents after that point are not counted) */
            for (const int pos2 : industryAndHomesByRegion[tile.region]) {
                Tile& tile2 = map.tiles[pos2];
                if (tile2.tileType == TileType::INDUSTRIAL && tile2.storedGoods > 0) {
                    while (tile2.storedGoods > 0 && receivedGoods != tile.tileVariant + 1) {
                        --tile2.storedGoods;
                        ++receivedGoods;
                        revenue.industrial += goodsPrice * (1.0 - industrialTax);
                    }
                }
                else if (tile2.tileType == TileType::RESIDENTIAL) {
                    maxCustomers += tile2.population;
                }
                if (receivedGoods == tile.tileVariant + 1) break;
            }
            /* Calculate the overall revenue for the tile */
            tile.production = float((receivedGoods * goodsPrice + randomBelow(shopRevenueNoise)) * (1.0 - commercialTax));

            /* It sells all of that if it has enough customers, less if it doesn't */
            revenue.commercial += tile.production * std::min(1.0, maxCustomers / customersPerShop);
        }
    }

    return revenue;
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
        TileType::INDUSTRIAL,   TileType::PARK
    };
}

void City::selectForPlacing(Vec2i start, Vec2i end, TileType type) {
    map.clearSelected();
    map.select(start, end, placementBlacklist(type));
}

int City::selectionCost(TileType type) const {
    return tileAtlas->at(type).cost * map.numSelected;
}

bool City::placeOnSelection(TileType type) {
    if (type == TileType::PARK && !parksUnlocked()) return false;
    const int cost = selectionCost(type);
    if (funds < cost) return false;

    bulldoze(tileAtlas->at(type));
    funds -= cost;
    tileChanged();
    return true;
}

void City::bulldoze(const Tile & tile) {
    // Replace the selected tiles on the map with the tile and
    // update populations etc accordingly 
    for (int pos = 0; pos < map.width * map.height; ++pos) {
        if (map.selected[pos] == 1) {
            if (map.tiles[pos].tileType == TileType::RESIDENTIAL) {
                populationPool += map.tiles[pos].population;
            }
            else if (map.tiles[pos].tileType == TileType::COMMERCIAL) {
                employmentPool += map.tiles[pos].population;
            }
            else if (map.tiles[pos].tileType == TileType::INDUSTRIAL) {
                employmentPool += map.tiles[pos].population;
            }
            map.tiles[pos] = tile;
        }
    }
}

int City::randomBelow(int n) {
    return std::uniform_int_distribution<int>(0, n - 1)(gen);
}

void City::shuffleTiles() {
    while (shuffledTiles.size() < map.tiles.size()) {
        shuffledTiles.push_back(0);
    }
    std::iota(shuffledTiles.begin(), shuffledTiles.end(), 0);   // tile indices 0 .. size-1
    std::shuffle(shuffledTiles.begin(), shuffledTiles.end(), gen);
}

void City::tileChanged() {
    map.updateDirection(TileType::ROAD);
    map.findConnectedRegions(
        {
            TileType::ROAD, TileType::RESIDENTIAL,
            TileType::COMMERCIAL, TileType::INDUSTRIAL
        });
    updateSurroundings();
    updateDemand();   // so the R/C/I meters respond to building straight away, even when paused
    updateProblems();
}

double City::getHomeless() const {
    return populationPool;
}

void City::setSpeed(GameSpeed newSpeed) {
    speed = newSpeed;
}

GameSpeed City::getSpeed() const {
    return speed;
}

GameDate City::date() const {
    return GameDate{
        day % daysPerMonth + 1,
        (day / daysPerMonth) % monthsPerYear + 1,
        day / (daysPerMonth * monthsPerYear) + 1 };
}

double City::getUnemployed() const {
    return employmentPool;
}

double City::distributePool(double& pool, Tile& tile, double rate, double maxMoving) {
    const double maxPop = double(tile.maxPopPerLevel) * (tile.tileVariant + 1);

    /* If there is room in the zone, move up to maxMoving people from the pool into the zone */
    if (pool > 0) {
        const double moving = std::max(0.0, std::min({ maxPop - tile.population, maxMoving, pool }));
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
