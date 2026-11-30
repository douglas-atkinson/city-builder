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
