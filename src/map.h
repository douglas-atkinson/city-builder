#ifndef MAP_H
#define MAP_H

#include <SFML/System/Vector2.hpp>   // sf::Vector2i / sf::Vector2f only; Map does no drawing

#include <string>
#include <map>
#include <vector>

#include "tile.h"

class Map {
private:
	// Give label to the tile at index start and every whitelisted tile connected to it
	// (through left/right/up/down neighbours) that isn't in a region yet
	void labelRegion(const std::vector<TileType>& whitelist, int start, int label);

public:
	int width;
	int height;

	std::vector<Tile> tiles;

	/* Resource map */
	std::vector<int> resources;

	int tileSize;

	/* Number of transport region labels used + 1 (labels start at 1; 0 = not in a region) */
	int numRegions;

	/* 0 = Deselected, 1 = Selected, 2 = Invalid */
	std::vector<char> selected;
	int numSelected;

	// Select the tiles within the bounds
	void select(sf::Vector2i start, sf::Vector2i end, std::vector < TileType> blacklist);

	// Deselect all tiles
	void clearSelected();

	// Load map from disk
	void load(const std::string& filename, int mapWidth, int mapHeight, const TileAtlas& tileAtlas);

	// Save map to disk
	bool save(const std::string& filename);   // returns false (and prints why) on failure

	/* Isometric projection between map tile coordinates and world (gameView) coordinates.
	 * Tile (x, y) is drawn with its top-left corner at tileToWorld(x, y); the map is a
	 * diamond with tile (0, 0) at the top. worldToTile() is the inverse: it gives the
	 * tile under a world position (possibly off the map, so callers clamp). */
	sf::Vector2f tileToWorld(int x, int y) const;
	sf::Vector2i worldToTile(sf::Vector2f world) const;

	// Label connected groups of whitelisted tiles: tiles in the same group get the same
	// Tile::region (1, 2, ...); all other tiles get 0
	void findConnectedRegions(const std::vector<TileType>& whitelist);

	// Update the direction of directional tiles so that they face the correct way
	// Used to orient roads, pylons, rivers, etc
	void updateDirection(TileType tileType);

	Map();

	Map(const std::string& filename, int width, int height, const TileAtlas& tileAtlas);
};


#endif // MAP_H