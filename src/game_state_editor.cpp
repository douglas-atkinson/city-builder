#include <SFML/Graphics.hpp>

#include "game_state.h"
#include "game_state_editor.h"

GameStateEditor::GameStateEditor(Game * game)
	: GameState(game),
	  gameView(sf::Vector2f(game->window.getSize()) * 0.5f, sf::Vector2f(game->window.getSize())),
	  guiView(sf::Vector2f(game->window.getSize()) * 0.5f, sf::Vector2f(game->window.getSize()))
{
	sf::Vector2f pos = sf::Vector2f(this->game->window.getSize());
	pos *= 0.5f;
	this->guiView.setCenter(pos);
	this->gameView.setCenter(pos);

	map = Map("media/city_map.dat", 64, 64, game->tileAtlas);

	this->zoomLevel = 1.0f;

	/* Center the camera on the map */
	sf::Vector2f center(this->map.width, this->map.height * 0.5);
	center *= float(this->map.tileSize);
	gameView.setCenter(center);

	this->actionState = ActionState::NONE;
}

void GameStateEditor::draw(const float dt) {
	this->game->window.clear(sf::Color::Black);

	this->game->window.setView(this->guiView);
	this->game->window.draw(this->game->background);

	this->game->window.setView(this->gameView);
	this->map.draw(this->game->window, dt);
}

void GameStateEditor::update(const float dt) {}

void GameStateEditor::handleInput() {
	while (const std::optional event = this->game->window.pollEvent()) {
		if (const auto* mouseMoved = event->getIf<sf::Event::MouseMoved>()) {
			if (this->actionState == ActionState::PANNING) {
				sf::Vector2f pos = sf::Vector2f(mouseMoved->position - this->panningAnchor);
				gameView.move(-1.0f * pos * this->zoomLevel);
				panningAnchor = mouseMoved->position;
			}
		}
		else if (const auto* mousePressed = event->getIf<sf::Event::MouseButtonPressed>()) {
			/* start panning */
			if (mousePressed->button == sf::Mouse::Button::Middle) {
				if (this->actionState != ActionState::PANNING) {
					this->actionState = ActionState::PANNING;
					this->panningAnchor = mousePressed->position;
				}
			}
		}
		else if (const auto* mouseReleased = event->getIf<sf::Event::MouseButtonReleased>()) {
			/* Stop panning */
			if (mouseReleased->button == sf::Mouse::Button::Middle) {
				this->actionState = ActionState::NONE;
			}
		}
		else if (const auto* mouseWheel = event->getIf<sf::Event::MouseWheelScrolled>()) {
			if (mouseWheel->delta < 0) {
				gameView.zoom(2.0f);
				zoomLevel *= 2.0f;
			}
			else {
				gameView.zoom(0.5f);
				zoomLevel *= 0.5f;
			}
		}
		else if (event->is<sf::Event::Closed>()) {
			this->game->window.close();
		}
		else if (const auto* resized = event->getIf<sf::Event::Resized>()) {
			gameView.setSize(sf::Vector2f(resized->size));
			gameView.zoom(this->zoomLevel);   // keep the current zoom; keep the camera centred where it was
			guiView.setSize(sf::Vector2f(resized->size));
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
