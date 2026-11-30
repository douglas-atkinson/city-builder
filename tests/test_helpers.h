#ifndef TEST_HELPERS_H
#define TEST_HELPERS_H

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>
#include <string>

#include "map.h"
#include "tile.h"

/* The same tile types, costs, and limits as the game (Game::loadTiles) */
inline TileAtlas makeAtlas() {
	TileAtlas atlas;
	auto add = [&](const Tile& tile) { atlas.insert_or_assign(tile.tileType, tile); };
	add(Tile(TileType::GRASS, 50, 0, 1));
	add(Tile(TileType::FOREST, 100, 0, 1));
	add(Tile(TileType::WATER, 0, 0, 1));
	add(Tile(TileType::RESIDENTIAL, 300, 50, 6));
	add(Tile(TileType::COMMERCIAL, 300, 50, 4));
	add(Tile(TileType::INDUSTRIAL, 300, 50, 4));
	add(Tile(TileType::ROAD, 100, 0, 1));
	add(Tile(TileType::PARK, 200, 0, 1));
	return atlas;
}

/* A width x height map filled with one tile type (built directly, without a file) */
inline Map makeMap(const TileAtlas& atlas, int width, int height, TileType fill = TileType::GRASS) {
	Map map;
	map.width = width;
	map.height = height;
	map.tiles.assign(width * height, atlas.at(fill));
	map.resources.assign(width * height, 255);
	map.selected.assign(width * height, 0);
	return map;
}

inline Tile& tileAt(Map& map, int x, int y) { return map.tiles[y * map.width + x]; }

inline void setTile(Map& map, const TileAtlas& atlas, int x, int y, TileType type) {
	tileAt(map, x, y) = atlas.at(type);
}

inline void writeText(const std::filesystem::path& path, const std::string& text) {
	std::ofstream(path) << text;
}

inline std::string readText(const std::filesystem::path& path) {
	std::ifstream file(path);
	std::stringstream text;
	text << file.rdbuf();
	return text.str();
}

/* A test that runs in its own empty temporary folder (with a media/ subfolder), so it can
 * read and write city files without touching the real ones */
class TempFolderTest : public ::testing::Test {
protected:
	std::filesystem::path previousFolder;
	std::filesystem::path folder;

	void SetUp() override {
		previousFolder = std::filesystem::current_path();
		folder = std::filesystem::temp_directory_path() /
			("citybuilder_test_" + std::to_string(std::random_device{}()));
		std::filesystem::create_directories(folder / "media");
		std::filesystem::current_path(folder);
	}

	void TearDown() override {
		std::filesystem::current_path(previousFolder);
		std::error_code ignored;
		std::filesystem::remove_all(folder, ignored);
	}
};

#endif /* TEST_HELPERS_H */
