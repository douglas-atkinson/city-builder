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

/* The name shown for a tile type in the tile menu and the info bar */
static std::string tileName(TileType type) {
	switch (type) {
	default:
	case TileType::VOID:			return "Void";
	case TileType::GRASS:			return "Flatten";   // placing grass clears the land
	case TileType::FOREST:			return "Forest";
	case TileType::WATER:			return "Water";
	case TileType::RESIDENTIAL:		return "Residential Zone";
	case TileType::COMMERCIAL:		return "Commercial Zone";
	case TileType::INDUSTRIAL:		return "Industrial Zone";
	case TileType::ROAD:			return "Road";
	}
}

/* Tile menu entries: one per menuTiles[] tile, labelled with its name and cost, e.g. "Road $100".
 * Entries are picked by index (see handleInput), so their messages are not used. */
static std::vector<std::pair<std::string, std::string>> tileMenuEntries(const TileAtlas& tileAtlas) {
	std::vector<std::pair<std::string, std::string>> entries;
	for (const TileType type : menuTiles) {
		entries.emplace_back(tileName(type) + " $" + std::to_string(tileAtlas.at(type).cost), "");
	}
	return entries;
}

GameStateEditor::GameStateEditor(Game * game)
	: GameState(game),
	  actionState(ActionState::NONE),
	  city(cityName, this->game->tileSize, this->game->tileAtlas),
	  mapRenderer(this->game->tileArt, this->game->tileSize),
	  /* Camera centred on the map (city is declared before gameView, so its map is already loaded) */
	  gameView(sf::Vector2f(float(city.map.width), city.map.height * 0.5f) * float(city.map.tileSize),
	           sf::Vector2f(game->window.getSize())),
	  guiView(sf::Vector2f(game->window.getSize()) * 0.5f, sf::Vector2f(game->window.getSize())),
	  panningAnchor(0, 0),
	  zoomLevel(1.0f),
	  selectionStart({0, 0}),
	  selectionEnd({ 0, 0 }),
	  currentTile(TileType::GRASS),
	  rightClickMenu(sf::Vector2f(196, 16), 2, false, game->stylesheets.at("button"),
		  tileMenuEntries(game->tileAtlas)),
	  selectionCostText(sf::Vector2f(196, 16), 0, false, game->stylesheets.at("text"),
		  { std::make_pair("", "") }),
	  /* 5 entries side by side, each a fifth of the window wide */
	  infoBar(sf::Vector2f(float(game->window.getSize().x / 5), 16), 2, true, game->stylesheets.at("button"),
		  { std::make_pair("time", "time"),
		    std::make_pair("funds", "funds"),
		    std::make_pair("population", "population"),
		    std::make_pair("employment", "employment"),
		    std::make_pair("current tile", "tile") }) {

	this->city.shuffleTiles();

	this->infoBar.setPosition(sf::Vector2f(0, float(this->game->window.getSize().y - 16)));
	this->infoBar.show();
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

void GameStateEditor::draw() const {
	this->game->window.clear(sf::Color::Black);

	this->game->window.setView(this->guiView);
	this->game->window.draw(this->game->background);

	this->game->window.setView(this->gameView);
	this->game->window.draw(this->mapRenderer);

	this->game->window.setView(this->guiView);
	/* Later ones are drawn on top: the menu and cost text can cover the info bar */
	this->game->window.draw(this->infoBar);
	this->game->window.draw(this->rightClickMenu);
	this->game->window.draw(this->selectionCostText);
}

void GameStateEditor::update(const float dt) {
	this->city.update(dt);

	/* After everything that can change the map this frame (placing in handleInput(), zone
	 * growth in city.update()), so the renderer shows the map as it is now */
	this->mapRenderer.update(this->city.map, dt);

	/* After handleInput(), which does every resize, pan, and zoom */
	this->alignGameViewToPixels();

	/* Update the info bar at the bottom of the screen */
	this->infoBar.setEntryText(0, "Day: " + std::to_string(this->city.day));
	this->infoBar.setEntryText(1, "$" + std::to_string(long(this->city.funds)));
	this->infoBar.setEntryText(2, std::to_string(long(this->city.population)) + " (" + std::to_string(long(this->city.getHomeless())) + ")");
	this->infoBar.setEntryText(3, std::to_string(long(this->city.employable)) + " (" + std::to_string(long(this->city.getUnemployed())) + ")");
	this->infoBar.setEntryText(4, tileName(this->currentTile));
}

void GameStateEditor::handleInput() {
	while (const std::optional event = this->game->window.pollEvent()) {
		if (const auto* mouseMoved = event->getIf<sf::Event::MouseMoved>())                    this->onMouseMoved(*mouseMoved);
		else if (const auto* mousePressed = event->getIf<sf::Event::MouseButtonPressed>())     this->onMouseButtonPressed(*mousePressed);
		else if (const auto* mouseReleased = event->getIf<sf::Event::MouseButtonReleased>())   this->onMouseButtonReleased(*mouseReleased);
		else if (const auto* mouseWheel = event->getIf<sf::Event::MouseWheelScrolled>())       this->onMouseWheelScrolled(*mouseWheel);
		else if (event->is<sf::Event::Closed>())                                               this->game->window.close();
		else if (const auto* resized = event->getIf<sf::Event::Resized>())                     this->onResized(*resized);
		else if (const auto* key = event->getIf<sf::Event::KeyPressed>())                      this->onKeyPressed(*key);
	}
}

void GameStateEditor::onMouseMoved(const sf::Event::MouseMoved& mouseMoved) {
	if (this->actionState == ActionState::PANNING) {
		sf::Vector2f pos = sf::Vector2f(mouseMoved.position - this->panningAnchor);
		gameView.move(-1.0f * pos * this->zoomLevel);
		panningAnchor = mouseMoved.position;
	}
	else if (actionState == ActionState::SELECTING) {
		selectionEnd = this->city.map.worldToTile(
			this->game->window.mapPixelToCoords(mouseMoved.position, this->gameView));
		this->city.selectForPlacing(selectionStart, selectionEnd, this->currentTile);

		/* Show the cost next to the mouse, highlighted (red) once it reaches the funds */
		const int cost = this->city.selectionCost(this->currentTile);
		this->selectionCostText.setEntryText(0, "$" + std::to_string(cost));
		if (this->city.funds <= cost)
			this->selectionCostText.highlight(0);
		else
			this->selectionCostText.highlight(-1);
		this->selectionCostText.setPosition((sf::Vector2f)mouseMoved.position + sf::Vector2f(16, -16));
		this->selectionCostText.show();
	}
	/* Highlight entries of the right click context menu */
	this->rightClickMenu.highlight(this->rightClickMenu.getEntry((sf::Vector2f)mouseMoved.position));
}

void GameStateEditor::onMouseButtonPressed(const sf::Event::MouseButtonPressed& mousePressed) {
	/* start panning */
	if (mousePressed.button == sf::Mouse::Button::Middle) {
		this->rightClickMenu.hide();
		this->selectionCostText.hide();

		if (this->actionState != ActionState::PANNING) {
			this->actionState = ActionState::PANNING;
			this->panningAnchor = mousePressed.position;
		}
	}
	else if (mousePressed.button == sf::Mouse::Button::Left) {
		/* Select a context menu entry */
		if (this->rightClickMenu.visible == true) {
			const int entry = this->rightClickMenu.getEntry((sf::Vector2f)mousePressed.position);
			if (entry >= 0) this->currentTile = menuTiles[entry];

			this->rightClickMenu.hide();
		}
		else {
			// Select map tile
			if (this->actionState != ActionState::SELECTING) {
				this->actionState = ActionState::SELECTING;
				selectionStart = this->city.map.worldToTile(
					this->game->window.mapPixelToCoords(mousePressed.position, this->gameView));
			}
		}
	}
	else if (mousePressed.button == sf::Mouse::Button::Right) {
		/* Stop selecting */
		if (this->actionState == ActionState::SELECTING) {
			this->actionState = ActionState::NONE;
			this->city.map.clearSelected();
		}
		else {
			/* Open the tile select menu */
			sf::Vector2f pos = (sf::Vector2f)mousePressed.position;

			if (pos.x > this->game->window.getSize().x - this->rightClickMenu.getSize().x) {
				pos -= sf::Vector2f(this->rightClickMenu.getSize().x, 0);
			}
			if (pos.y > this->game->window.getSize().y - this->rightClickMenu.getSize().y) {
				pos -= sf::Vector2f(0, this->rightClickMenu.getSize().y);
			}
			this->rightClickMenu.setPosition(pos);
			this->rightClickMenu.show();
		}
	}
}

void GameStateEditor::onMouseButtonReleased(const sf::Event::MouseButtonReleased& mouseReleased) {
	/* Stop panning */
	if (mouseReleased.button == sf::Mouse::Button::Middle) {
		this->actionState = ActionState::NONE;
	}
	else if (mouseReleased.button == sf::Mouse::Button::Left) {
		if(this->actionState == ActionState::SELECTING) {
			/* Place the chosen tile on the selection (does nothing if funds are short) */
			this->city.placeOnSelection(this->currentTile);
			this->selectionCostText.hide();
			this->actionState = ActionState::NONE;
			this->city.map.clearSelected();
		}
	}
}

void GameStateEditor::onMouseWheelScrolled(const sf::Event::MouseWheelScrolled& mouseWheel) {
	if (mouseWheel.delta < 0) {
		gameView.zoom(2.0f);
		zoomLevel *= 2.0f;
	}
	else {
		gameView.zoom(0.5f);
		zoomLevel *= 0.5f;
	}
}

void GameStateEditor::onResized(const sf::Event::Resized& resized) {
	gameView.setSize(sf::Vector2f(resized.size));
	gameView.zoom(this->zoomLevel);   // keep the current zoom; keep the camera centred where it was
	guiView.setSize(sf::Vector2f(resized.size));
	guiView.setCenter(sf::Vector2f(resized.size) * 0.5f);
	this->game->fitBackground(resized.size);
	/* Keep the info bar along the bottom of the window, full width */
	this->infoBar.setDimensions(sf::Vector2f(resized.size.x / 5.0f, 16));
	this->infoBar.setPosition(sf::Vector2f(0, float(resized.size.y) - 16));
}

void GameStateEditor::onKeyPressed(const sf::Event::KeyPressed& key) {
	if (key.code == sf::Keyboard::Key::Escape) this->game->window.close();
	else if (key.code == sf::Keyboard::Key::S && key.control) {
		/* Ctrl+S: save the city to saves/ (City::save prints the result) */
		this->city.save(cityName);
	}
}
