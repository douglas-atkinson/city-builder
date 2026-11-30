#include <SFML/System/Vector2.hpp>   // sf::Vector2i / sf::Vector2f only; Map does no drawing
#include <string>
#include <map>
#include <vector>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <type_traits>

#include "map.h"
#include "tile.h"

/* Resources in the ground under each tile when a map is loaded (industry extracts them) */
static constexpr int initialResources = 255;

/* --- The map file: raw binary, no header, one 24-byte record per tile, row by row ---
 *   tile type (int), variant (int), region (int), population (double), stored goods (float)
 * in native byte order (little-endian on x86/x64). */
static_assert(sizeof(int) == 4 && sizeof(float) == 4 && sizeof(double) == 8,
	"the map file format assumes 4-byte int and float and 8-byte double");

/* Read / write one value in the map file's format (its raw bytes) */
template <typename T>
static void readValue(std::istream& in, T& value) {
	static_assert(std::is_trivially_copyable_v<T>);
	in.read(reinterpret_cast<char*>(&value), sizeof(T));
}

template <typename T>
static void writeValue(std::ostream& out, const T& value) {
	static_assert(std::is_trivially_copyable_v<T>);
	out.write(reinterpret_cast<const char*>(&value), sizeof(T));
}

static bool isWhitelisted(const std::vector<TileType>& whitelist, TileType type) {
	return std::find(whitelist.begin(), whitelist.end(), type) != whitelist.end();
}

void Map::labelRegion(const std::vector<TileType>& whitelist, int start, int label) {
	/* Flood fill with an explicit stack (not recursion, which could run out of stack on a
	 * large connected area). Tiles are labelled when pushed, so each is pushed only once. */
	std::vector<int> stack{ start };
	this->tiles[start].region = label;

	while (!stack.empty()) {
		const int pos = stack.back();
		stack.pop_back();
		const int x = pos % this->width;
		const int y = pos / this->width;

		/* The four neighbours: left, down, right, up */
		const sf::Vector2i neighbours[] = { { x - 1, y }, { x, y + 1 }, { x + 1, y }, { x, y - 1 } };
		for (const sf::Vector2i n : neighbours) {
			if (n.x < 0 || n.x >= this->width || n.y < 0 || n.y >= this->height) continue;
			Tile& tile = this->tiles[n.y * this->width + n.x];
			if (tile.region != 0 || !isWhitelisted(whitelist, tile.tileType)) continue;
			tile.region = label;
			stack.push_back(n.y * this->width + n.x);
		}
	}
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
		this->resources.push_back(initialResources);
		this->selected.push_back(0);

		int type = int(TileType::VOID);   // stays VOID (grass) if the read fails
		readValue(inputFile, type);
		const TileType tileType = TileType(type);

		/* Copy the prototype tile for this type. VOID, and any value with no prototype
		 * (e.g. a corrupt file), load as grass. */
		const auto prototype = tileAtlas.find(tileType);
		this->tiles.push_back(prototype != tileAtlas.end() ? prototype->second : tileAtlas.at(TileType::GRASS));

		Tile& tile = this->tiles.back();
		readValue(inputFile, tile.tileVariant);
		readValue(inputFile, tile.region);
		readValue(inputFile, tile.population);
		readValue(inputFile, tile.storedGoods);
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
		writeValue(outputFile, int(tile.tileType));
		writeValue(outputFile, tile.tileVariant);
		writeValue(outputFile, tile.region);
		writeValue(outputFile, tile.population);
		writeValue(outputFile, tile.storedGoods);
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

	/* Scanning row by row, each whitelisted tile not yet in a region starts a new one.
	 * (So a region's label depends only on where it is first met in this scan.) */
	for (int pos = 0; pos < int(this->tiles.size()); ++pos) {
		const Tile& tile = this->tiles[pos];
		if (tile.region == 0 && isWhitelisted(whitelist, tile.tileType)) {
			labelRegion(whitelist, pos, regions++);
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
