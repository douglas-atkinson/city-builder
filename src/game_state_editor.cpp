#include <SFML/Graphics.hpp>
#include <cmath>
#include <string>

#include "game_state.h"
#include "game_state_editor.h"
#include "map.h"

/* The city the editor loads and saves: saves/city_*.dat if saved, otherwise media/city_*.dat */
static const std::string cityName = "city";

/* The tiles offered by the right-click menu, in menu order (entry i places menuTiles[i]) */
static const TileType menuTiles[] = {
	TileType::GRASS, TileType::FOREST, TileType::RESIDENTIAL,
	TileType::COMMERCIAL, TileType::INDUSTRIAL, TileType::ROAD
};

GameStateEditor::GameStateEditor(Game * game)
	: GameState(game),
	  actionState(ActionState::NONE),
	  city(cityName, this->game->tileSize, this->game->tileAtlas),
	  /* Camera centred on the map (city is declared before gameView, so its map is already loaded) */
	  gameView(sf::Vector2f(float(city.map.width), city.map.height * 0.5f) * float(city.map.tileSize),
	           sf::Vector2f(game->window.getSize())),
	  guiView(sf::Vector2f(game->window.getSize()) * 0.5f, sf::Vector2f(game->window.getSize())),
	  panningAnchor(0, 0),
	  zoomLevel(1.0f),
	  selectionStart({0, 0}),
	  selectionEnd({ 0, 0 }),
	  currentTile(&game->tileAtlas.at(TileType::GRASS)) {

	this->city.shuffleTiles();

	/* Create gui elements */
	/* Tile menu: one entry per menuTiles[] tile, labelled with its name and cost, e.g. "Road $100".
	 * Entries are picked by index (see handleInput), so their messages are not used. */
	std::vector<std::pair<std::string, std::string>> tileMenuEntries;
	for (const TileType type : menuTiles) {
		tileMenuEntries.emplace_back(tileTypeToStr(type) + " $" + this->game->tileAtlas.at(type).getCost(), "");
	}
	this->guiSystem.emplace("rightClickMenu", Gui(sf::Vector2f(196, 16), 2, false, this->game->stylesheets.at("button"),
		tileMenuEntries));

	this->guiSystem.emplace("selectionCostText", Gui(sf::Vector2f(196, 16), 0, false, this->game->stylesheets.at("text"),
		{ std::make_pair("", "") }));

	this->guiSystem.emplace("infoBar", Gui(sf::Vector2f(this->game->window.getSize().x / 5, 16), 2, true, this->game->stylesheets.at("button"),
		{ std::make_pair("time", "time"),
		std::make_pair("funds", "funds"),
		std::make_pair("population", "population"),
		std::make_pair("employment", "employment"),
		std::make_pair("current tile", "tile") }));
	this->guiSystem.at("infoBar").setPosition(sf::Vector2f(0, this->game->window.getSize().y - 16));
	this->guiSystem.at("infoBar").show();
}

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
	this->city.map.draw(this->game->window, dt);

	this->game->window.setView(this->guiView);
	for (const auto& gui : this->guiSystem) this->game->window.draw(gui.second);
}

void GameStateEditor::update(const float dt) {
	this->city.update(dt);

	/* Update the info bar at the bottom of the screen */
	this->guiSystem.at("infoBar").setEntryText(0, "Day: " + std::to_string(this->city.day));
	this->guiSystem.at("infoBar").setEntryText(1, "$" + std::to_string(long(this->city.funds)));
	this->guiSystem.at("infoBar").setEntryText(2, std::to_string(long(this->city.population)) + " (" + std::to_string(long(this->city.getHomeless())) + ")");
	this->guiSystem.at("infoBar").setEntryText(3, std::to_string(long(this->city.employable)) + " (" + std::to_string(long(this->city.getUnemployed())) + ")");
	this->guiSystem.at("infoBar").setEntryText(4, tileTypeToStr(currentTile->tileType));
}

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
				selectionEnd.x = pos.y / (this->city.map.tileSize) + pos.x / (2 * this->city.map.tileSize) - this->city.map.width * 0.5 - 0.5;
				selectionEnd.y = pos.y / (this->city.map.tileSize) - pos.x / (2 * this->city.map.tileSize) + this->city.map.width * 0.5 + 0.5;

				this->city.map.clearSelected();
				if (this->currentTile->tileType == TileType::GRASS) {
					this->city.map.select(selectionStart, selectionEnd, { this->currentTile->tileType, TileType::WATER });
				}
				else {
					this->city.map.select(selectionStart, selectionEnd,
						{
							this->currentTile->tileType,    TileType::FOREST,
							TileType::WATER,                TileType::ROAD,
							TileType::RESIDENTIAL,          TileType::COMMERCIAL,
							TileType::INDUSTRIAL
						});
				}

				this->guiSystem.at("selectionCostText").setEntryText(0, "$" + std::to_string(this->currentTile->cost * this->city.map.numSelected));
				if (this->city.funds <= this->city.map.numSelected * this->currentTile->cost)
					this->guiSystem.at("selectionCostText").highlight(0);
				else
					this->guiSystem.at("selectionCostText").highlight(-1);
				this->guiSystem.at("selectionCostText").setPosition((sf::Vector2f)mouseMoved->position + sf::Vector2f(16, -16));
				this->guiSystem.at("selectionCostText").show();
			}
			/* Highlight entries of the right click context menu */
			this->guiSystem.at("rightClickMenu").highlight(this->guiSystem.at("rightClickMenu").getEntry((sf::Vector2f)mouseMoved->position));
		}
		else if (const auto* mousePressed = event->getIf<sf::Event::MouseButtonPressed>()) {
			/* start panning */
			if (mousePressed->button == sf::Mouse::Button::Middle) {
				this->guiSystem.at("rightClickMenu").hide();
				this->guiSystem.at("selectionCostText").hide();

				if (this->actionState != ActionState::PANNING) {
					this->actionState = ActionState::PANNING;
					this->panningAnchor = mousePressed->position;
				}
			}
			else if (mousePressed->button == sf::Mouse::Button::Left) {
				/* Select a context menu entry */
				if (this->guiSystem.at("rightClickMenu").visible == true) {
					const int entry = this->guiSystem.at("rightClickMenu").getEntry((sf::Vector2f)mousePressed->position);
					if (entry >= 0) this->currentTile = &this->game->tileAtlas.at(menuTiles[entry]);

					this->guiSystem.at("rightClickMenu").hide();
				}
				else {
					// Select map tile
					if (this->actionState != ActionState::SELECTING) {
						this->actionState = ActionState::SELECTING;
						sf::Vector2f pos = this->game->window.mapPixelToCoords(mousePressed->position, this->gameView);
						selectionStart.x = pos.y / (this->city.map.tileSize) + pos.x / (2 * this->city.map.tileSize) - this->city.map.width * 0.5 - 0.5;
						selectionStart.y = pos.y / (this->city.map.tileSize) - pos.x / (2 * this->city.map.tileSize) + this->city.map.width * 0.5 + 0.5;
					}
				}
			}
			else if (mousePressed->button == sf::Mouse::Button::Right) {
				/* Stop selecting */
				if (this->actionState == ActionState::SELECTING) {
					this->actionState = ActionState::NONE;
					this->city.map.clearSelected();
				}
				else {
					/* Open the tile select menu */
					sf::Vector2f pos = (sf::Vector2f)mousePressed->position;

					if (pos.x > this->game->window.getSize().x - this->guiSystem.at("rightClickMenu").getSize().x) {
						pos -= sf::Vector2f(this->guiSystem.at("rightClickMenu").getSize().x, 0);
					}
					if (pos.y > this->game->window.getSize().y - this->guiSystem.at("rightClickMenu").getSize().y) {
						pos -= sf::Vector2f(0, this->guiSystem.at("rightClickMenu").getSize().y);
					}
					this->guiSystem.at("rightClickMenu").setPosition(pos);
					this->guiSystem.at("rightClickMenu").show();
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
					/* Replace tiles if enough funds and a tile is selected */
					if (this->currentTile != nullptr)
					{
						const int cost = this->currentTile->cost * this->city.map.numSelected;
						if (this->city.funds >= cost)
						{
							this->city.bulldoze(*this->currentTile);
							this->city.funds -= this->currentTile->cost * this->city.map.numSelected;
							this->city.tileChanged();
						}
					}
					this->guiSystem.at("selectionCostText").hide();
					this->actionState = ActionState::NONE;
					this->city.map.clearSelected();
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
			/* Keep the info bar along the bottom of the window, full width */
			Gui& infoBar = this->guiSystem.at("infoBar");
			infoBar.setDimensions(sf::Vector2f(resized->size.x / 5.0f, 16));
			infoBar.setPosition(sf::Vector2f(0, float(resized->size.y) - 16));
			infoBar.show();
		}
		else if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
			if (key->code == sf::Keyboard::Key::Escape) this->game->window.close();
			else if (key->code == sf::Keyboard::Key::S && key->control) {
				/* Ctrl+S: save the city to saves/ (City::save prints the result) */
				this->city.save(cityName);
			}
		}
	}
}
