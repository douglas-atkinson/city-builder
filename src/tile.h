#ifndef TILE_H
#define TILE_H

#include <map>

/* Game data for one map tile. No SFML or display text here: how a tile type looks
 * (texture, animations) is in TileArt (map_renderer.h), MapRenderer draws the map, and
 * the editor names tile types for its menu and info bar. */

/* (The values are stored in map files, so new types go at the end) */
enum class TileType { VOID, GRASS, FOREST, WATER, RESIDENTIAL, COMMERCIAL, INDUSTRIAL, ROAD, PARK };

class Tile;

/* One prototype Tile per tile type; map tiles are copies of these */
using TileAtlas = std::map<TileType, Tile>;

class Tile {
public:
	TileType tileType;

	/* Tile variant, allowing for different looking versions of the same tile:
	 * the building level of a zone, or the direction of a road. Selects the row of
	 * the tile's sprite sheet. */
	int tileVariant;

	/* Transport region ID: tiles with the same (non-zero) region are connected by roads/zones */
	int region;

	/* Placement cost of the tile */
	int cost;

	// Current residents / employees
	double population;
	// Maximum population per growth stage / tile variant
	int maxPopPerLevel;
	// Maximum number of building levels
	int maxLevels;
	// Production output per customer/worker per day, either monetary or goods
	float production;
	// Goods stored
	float storedGoods;

	Tile(const TileType tileType, const int cost, const int maxPopPerLevel, const int maxLevels);
};

#endif /* TILE_H */
