#include <SFML/Graphics.hpp>

#include "game_state_start.h"
#include "game_state_editor.h"
#include "game_state.h"

GameStateStart::GameStateStart(Game * game)
	: GameState(game),
	  view(sf::Vector2f(game->window.getSize()) * 0.5f, sf::Vector2f(game->window.getSize())),
	  menu(sf::Vector2f(192, 32), 4, false, game->stylesheets.at("button"),
		  { std::make_pair("Load Game", "load_game") }) {

	this->menu.setPosition(sf::Vector2f(this->game->window.getSize()) * 0.5f);
	this->menu.setOrigin({ 96, 32 * 1 / 2 });
	this->menu.show();
}

void GameStateStart::draw(const float dt) {
	this->game->window.setView(this->view);
	this->game->window.clear(sf::Color::Black);
	this->game->window.draw(this->game->background);

	this->game->window.draw(this->menu);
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
			/* Keep the menu centred; show() re-positions the entries */
			this->menu.setPosition(sf::Vector2f(resized->size) * 0.5f);
			this->menu.show();
		}
		else if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
			if (key->code == sf::Keyboard::Key::Escape) this->game->window.close();
			else if (key->code == sf::Keyboard::Key::Space) this->loadgame();
		}
		else if (const auto* mouseMoved = event->getIf<sf::Event::MouseMoved>()) {
			this->menu.highlight(this->menu.getEntry((sf::Vector2f)mouseMoved->position));
		}
		else if (const auto* mousePressed = event->getIf<sf::Event::MouseButtonPressed>()) {
			/* click a menu entry */
			if (mousePressed->button == sf::Mouse::Button::Left) {
				std::string msg = this->menu.activate((sf::Vector2f)mousePressed->position);
				if (msg == "load_game") {
					this->loadgame();
				}
			}
		}
	}
}

void GameStateStart::loadgame() {
	this->game->pushState(new GameStateEditor(this->game));
}
