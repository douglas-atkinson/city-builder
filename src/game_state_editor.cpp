#include <SFML/Graphics.hpp>
#include <cmath>

#include "game_state.h"
#include "game_state_editor.h"

GameStateEditor::GameStateEditor(Game * game)
	: GameState(game),
	  actionState(ActionState::NONE),
	  map("media/city_map.dat", 64, 64, game->tileAtlas),
	  /* Camera centred on the map (map is declared before gameView, so it is already loaded) */
	  gameView(sf::Vector2f(float(map.width), map.height * 0.5f) * float(map.tileSize),
	           sf::Vector2f(game->window.getSize())),
	  guiView(sf::Vector2f(game->window.getSize()) * 0.5f, sf::Vector2f(game->window.getSize())),
	  panningAnchor(0, 0),
	  zoomLevel(1.0f),
	  selectionStart({0, 0}),
	  selectionEnd({ 0, 0 }),
	  currentTile(&game->tileAtlas.at("grass"))
{}

void GameStateEditor::alignGameViewToPixels() {
	// If the view's top-left edge falls between screen pixels (e.g. after resizing to an
	// odd width or height), tile textures are sampled half a texel off and dotted seams
	// appear between tiles. One screen pixel is zoomLevel world units, so round the
	// top-left edge to a multiple of that.
	const sf::Vector2f halfSize = this->gameView.getSize() * 0.5f;
	sf::Vector2f topLeft = this->gameView.getCenter() - halfSize;
	topLeft.x = std::round(topLeft.x / this->zoomLevel) * this->zoomLevel;
	topLeft.y = std::round(topLeft.y / this->zoomLevel) * this->zoomLevel;
	this->gameView.setCenter(topLeft + halfSize);
}

void GameStateEditor::draw(const float dt) {
	this->game->window.clear(sf::Color::Black);

	this->game->window.setView(this->guiView);
	this->game->window.draw(this->game->background);

	this->alignGameViewToPixels();   // covers every way the view changes: resize, pan, zoom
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
			else if (actionState == ActionState::SELECTING) {
				sf::Vector2f pos = this->game->window.mapPixelToCoords(mouseMoved->position, this->gameView);
				selectionEnd.x = pos.y / (this->map.tileSize) + pos.x / (2 * this->map.tileSize) - this->map.width * 0.5 - 0.5;
				selectionEnd.y = pos.y / (this->map.tileSize) - pos.x / (2 * this->map.tileSize) + this->map.width * 0.5 + 0.5;

				this->map.clearSelected();
				if (this->currentTile->tileType == TileType::GRASS) {
					this->map.select(selectionStart, selectionEnd, { this->currentTile->tileType, TileType::WATER });
				}
				else {
					this->map.select(selectionStart, selectionEnd,
						{
							this->currentTile->tileType,    TileType::FOREST,
							TileType::WATER,                TileType::ROAD,
							TileType::RESIDENTIAL,          TileType::COMMERCIAL,
							TileType::INDUSTRIAL
						});
				}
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
			else if (mousePressed->button == sf::Mouse::Button::Left) {
				// Select map tile
				if (this->actionState != ActionState::SELECTING) {
					this->actionState = ActionState::SELECTING;
					sf::Vector2f pos = this->game->window.mapPixelToCoords(mousePressed->position, this->gameView);
					selectionStart.x = pos.y / (this->map.tileSize) + pos.x / (2 * this->map.tileSize) - this->map.width * 0.5 - 0.5;
					selectionStart.y = pos.y / (this->map.tileSize) - pos.x / (2 * this->map.tileSize) + this->map.width * 0.5 + 0.5;
				}
			}
			else if (mousePressed->button == sf::Mouse::Button::Right) {
				/* Stop selecting */
				if (this->actionState == ActionState::SELECTING) {
					this->actionState = ActionState::NONE;
					this->map.clearSelected();
				}
			}
		}
		else if (const auto* mouseReleased = event->getIf<sf::Event::MouseButtonReleased>()) {
			/* Stop panning */
			if (mouseReleased->button == sf::Mouse::Button::Middle) {
				this->actionState = ActionState::NONE;
			}
			else if (mouseReleased->button == sf::Mouse::Button::Left) {
				if(this->actionState == ActionState::SELECTING) {
					this->actionState = ActionState::NONE;
					this->map.clearSelected();
				}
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
