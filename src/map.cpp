#include <SFML/System/Vector2.hpp>   // sf::Vector2i / sf::Vector2f only; Map does no drawing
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
		return;   // leave the map empty (0 x 0), so there is nothing to draw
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
	/* The variant (sprite sheet row) for each combination of neighbours of the same type,
	 * indexed by left (1) + right (2) + up (4) + down (8), where left/right are x - 1 / x + 1
	 * and up/down are y - 1 / y + 1 in map coordinates. -1: no neighbours, keep the variant.
	 *   0: straight along x    1: straight along y    2: crossroads
	 *   3-6: corners (left+down, right+up, left+up, right+down)
	 *   7-10: T-junctions (missing down, missing up, missing right, missing left) */
	static const int variantFor[16] = {
		-1,  0,  0,  0,     // none, left, right, left+right
		 1,  5,  4,  7,     // up, +left, +right, +left+right
		 1,  3,  6,  8,     // down, +left, +right, +left+right
		 1,  9, 10,  2      // up+down, +left, +right, all four
	};

	auto sameType = [&](int x, int y) {
		return x >= 0 && x < this->width && y >= 0 && y < this->height
			&& this->tiles[y * this->width + x].tileType == tileType;
	};

	for (int y = 0; y < this->height; ++y) {
		for (int x = 0; x < this->width; ++x) {
			Tile& tile = this->tiles[y * this->width + x];
			if (tile.tileType != tileType) continue;

			const int neighbours = (sameType(x - 1, y) ? 1 : 0) | (sameType(x + 1, y) ? 2 : 0)
			                     | (sameType(x, y - 1) ? 4 : 0) | (sameType(x, y + 1) ? 8 : 0);
			if (variantFor[neighbours] >= 0) tile.tileVariant = variantFor[neighbours];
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
