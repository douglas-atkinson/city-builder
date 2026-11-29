#include <SFML/Graphics.hpp>
#include <string>
#include <map>
#include <vector>
#include <fstream>
#include <iostream>
#include <algorithm>

#include "map.h"
#include "tile.h"

void Map::depthfirstsearch(std::vector<TileType>& whitelist, sf::Vector2i pos, 
	int label, int regionType) {
	if (pos.x < 0 || pos.x >= this->width) return;
	if (pos.y < 0 || pos.y >= this->height) return;
	if (this->tiles[pos.y * this->width + pos.x].regions[regionType] != 0) return;
	bool found = false;
	for (auto type : whitelist) {
		if (type == this->tiles[pos.y * this->width + pos.x].tileType) 	{
			found = true;
			break;
		}
	}
	if (!found) return;

	this->tiles[pos.y * this->width + pos.x].regions[regionType] = label;

	depthfirstsearch(whitelist, pos + sf::Vector2i(-1, 0), label, regionType);
	depthfirstsearch(whitelist, pos + sf::Vector2i(0, 1), label, regionType);
	depthfirstsearch(whitelist, pos + sf::Vector2i(1, 0), label, regionType);
	depthfirstsearch(whitelist, pos + sf::Vector2i(0, -1), label, regionType);
}

void Map::select(sf::Vector2i start, sf::Vector2i end, std::vector<TileType> blacklist) {
	// Swap coordinates if necessary
	if (end.y < start.y) std::swap(start.y, end.y);
	if (end.x < start.x) std::swap(start.x, end.x);

	// Clamp in range (compare as int: width/height are unsigned, and a negative
	// coordinate would otherwise convert to a huge value and clamp to the far edge)
	const int w = int(this->width);
	const int h = int(this->height);
	if (end.x >= w)			end.x = w - 1;
	else if (end.x < 0)		end.x = 0;
	if (end.y >= h)			end.y = h - 1;
	else if (end.y < 0)		end.y = 0;
	if (start.x >= w)		start.x = w - 1;
	else if (start.x < 0)	start.x = 0;
	if (start.y >= h)		start.y = h - 1;
	else if (start.y < 0)	start.y = 0;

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

void Map::load(const std::string& filename, unsigned int width, unsigned int height,
	std::map<std::string, Tile>& tileAtlas) {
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
		switch (tileType) {
		default:
		case TileType::VOID:
		case TileType::GRASS:
			this->tiles.push_back(tileAtlas.at("grass"));
			break;
		case TileType::FOREST:
			this->tiles.push_back(tileAtlas.at("forest"));
			break;
		case TileType::WATER:
			this->tiles.push_back(tileAtlas.at("water"));
			break;
		case TileType::RESIDENTIAL:
			this->tiles.push_back(tileAtlas.at("residential"));
			break;
		case TileType::COMMERCIAL:
			this->tiles.push_back(tileAtlas.at("commercial"));
			break;
		case TileType::INDUSTRIAL:
			this->tiles.push_back(tileAtlas.at("industrial"));
			break;
		case TileType::ROAD:
			this->tiles.push_back(tileAtlas.at("road"));
			break;
		}
		Tile& tile = this->tiles.back();
		inputFile.read((char*)&tile.tileVariant, sizeof(int));
		inputFile.read((char*)&tile.regions, sizeof(int) * 1);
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
		outputFile.write((const char*)&tile.regions, sizeof(int) * 1);   // regions has 1 entry; must match load()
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

void Map::draw(sf::RenderWindow & window, float dt) {
	for (int y = 0; y < this->height; ++y) {
		for (int x = 0; x < this->width; ++x) {
			/* Set the position of the tile in the 2d world */
			sf::Vector2f pos;
			pos.x = (x - y) * this->tileSize + this->width * this->tileSize;
			pos.y = (x + y) * this->tileSize * 0.5;
			this->tiles[y * this->width + x].sprite.setPosition(pos);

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

void Map::findConnectedRegions(std::vector<TileType> whitelist, int regionType) {
	int regions = 1;

	for (auto& tile : this->tiles) tile.regions[regionType] = 0;

	for (int y = 0; y < this->height; ++y) {
		for (int x = 0; x < this->width; ++x) {
			bool found = false;
			for (auto type : whitelist) {
				if (type == this->tiles[y * this->width + x].tileType) {
					found = true;
					break;
				}
			}
			if (this->tiles[y * this->width + x].regions[regionType] == 0 && found) {
				depthfirstsearch(whitelist, sf::Vector2i(x, y), regions++, regionType);
			}
		}
	}
	this->numRegions[regionType] = regions;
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
	: width(0), height(0), tileSize(8), numRegions{ 1 }, numSelected(0)
{}

Map::Map(const std::string & filename, unsigned int width, unsigned int height,
	std::map<std::string, Tile>&tileAtlas)
	: Map()   // initialize every member first; load() then sets width, height and tiles
{
	load(filename, width, height, tileAtlas);
}
