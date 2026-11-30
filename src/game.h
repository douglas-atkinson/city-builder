#ifndef GAME_H
#define GAME_H

#include <map>
#include <memory>
#include <vector>
#include <string>
#include <SFML/Graphics.hpp>

#include "texture_manager.h"
#include "tile.h"
#include "map_renderer.h"
#include "gui.h"

class GameState;

class Game {
private:
	static TextureManager loadTextures();
	void loadTiles();
	void loadStyleSheets();
	void loadFonts();

	/* The state stack (back() is the running state). Game owns its states. */
	std::vector<std::unique_ptr<GameState>> states;

	/* States removed by popState(), deleted at the start of the next frame */
	std::vector<std::unique_ptr<GameState>> poppedStates;
	void deletePoppedStates();

public:
	const static int tileSize = 8;

	sf::RenderWindow window;
	TextureManager texmgr;     // must be declared before background
	sf::Sprite background;

	TileAtlas tileAtlas;       // game data for each tile type
	TileArtAtlas tileArt;      // how each tile type looks (used by MapRenderer)
	std::map<std::string, GuiStyle> stylesheets;
	std::map<std::string, sf::Font> fonts;

	/* Make state the running state, on top of the current one; Game takes ownership */
	void pushState(std::unique_ptr<GameState> state);
	/* Remove the running state (it is deleted at the start of the next frame) */
	void popState();
	/* Replace the running state with state */
	void changeState(std::unique_ptr<GameState> state);
	/* The running state, or nullptr if there is none (Game still owns it) */
	GameState* peekState();

	/* Stretch the background over a window of this size. States draw it in a view whose
	 * top-left is (0, 0) and whose units are window pixels; call this when the window resizes */
	void fitBackground(sf::Vector2u windowSize);

	void gameLoop();

	Game();
	virtual ~Game();
};


#endif /* GAME_H */
