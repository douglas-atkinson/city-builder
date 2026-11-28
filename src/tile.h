#ifndef TILE_H
#define TILE_H

#include <SFML/Graphics.hpp>
#include <string>
#include <vector>

#include "animation_handler.h"

enum class TileType { VOID, GRASS, FOREST, WATER, RESIDENTIAL, COMMERCIAL, INDUSTRIAL, ROAD };

std::string tileTypeToStr(TileType type);

class Tile {
public:
	AnimationHandler animHandler;
	sf::Sprite sprite;

	TileType tileType;

	/* Tile variant, allowing for different looking versions of the same tile */
	int tileVariant;

	/* Region IDs of the tile, tiles in the same region are connected */
	/* First is for transport */
	unsigned int regions[1];

	/* Placement cost of the tile */
	unsigned int cost;

	// Current residents / employees
	double population;
	// Maximum population per growth stage / tile variant
	unsigned int maxPopPerLevel;
	// Maximum number of building levels
	unsigned int maxLevels;
	// Production output per customer/worker per day, either monetary or goods
	float production;
	// Goods stored
	float storedGoods;

	Tile(
		const unsigned int tileSize, const unsigned int height, sf::Texture& texture,
		const std::vector<Animation>& animations, const TileType tileType,
		const unsigned int cost, const unsigned int maxPopPerLevel, const unsigned int maxLevels
	);

	void draw(sf::RenderWindow& window, float dt);

	void update();

	/* Return a string containing the display cost of the tile */
	std::string getCost() {
		return std::to_string(this->cost);
	}
};



#endif /* TILE_H */
