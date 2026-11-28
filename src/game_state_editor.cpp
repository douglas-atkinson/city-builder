#include <SFML/Graphics.hpp>

#include "game_state.hpp"
#include "game_state_editor.hpp"

void GameStateEditor::draw(const float dt) {
	this->game->window.setView(this->guiView);
	this->game->window.clear(sf::Color::Black);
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
			this->game->background.setScale({
				float(resized->size.x) / float(this->game->background.getTexture().getSize().x),
				float(resized->size.y) / float(this->game->background.getTexture().getSize().y)
			});
		}
	}
}

GameStateEditor::GameStateEditor(Game * game) {
	this->game = game;
	sf::Vector2f pos = sf::Vector2f(this->game->window.getSize());
	this->guiView.setSize(pos);
	this->gameView.setSize(pos);
	pos *= 0.5f;
	this->guiView.setCenter(pos);
	this->gameView.setCenter(pos);
}
