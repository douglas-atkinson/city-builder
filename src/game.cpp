#include <memory>
#include <iostream>
#include <SFML/Graphics.hpp>
#include <SFML/System.hpp>

#include "game.h"
#include "game_state.h"
#include "texture_manager.h"
#include "animation_handler.h"
#include "tile.h"

TextureManager Game::loadTextures() {
	// Only load textures here. Do not call getRef() or build sprites: references
	// would point into this local manager, which is moved into texmgr on return.
	TextureManager textures;
	textures.loadTexture("grass", "media/grass.png");
	textures.loadTexture("forest", "media/forest.png");
	textures.loadTexture("water", "media/water.png");
	textures.loadTexture("residential", "media/residential.png");
	textures.loadTexture("commercial", "media/commercial.png");
	textures.loadTexture("industrial", "media/industrial.png");
	textures.loadTexture("road", "media/road.png");
	textures.loadTexture("park", "media/park.png");
	textures.loadTexture("background", "media/background.png");
	return textures;
}

void Game::loadTiles() {
	const Animation staticAnim(0, 0, 1.0f);
	const Animation waterAnim(0, 3, 0.5f);   // 4 frames, half a second each

	// For each tile type: its game data (Tile: type, cost, max population per level,
	// max levels) and how it looks (TileArt: texture, height in tiles, one animation
	// per variant). Both maps are keyed by the tile's type. Tile has no default
	// constructor, so use insert_or_assign (not tileAtlas[...] = ...)
	auto add = [this](const Tile& tile, const TileArt& art) {
		tileAtlas.insert_or_assign(tile.tileType, tile);
		tileArt.insert_or_assign(tile.tileType, art);
	};

	add(Tile(TileType::GRASS, 50, 0, 1),
		{ &texmgr.getRef("grass"), 1, { staticAnim } });
	add(Tile(TileType::FOREST, 100, 0, 1),
		{ &texmgr.getRef("forest"), 1, { staticAnim } });
	add(Tile(TileType::WATER, 0, 0, 1),
		{ &texmgr.getRef("water"), 1, std::vector<Animation>(3, waterAnim) });
	add(Tile(TileType::RESIDENTIAL, 300, 50, 6),
		{ &texmgr.getRef("residential"), 2, std::vector<Animation>(6, staticAnim) });
	add(Tile(TileType::COMMERCIAL, 300, 50, 4),
		{ &texmgr.getRef("commercial"), 2, std::vector<Animation>(4, staticAnim) });
	add(Tile(TileType::INDUSTRIAL, 300, 50, 4),
		{ &texmgr.getRef("industrial"), 2, std::vector<Animation>(4, staticAnim) });
	add(Tile(TileType::ROAD, 100, 0, 1),
		{ &texmgr.getRef("road"), 1, std::vector<Animation>(11, staticAnim) });
	add(Tile(TileType::PARK, 200, 0, 1),
		{ &texmgr.getRef("park"), 1, { staticAnim } });
}

void Game::loadStyleSheets() {
	stylesheets["button"] = GuiStyle(&fonts.at("main_font"), 1,
		sf::Color(0xc6, 0xc6, 0xc6), sf::Color(0x94, 0x94, 0x94), sf::Color(0x00, 0x00, 0x00),
		sf::Color(0x61, 0x61, 0x61), sf::Color(0x94, 0x94, 0x94), sf::Color(0x00, 0x00, 0x00));
	stylesheets["text"] = GuiStyle(&fonts.at("main_font"), 0,
		sf::Color(0x00, 0x00, 0x00, 0x00), sf::Color(0x00, 0x00, 0x00), sf::Color(0xff, 0xff, 0xff),
		sf::Color(0x00, 0x00, 0x00, 0x00), sf::Color(0x00, 0x00, 0x00), sf::Color(0xff, 0x00, 0x00));
}

void Game::loadFonts() {
	if (!fonts["main_font"].openFromFile("media/font.ttf"))
		std::cerr << "Failed to load media/font.ttf\n";
}

void Game::pushState(std::unique_ptr<GameState> state) {
	states.push_back(std::move(state));
}

void Game::popState() {
	// The popped state may be the one that is currently running (e.g. popState()
	// called from its own handleInput()), so it is not deleted here. It is deleted
	// at the start of the next frame by deletePoppedStates().
	poppedStates.push_back(std::move(states.back()));
	states.pop_back();
}

void Game::deletePoppedStates() {
	poppedStates.clear();   // deletes them, in the order they were popped
}

void Game::changeState(std::unique_ptr<GameState> state) {
	if (!states.empty())
		popState();
	pushState(std::move(state));
}

GameState* Game::peekState() {
	if (states.empty()) return nullptr;
	return states.back().get();
}

void Game::fitBackground(sf::Vector2u windowSize) {
	background.setPosition({ 0.0f, 0.0f });
	const sf::Vector2u texSize = background.getTexture().getSize();
	if (texSize.x > 0 && texSize.y > 0) {   // texture failed to load: skip, avoids divide by zero
		background.setScale({
			float(windowSize.x) / float(texSize.x),
			float(windowSize.y) / float(texSize.y)
		});
	}
}

void Game::gameLoop() {
	sf::Clock clock;

	while (window.isOpen()) {
		sf::Time elapsed = clock.restart();
		float dt = elapsed.asSeconds();

		deletePoppedStates();

		// No states left: nothing to run, so close the window and end the loop
		if (peekState() == nullptr) {
			window.close();
			break;
		}
		peekState()->handleInput();
		if (peekState() == nullptr) continue;   // handleInput() popped the last state
		peekState()->update(dt);
		window.clear(sf::Color::Black);
		peekState()->draw();
		window.display();
	}
}

Game::Game()
	: window(sf::VideoMode({ 800, 600 }), "City Builder"),
	  texmgr(loadTextures()),                        // load every texture first...
	  background(texmgr.getRef("background")) // ...so the sprite can use one (texmgr is declared before background)
{
	window.setFramerateLimit(60);
	window.setKeyRepeatEnabled(false);   // holding a key gives one press (e.g. Space toggles pause once)
	loadTiles();
	loadFonts();          // fonts first: the style sheets point at them
	loadStyleSheets();
}

Game::~Game() {
	// Delete the states now (top of the stack first), while the window, textures, and
	// tiles they use still exist. (The state vectors are declared before those members,
	// so they would otherwise be destroyed after them.)
	while (!states.empty()) popState();
	deletePoppedStates();
}
