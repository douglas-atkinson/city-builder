#ifndef TEXTURE_MANAGER_H
#define TEXTURE_MANAGER_H

#include <SFML/Graphics/Texture.hpp>
#include <string>
#include <map>

class TextureManager {
private:
	/* Array of textures used */
	std::map<std::string, sf::Texture> textures;

public:
	/* Add a texture from a file */
	void loadTexture(const std::string& name, const std::string& filename);

	/* Translate an id into a reference */
	sf::Texture& getRef(const std::string& texture);

	TextureManager();
};

#endif /* TEXTURE_MANAGER_H */
