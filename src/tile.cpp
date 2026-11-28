#include <SFML/Graphics.hpp>
#include <cstdlib>
#include <string>

#include "animation_handler.h"
#include "tile.h"

Tile::Tile(
    const unsigned int tileSize, const unsigned int height, sf::Texture& texture,
    const std::vector<Animation>& animations, const TileType tileType,
    const unsigned int cost, const unsigned int maxPopPerLevel, const unsigned int maxLevels
)
    : animHandler(sf::IntRect({ 0, 0 }, { static_cast<int>(tileSize * 2), static_cast<int>(tileSize * height) })),
      sprite(texture),
      tileType(tileType),
      tileVariant(0),
      regions{ 0 },
      cost(cost),
      population(0),
      maxPopPerLevel(maxPopPerLevel),
      maxLevels(maxLevels),
      production(0),
      storedGoods(0)
{
    this->sprite.setOrigin(sf::Vector2f(0.0f, tileSize * (height - 1)));
    for (const auto& animation : animations)
    {
        this->animHandler.addAnim(animation);
    }
}

void Tile::draw(sf::RenderWindow& window, float dt) {
    /* Change the sprite to reflect the tile variant */
    this->animHandler.changeAnim(this->tileVariant);

    /* Update the animation */
    this->animHandler.update(dt);

    /* Update the sprite */
    this->sprite.setTextureRect(this->animHandler.bounds);

    /* Draw the tile */
    window.draw(this->sprite);
}

void Tile::update() {
    // If the population is at the maximum value for the tile,
    // there is a small chance that the tile will increase its
    // building stage
    if ((this->tileType == TileType::RESIDENTIAL ||
        this->tileType == TileType::COMMERCIAL ||
        this->tileType == TileType::INDUSTRIAL) &&
        this->population == this->maxPopPerLevel * (this->tileVariant + 1) &&
        this->tileVariant < this->maxLevels) {

        if (rand() % int(1e4) < 1e2 / (this->tileVariant + 1)) ++this->tileVariant;
    }
}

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
