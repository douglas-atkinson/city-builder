#include <SFML/Graphics.hpp>
#include <string>
#include <map>
#include <vector>
#include <fstream>
#include <iostream>
#include <algorithm>

#include "map.h"
#include "tile.h"

void Map::depthfirstsearch(const std::vector<TileType>& whitelist, sf::Vector2i pos, int label) {
	if (pos.x < 0 || pos.x >= this->width) return;
	if (pos.y < 0 || pos.y >= this->height) return;
	if (this->tiles[pos.y * this->width + pos.x].region != 0) return;
	bool found = false;
	for (auto type : whitelist) {
		if (type == this->tiles[pos.y * this->width + pos.x].tileType) 	{
			found = true;
			break;
		}
	}
	if (!found) return;

	this->tiles[pos.y * this->width + pos.x].region = label;

	depthfirstsearch(whitelist, pos + sf::Vector2i(-1, 0), label);
	depthfirstsearch(whitelist, pos + sf::Vector2i(0, 1), label);
	depthfirstsearch(whitelist, pos + sf::Vector2i(1, 0), label);
	depthfirstsearch(whitelist, pos + sf::Vector2i(0, -1), label);
}

void Map::select(sf::Vector2i start, sf::Vector2i end, std::vector<TileType> blacklist) {
	// Swap coordinates if necessary
	if (end.y < start.y) std::swap(start.y, end.y);
	if (end.x < start.x) std::swap(start.x, end.x);

	// Clamp in range
	if (end.x >= this->width)		end.x = this->width - 1;
	else if (end.x < 0)				end.x = 0;
	if (end.y >= this->height)		end.y = this->height - 1;
	else if (end.y < 0)				end.y = 0;
	if (start.x >= this->width)		start.x = this->width - 1;
	else if (start.x < 0)			start.x = 0;
	if (start.y >= this->height)	start.y = this->height - 1;
	else if (start.y < 0)			start.y = 0;

	for (int y = start.y; y <= end.y; ++y) {
		for (int x = start.x; x <= end.x; ++x) {
			// Check if the tile type is in the blacklist. If it is,
			// mark it as invalid, otherwise select it
			this->selected[y * this->width + x] = 1;
			++this->numSelected;
			for (auto type : blacklist) {
				if (this->tiles[y * this->width + x].tileType == type) {
					this->selected[y * this->width + x] = 2;
					--this->numSelected;
					break;
				}
			}
		}
	}
}

void Map::clearSelected() {
	for (auto& tile : this->selected) tile = 0;
	this->numSelected = 0;
}

void Map::load(const std::string& filename, int width, int height, const TileAtlas& tileAtlas) {
	/* Start from an empty map, so a failed load (or loading twice) never leaves stale tiles */
	this->tiles.clear();
	this->resources.clear();
	this->selected.clear();
	this->width = 0;
	this->height = 0;

	std::ifstream inputFile;
	inputFile.open(filename, std::ios::in | std::ios::binary);
	if (!inputFile) {
		std::cerr << "Failed to open map file \"" << filename << "\"\n";
		return;   // leave the map empty (0 x 0), so draw() has nothing to draw
	}

	this->width = width;
	this->height = height;

	for (int pos = 0; pos < this->width * this->height; ++pos) {
		this->resources.push_back(255);
		this->selected.push_back(0);

		TileType tileType = TileType::VOID;   // stays VOID (grass) if the read fails
		inputFile.read((char*)&tileType, sizeof(int));

		/* Copy the prototype tile for this type. VOID, and any value with no prototype
		 * (e.g. a corrupt file), load as grass. */
		const auto prototype = tileAtlas.find(tileType);
		this->tiles.push_back(prototype != tileAtlas.end() ? prototype->second : tileAtlas.at(TileType::GRASS));

		Tile& tile = this->tiles.back();
		inputFile.read((char*)&tile.tileVariant, sizeof(int));
		inputFile.read((char*)&tile.region, sizeof(int));
		inputFile.read((char*)&tile.population, sizeof(double));
		inputFile.read((char*)&tile.storedGoods, sizeof(float));
	}

	if (!inputFile) {
		std::cerr << "Map file \"" << filename << "\" is shorter than " << width << " x " << height
			<< " tiles; missing tiles were filled with grass\n";
	}

	inputFile.close();
}

bool Map::save(const std::string & filename) {
	std::ofstream outputFile;
	outputFile.open(filename, std::ios::out | std::ios::binary);
	if (!outputFile) {
		std::cerr << "Failed to open map file \"" << filename << "\" for writing\n";
		return false;
	}

	for (const auto& tile : this->tiles) {
		outputFile.write((const char*)&tile.tileType, sizeof(int));
		outputFile.write((const char*)&tile.tileVariant, sizeof(int));
		outputFile.write((const char*)&tile.region, sizeof(int));
		outputFile.write((const char*)&tile.population, sizeof(double));
		outputFile.write((const char*)&tile.storedGoods, sizeof(float));
	}

	outputFile.close();
	if (!outputFile) {
		std::cerr << "Failed to write map file \"" << filename << "\"\n";
		return false;
	}
	return true;
}

sf::Vector2f Map::tileToWorld(int x, int y) const {
	return sf::Vector2f(
		float((x - y) * this->tileSize + this->width * this->tileSize),
		(x + y) * this->tileSize * 0.5f);
}

sf::Vector2i Map::worldToTile(sf::Vector2f world) const {
	// Inverse of tileToWorld(), offset by half a tile so the result is the tile under the
	// point rather than the nearest corner. Converting to int truncates towards zero.
	const double x = world.y / this->tileSize + world.x / (2 * this->tileSize) - this->width * 0.5 - 0.5;
	const double y = world.y / this->tileSize - world.x / (2 * this->tileSize) + this->width * 0.5 + 0.5;
	return sf::Vector2i(int(x), int(y));
}

void Map::draw(sf::RenderWindow & window, float dt) {
	for (int y = 0; y < this->height; ++y) {
		for (int x = 0; x < this->width; ++x) {
			/* Set the position of the tile in the 2d world */
			this->tiles[y * this->width + x].sprite.setPosition(this->tileToWorld(x, y));

			/* Change the colour if the tile is selected */
			if (this->selected[y * this->width + x]) {
				this->tiles[y * this->width + x].sprite.setColor(sf::Color(0x7d, 0x7d, 0x7d));
			}
			else {
				this->tiles[y * this->width + x].sprite.setColor(sf::Color(0xff, 0xff, 0xff));
			}

			/* Draw the tile */
			this->tiles[y * this->width + x].draw(window, dt);
		}
	}
}

void Map::findConnectedRegions(const std::vector<TileType>& whitelist) {
	int regions = 1;

	for (auto& tile : this->tiles) tile.region = 0;

	for (int y = 0; y < this->height; ++y) {
		for (int x = 0; x < this->width; ++x) {
			bool found = false;
			for (auto type : whitelist) {
				if (type == this->tiles[y * this->width + x].tileType) {
					found = true;
					break;
				}
			}
			if (this->tiles[y * this->width + x].region == 0 && found) {
				depthfirstsearch(whitelist, sf::Vector2i(x, y), regions++);
			}
		}
	}
	this->numRegions = regions;
}

void Map::updateDirection(TileType tileType) {
	for (int y = 0; y < this->height; ++y) {
		for (int x = 0; x < this->width; ++x) {
			int pos = y * this->width + x;

			if (this->tiles[pos].tileType != tileType) continue;

			bool adjacentTiles[3][3] = { {0,0,0},{0,0,0},{0,0,0} };

			/* Check for adjacent tiles of the same type */
			if (x > 0 && y > 0)
				adjacentTiles[0][0] = (this->tiles[(y - 1) * this->width + (x - 1)].tileType == tileType);
			if (y > 0)
				adjacentTiles[0][1] = (this->tiles[(y - 1) * this->width + (x)].tileType == tileType);
			if (x < this->width - 1 && y > 0)
				adjacentTiles[0][2] = (this->tiles[(y - 1) * this->width + (x + 1)].tileType == tileType);
			if (x > 0)
				adjacentTiles[1][0] = (this->tiles[(y)*this->width + (x - 1)].tileType == tileType);
			if (x < width - 1)
				adjacentTiles[1][2] = (this->tiles[(y)*this->width + (x + 1)].tileType == tileType);
			if (x > 0 && y < this->height - 1)
				adjacentTiles[2][0] = (this->tiles[(y + 1) * this->width + (x - 1)].tileType == tileType);
			if (y < this->height - 1)
				adjacentTiles[2][1] = (this->tiles[(y + 1) * this->width + (x)].tileType == tileType);
			if (x < this->width - 1 && y < this->height - 1)
				adjacentTiles[2][2] = (this->tiles[(y + 1) * this->width + (x + 1)].tileType == tileType);

			/* Change the tile variant depending on the tile position */
			if (adjacentTiles[1][0] && adjacentTiles[1][2] && adjacentTiles[0][1] && adjacentTiles[2][1])
				this->tiles[pos].tileVariant = 2;
			else if (adjacentTiles[1][0] && adjacentTiles[1][2] && adjacentTiles[0][1])
				this->tiles[pos].tileVariant = 7;
			else if (adjacentTiles[1][0] && adjacentTiles[1][2] && adjacentTiles[2][1])
				this->tiles[pos].tileVariant = 8;
			else if (adjacentTiles[0][1] && adjacentTiles[2][1] && adjacentTiles[1][0])
				this->tiles[pos].tileVariant = 9;
			else if (adjacentTiles[0][1] && adjacentTiles[2][1] && adjacentTiles[1][2])
				this->tiles[pos].tileVariant = 10;
			else if (adjacentTiles[1][0] && adjacentTiles[1][2])
				this->tiles[pos].tileVariant = 0;
			else if (adjacentTiles[0][1] && adjacentTiles[2][1])
				this->tiles[pos].tileVariant = 1;
			else if (adjacentTiles[2][1] && adjacentTiles[1][0])
				this->tiles[pos].tileVariant = 3;
			else if (adjacentTiles[0][1] && adjacentTiles[1][2])
				this->tiles[pos].tileVariant = 4;
			else if (adjacentTiles[1][0] && adjacentTiles[0][1])
				this->tiles[pos].tileVariant = 5;
			else if (adjacentTiles[2][1] && adjacentTiles[1][2])
				this->tiles[pos].tileVariant = 6;
			else if (adjacentTiles[1][0])
				this->tiles[pos].tileVariant = 0;
			else if (adjacentTiles[1][2])
				this->tiles[pos].tileVariant = 0;
			else if (adjacentTiles[0][1])
				this->tiles[pos].tileVariant = 1;
			else if (adjacentTiles[2][1])
				this->tiles[pos].tileVariant = 1;
		}
	}
}

Map::Map()
	: width(0), height(0), tileSize(8), numRegions(1), numSelected(0)
{}

Map::Map(const std::string & filename, int width, int height, const TileAtlas& tileAtlas)
	: Map()   // initialize every member first; load() then sets width, height and tiles
{
	load(filename, width, height, tileAtlas);
}
