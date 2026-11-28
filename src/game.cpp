#include <stack>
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
}

Game::~Game() {
	while (!this->states.empty()) popState();
	deletePoppedStates();
}
