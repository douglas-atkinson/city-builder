#include <SFML/Graphics.hpp>
#include <map>
#include <string>

#include "texture_manager.h"

TextureManager::TextureManager() = default;

void TextureManager::loadTexture(const std::string& name, const std::string& filename) {
	/* Load the texture */
	sf::Texture tex;
	if (!tex.loadFromFile(filename)) {
		// SFML already prints the reason to sf::err(). The empty texture is still
		// stored so getRef() works; code that divides by its size must check for 0.
	}

	/* Add it to the list of textures */
	this->textures[name] = tex;
}

sf::Texture& TextureManager::getRef(const std::string & texture) {
	return this->textures.at(texture);
}
