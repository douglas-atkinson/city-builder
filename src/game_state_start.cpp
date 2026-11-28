#include <SFML/Graphics.hpp>

#include "game_state_start.hpp"
#include "game_state_editor.hpp"
#include "game_state.hpp"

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
			this->game->background.setScale({
				float(resized->size.x) / float(this->game->background.getTexture().getSize().x),
				float(resized->size.y) / float(this->game->background.getTexture().getSize().y)
			});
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






GameStateStart::GameStateStart(Game * game)
{
	this->game = game;
	sf::Vector2f pos = sf::Vector2f(this->game->window.getSize());
	this->view.setSize(pos);
	pos *= 0.5f;
	this->view.setCenter(pos);
}
