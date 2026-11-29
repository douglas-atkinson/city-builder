#include <SFML/Graphics.hpp>

#include "game_state_start.h"
#include "game_state_editor.h"
#include "game_state.h"

GameStateStart::GameStateStart(Game * game)
	: GameState(game),
	  view(sf::Vector2f(game->window.getSize()) * 0.5f, sf::Vector2f(game->window.getSize()))
{}

void GameStateStart::draw(const float dt) {
	this->game->window.setView(this->view);
	this->game->window.clear(sf::Color::Black);
	this->game->window.draw(this->game->background);
}

void GameStateStart::update(const float dt) {}

void GameStateStart::handleInput() {

	while (const std::optional event = this->game->window.pollEvent()) {
		/* close window */
		if (event->is<sf::Event::Closed>()) {
			game->window.close();
		}
		else if (const auto* resized = event->getIf<sf::Event::Resized>()) {
			this->view.setSize(sf::Vector2f(resized->size));
			this->view.setCenter(sf::Vector2f(resized->size) * 0.5f);
			this->game->background.setPosition(this->game->window.mapPixelToCoords(sf::Vector2i(0, 0)));
			const sf::Vector2u texSize = this->game->background.getTexture().getSize();
			if (texSize.x > 0 && texSize.y > 0) {   // texture failed to load: skip, avoids divide by zero
				this->game->background.setScale({
					float(resized->size.x) / float(texSize.x),
					float(resized->size.y) / float(texSize.y)
				});
			}
		}
		else if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
			if (key->code == sf::Keyboard::Key::Escape) this->game->window.close();
			else if (key->code == sf::Keyboard::Key::Space) this->loadgame();
		}
	}
}

void GameStateStart::loadgame() {
	this->game->pushState(new GameStateEditor(this->game));
}
