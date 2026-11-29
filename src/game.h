#ifndef GAME_H
#define GAME_H

#include <stack>
#include <map>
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

	/* States removed by popState(), deleted at the start of the next frame */
	std::vector<GameState*> poppedStates;
	void deletePoppedStates();

public:
	const static int tileSize = 8;

	std::stack<GameState*> states;

	sf::RenderWindow window;
	TextureManager texmgr;     // must be declared before background
	sf::Sprite background;

	TileAtlas tileAtlas;       // game data for each tile type
	TileArtAtlas tileArt;      // how each tile type looks (used by MapRenderer)
	std::map<std::string, GuiStyle> stylesheets;
	std::map<std::string, sf::Font> fonts;

	void pushState(GameState* state);
	void popState();
	void changeState(GameState* state);
	GameState* peekState();

	void gameLoop();

	Game();
	virtual ~Game();
};


#endif /* GAME_H */
