#include <SFML/Graphics.hpp>
#include <memory>

#include "game.h"
#include "game_state_start.h"
#include "game_state_editor.h"
#include "game_state.h"

GameStateStart::GameStateStart(Game * game)
	: GameState(game),
	  view(sf::Vector2f(game->window.getSize()) * 0.5f, sf::Vector2f(game->window.getSize())),
	  menu(sf::Vector2f(192, 32), 4, false, game->stylesheets.at("button"),
		  { std::make_pair("Load Game", "load_game") }) {

	menu.setPosition(sf::Vector2f(game->window.getSize()) * 0.5f);
	menu.setOrigin({ 96, 32 * 1 / 2 });
	menu.show();
}

void GameStateStart::draw() const {
	game->window.setView(view);
	game->window.clear(sf::Color::Black);
	game->window.draw(game->background);

	game->window.draw(menu);
}

void GameStateStart::update(const float /*dt*/) {}

void GameStateStart::handleInput() {

	while (const std::optional event = game->window.pollEvent()) {
		/* close window */
		if (event->is<sf::Event::Closed>()) {
			game->window.close();
		}
		else if (const auto* resized = event->getIf<sf::Event::Resized>()) {
			view.setSize(sf::Vector2f(resized->size));
			view.setCenter(sf::Vector2f(resized->size) * 0.5f);
			game->fitBackground(resized->size);
			/* Keep the menu centred */
			menu.setPosition(sf::Vector2f(resized->size) * 0.5f);
		}
		else if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
			if (key->code == sf::Keyboard::Key::Escape) game->window.close();
			else if (key->code == sf::Keyboard::Key::Space) loadGame();
		}
		else if (const auto* mouseMoved = event->getIf<sf::Event::MouseMoved>()) {
			menu.highlight(menu.getEntry(sf::Vector2f(mouseMoved->position)));
		}
		else if (const auto* mousePressed = event->getIf<sf::Event::MouseButtonPressed>()) {
			/* click a menu entry */
			if (mousePressed->button == sf::Mouse::Button::Left) {
				if (menu.activate(sf::Vector2f(mousePressed->position)) == "load_game") {
					loadGame();
				}
			}
		}
	}
}

void GameStateStart::loadGame() {
	game->pushState(std::make_unique<GameStateEditor>(game));
}
