#include <stack>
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
	textures.loadTexture("background", "media/background.png");
	return textures;
}

void Game::loadTiles() {
	Animation staticAnim(0, 0, 1.0f);
	// Tile has no default constructor, so use insert_or_assign (not tileAtlas[...] = ...)
	this->tileAtlas.insert_or_assign("grass",
		Tile(this->tileSize, 1, texmgr.getRef("grass"),
			{ staticAnim },
			TileType::GRASS, 50, 0, 1));
	this->tileAtlas.insert_or_assign("forest", 
		Tile(this->tileSize, 1, texmgr.getRef("forest"),
		{ staticAnim },
		TileType::FOREST, 100, 0, 1));
	this->tileAtlas.insert_or_assign("water", 
		Tile(this->tileSize, 1, texmgr.getRef("water"),
			{ Animation(0, 3, 0.5f),
			Animation(0, 3, 0.5f),
			Animation(0, 3, 0.5f) },
			TileType::WATER, 0, 0, 1));
	this->tileAtlas.insert_or_assign("residential", 
		Tile(this->tileSize, 2, texmgr.getRef("residential"),
			{ staticAnim, staticAnim, staticAnim,
			staticAnim, staticAnim, staticAnim },
			TileType::RESIDENTIAL, 300, 50, 6));
	this->tileAtlas.insert_or_assign("commercial", 
		Tile(this->tileSize, 2, texmgr.getRef("commercial"),
			{ staticAnim, staticAnim, staticAnim, staticAnim },
			TileType::COMMERCIAL, 300, 50, 4));
	this->tileAtlas.insert_or_assign("industrial", 
		Tile(this->tileSize, 2, texmgr.getRef("industrial"),
			{ staticAnim, staticAnim, staticAnim,
			staticAnim },
			TileType::INDUSTRIAL, 300, 50, 4));
	this->tileAtlas.insert_or_assign("road", 
		Tile(this->tileSize, 1, texmgr.getRef("road"),
			{ staticAnim, staticAnim, staticAnim,
			staticAnim, staticAnim, staticAnim,
			staticAnim, staticAnim, staticAnim,
			staticAnim, staticAnim },
			TileType::ROAD, 100, 0, 1));
}

void Game::loadStyleSheets() {
	this->stylesheets["button"] = GuiStyle(&this->fonts.at("main_font"), 1,
		sf::Color(0xc6, 0xc6, 0xc6), sf::Color(0x94, 0x94, 0x94), sf::Color(0x00, 0x00, 0x00),
		sf::Color(0x61, 0x61, 0x61), sf::Color(0x94, 0x94, 0x94), sf::Color(0x00, 0x00, 0x00));
	this->stylesheets["text"] = GuiStyle(&this->fonts.at("main_font"), 0,
		sf::Color(0x00, 0x00, 0x00, 0x00), sf::Color(0x00, 0x00, 0x00), sf::Color(0xff, 0xff, 0xff),
		sf::Color(0x00, 0x00, 0x00, 0x00), sf::Color(0x00, 0x00, 0x00), sf::Color(0xff, 0x00, 0x00));
}

void Game::loadFonts() {
	if (!this->fonts["main_font"].openFromFile("media/font.ttf"))
		std::cerr << "Failed to load media/font.ttf\n";
}

void Game::pushState(GameState* state) {
	this->states.push(state);
}

void Game::popState() {
	// The popped state may be the one that is currently running (e.g. popState()
	// called from its own handleInput()), so it is not deleted here. It is deleted
	// at the start of the next frame by deletePoppedStates().
	this->poppedStates.push_back(this->states.top());
	this->states.pop();
}

void Game::deletePoppedStates() {
	for (GameState* state : this->poppedStates) delete state;
	this->poppedStates.clear();
}

void Game::changeState(GameState* state) {
	if (!this->states.empty())
		popState();
	pushState(state);

}

GameState* Game::peekState() {
	if (this->states.empty()) return nullptr;
	return this->states.top();
}

void Game::gameLoop() {
	sf::Clock clock;

	while (this->window.isOpen()) {
		sf::Time elapsed = clock.restart();
		float dt = elapsed.asSeconds();

		deletePoppedStates();

		// No states left: nothing to run, so close the window and end the loop
		if (peekState() == nullptr) {
			this->window.close();
			break;
		}
		peekState()->handleInput();
		if (peekState() == nullptr) continue;   // handleInput() popped the last state
		peekState()->update(dt);
		this->window.clear(sf::Color::Black);
		peekState()->draw(dt);
		this->window.display();
	}
}

Game::Game()
	: window(sf::VideoMode({ 800, 600 }), "City Builder"),
	  texmgr(loadTextures()),                        // load every texture first...
	  background(this->texmgr.getRef("background")) // ...so the sprite can use one (texmgr is declared before background)
{
	this->window.setFramerateLimit(60);
	this->loadTiles();
	this->loadFonts();          // fonts first: the style sheets point at them
	this->loadStyleSheets();
}

Game::~Game() {
	while (!this->states.empty()) popState();
	deletePoppedStates();
}
