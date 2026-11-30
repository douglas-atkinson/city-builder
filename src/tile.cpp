#include <string>

#include "tile.h"

Tile::Tile(const TileType tileType, const int cost, const int maxPopPerLevel, const int maxLevels)
    : tileType(tileType),
      tileVariant(0),
      region(0),
      cost(cost),
      population(0),
      maxPopPerLevel(maxPopPerLevel),
      maxLevels(maxLevels),
      production(0),
      storedGoods(0)
{}

std::string tileTypeToStr(TileType type) {
    switch (type) {
    default:
    case TileType::VOID:				return "Void";
    case TileType::GRASS:				return "Flatten";
    case TileType::FOREST:				return "Forest";
    case TileType::WATER:				return "Water";
    case TileType::RESIDENTIAL:			return "Residential Zone";
    case TileType::COMMERCIAL:			return "Commercial Zone";
    case TileType::INDUSTRIAL:			return "Industrial Zone";
    case TileType::ROAD:				return "Road";
    }
}
