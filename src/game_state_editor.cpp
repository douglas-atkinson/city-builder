#include <SFML/Graphics.hpp>

#include "game_state.h"
#include "game_state_editor.h"

GameStateEditor::GameStateEditor(Game * game)
	: GameState(game),
	  gameView(sf::Vector2f(game->window.getSize()) * 0.5f, sf::Vector2f(game->window.getSize())),
	  guiView(sf::Vector2f(game->window.getSize()) * 0.5f, sf::Vector2f(game->window.getSize()))
{}

void GameStateEditor::draw(const float dt) {
	this->game->window.setView(this->guiView);
	this->game->window.draw(this->game->background);
}

void GameStateEditor::update(const float dt) {}

void GameStateEditor::handleInput() {
	while (const std::optional event = this->game->window.pollEvent()) {
		if (event->is<sf::Event::Closed>()) {
			this->game->window.close();
		}
		else if (const auto* resized = event->getIf<sf::Event::Resized>()) {
			gameView.setSize(sf::Vector2f(resized->size));
			guiView.setSize(sf::Vector2f(resized->size));
			gameView.setCenter(sf::Vector2f(resized->size) * 0.5f);
			guiView.setCenter(sf::Vector2f(resized->size) * 0.5f);
			this->game->background.setPosition(this->game->window.mapPixelToCoords(sf::Vector2i(0, 0), this->guiView));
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
		}
	}
}
