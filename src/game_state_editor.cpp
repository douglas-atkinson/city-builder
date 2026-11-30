#include <SFML/Graphics.hpp>
#include <cmath>
#include <string>

#include "game.h"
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
/* The date as shown in the info bar, e.g. "12 Mar, Year 2" */
static std::string dateText(const GameDate& date) {
	static const char* const monthNames[] = {
		"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
	};
	return std::to_string(date.day) + " " + monthNames[date.month - 1] + ", Year " + std::to_string(date.year);
}

/* The game speed as shown in the info bar: || paused, then > slow, >> normal, >>> fast */
/* Money as shown to the player: "$12,345", "-$1,234", or with a sign: "+$920" */
static std::string moneyText(double amount, bool showPlus = false) {
	const long long whole = std::llround(amount);
	std::string digits = std::to_string(whole < 0 ? -whole : whole);
	for (int i = int(digits.size()) - 3; i > 0; i -= 3) digits.insert(std::size_t(i), ",");
	const std::string sign = whole < 0 ? "-" : (showPlus ? "+" : "");
	return sign + "$" + digits;
}

static std::string percentText(double rate) {
	return std::to_string(std::lround(rate * 100.0)) + "%";
}

static std::string speedText(GameSpeed speed) {
	switch (speed) {
	case GameSpeed::PAUSED: return "||";
	case GameSpeed::SLOW:   return ">";
	case GameSpeed::NORMAL: return ">>";
	case GameSpeed::FAST:   return ">>>";
	}
	return "";
}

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
	  city(cityName, game->tileSize, game->tileAtlas),
	  mapRenderer(game->tileArt, game->tileSize),
	  /* Camera centred on the map (city is declared before gameView, so its map is already loaded) */
	  gameView(sf::Vector2f(float(city.map.width), city.map.height * 0.5f) * float(city.map.tileSize),
	           sf::Vector2f(game->window.getSize())),
	  guiView(sf::Vector2f(game->window.getSize()) * 0.5f, sf::Vector2f(game->window.getSize())),
	  panningAnchor(0, 0),
	  zoomLevel(1.0f),
	  selectionStart(),
	  selectionEnd(),
	  currentTile(TileType::GRASS),
	  speedBeforePause(GameSpeed::NORMAL),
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
		    std::make_pair("current tile", "tile") }),
	  demandMeters(game->fonts.at("main_font")),
	  budgetPanel(sf::Vector2f(370, 16), 2, false, game->stylesheets.at("button"),
		  { std::make_pair("tax", ""), std::make_pair("last month", ""), std::make_pair("income", ""),
		    std::make_pair("upkeep", ""), std::make_pair("result", ""), std::make_pair("this month", "") }),
	  bankruptMessage(sf::Vector2f(600, 24), 4, false, game->stylesheets.at("button"),
		  { std::make_pair("BANKRUPT - in debt 3 months in a row. Esc to quit", "") }),
	  budgetPanelOpen(false) {

	infoBar.setPosition(sf::Vector2f(0, float(game->window.getSize().y - 16)));
	placeDemandMeters(game->window.getSize());
	budgetPanel.setPosition({ 8.0f, 8.0f });
	placeBankruptMessage(game->window.getSize());
	infoBar.show();

	/* Start paused, so the player can look around and plan before time starts */
	city.setSpeed(GameSpeed::PAUSED);
}

void GameStateEditor::placeDemandMeters(sf::Vector2u windowSize) {
	const sf::Vector2f size = demandMeters.getSize();
	demandMeters.setPosition({ float(windowSize.x) - size.x - 4.0f, float(windowSize.y) - 16.0f - size.y - 4.0f });
}

void GameStateEditor::placeBankruptMessage(sf::Vector2u windowSize) {
	const sf::Vector2f size = bankruptMessage.getSize();
	bankruptMessage.setPosition({ (float(windowSize.x) - size.x) * 0.5f, (float(windowSize.y) - size.y) * 0.5f });
}

void GameStateEditor::updateBudgetPanel() {
	/* Open while the player wants it, and always while the city is in debt */
	const int monthsInDebt = city.getMonthsInDebt();
	if (budgetPanelOpen || monthsInDebt > 0) budgetPanel.show();
	else budgetPanel.hide();
	if (!budgetPanel.visible) return;

	budgetPanel.setEntryText(0, "Tax rate " + percentText(city.getTaxRate()) + "   (+ / - to change, B to hide)");

	if (const std::optional<Budget> last = city.getLastMonth()) {
		budgetPanel.setEntryText(1, "Last month:");
		budgetPanel.setEntryText(2, "  taxes " + moneyText(last->income()) + "  (R " + moneyText(last->residentialIncome) +
			"  C " + moneyText(last->commercialIncome) + "  I " + moneyText(last->industrialIncome) + ")");
		budgetPanel.setEntryText(3, "  upkeep " + moneyText(last->upkeep()) + "  (roads " + moneyText(last->roadUpkeep) +
			"  services " + moneyText(last->serviceUpkeep) + ")");
		budgetPanel.setEntryText(4, "  result " + moneyText(last->net(), true));
	}
	else {
		budgetPanel.setEntryText(1, "Last month: none yet");
		budgetPanel.setEntryText(2, "  taxes are paid, and upkeep taken,");
		budgetPanel.setEntryText(3, "  on the 1st of each month");
		budgetPanel.setEntryText(4, "");
	}

	if (city.isBankrupt()) {
		budgetPanel.setEntryText(5, "BANKRUPT");
		budgetPanel.highlight(5);
	}
	else if (monthsInDebt > 0) {
		/* Bankrupt after 3 months in debt in a row */
		const int left = 3 - monthsInDebt;
		budgetPanel.setEntryText(5, "IN DEBT " + std::to_string(monthsInDebt) + (monthsInDebt == 1 ? " month" : " months") +
			" - bankrupt after " + std::to_string(left) + " more!");
		budgetPanel.highlight(5);
	}
	else {
		budgetPanel.setEntryText(5, "This month so far: taxes " + moneyText(city.getThisMonth().income()));
		budgetPanel.highlight(-1);
	}
}

Vec2i GameStateEditor::tileAt(sf::Vector2i pixel) const {
	/* Window pixel -> world coordinates through the camera, then -> map tile */
	const sf::Vector2f world = game->window.mapPixelToCoords(pixel, gameView);
	return city.map.worldToTile(Vec2f{ world.x, world.y });
}

void GameStateEditor::alignGameViewToPixels() {
	// If the view's top-left edge falls between screen pixels (e.g. after resizing to an
	// odd width or height), tile textures are sampled half a texel off and dotted seams
	// appear between tiles. One screen pixel is zoomLevel world units, so round the
	// top-left edge to a multiple of that.
	const sf::Vector2f halfSize = gameView.getSize() * 0.5f;
	sf::Vector2f topLeft = gameView.getCenter() - halfSize;
	topLeft.x = std::round(topLeft.x / zoomLevel) * zoomLevel;
	topLeft.y = std::round(topLeft.y / zoomLevel) * zoomLevel;
	gameView.setCenter(topLeft + halfSize);
}

void GameStateEditor::draw() const {
	game->window.clear(sf::Color::Black);

	game->window.setView(guiView);
	game->window.draw(game->background);

	game->window.setView(gameView);
	game->window.draw(mapRenderer);

	game->window.setView(guiView);
	/* Later ones are drawn on top: the menu and cost text can cover the info bar */
	game->window.draw(infoBar);
	game->window.draw(demandMeters);
	game->window.draw(budgetPanel);
	game->window.draw(bankruptMessage);
	game->window.draw(rightClickMenu);
	game->window.draw(selectionCostText);
}

void GameStateEditor::update(const float dt) {
	city.update(dt);

	/* After everything that can change the map this frame (placing in handleInput(), zone
	 * growth in city.update()), so the renderer shows the map as it is now */
	mapRenderer.update(city.map, dt);

	/* After handleInput(), which does every resize, pan, and zoom */
	alignGameViewToPixels();

	/* Update the info bar at the bottom of the screen */
	infoBar.setEntryText(0, dateText(city.date()) + "  " + speedText(city.getSpeed()));
	/* Funds, and last month's result once a month has ended, e.g. "$12,345 (+$920)" */
	const std::optional<Budget> lastMonth = city.getLastMonth();
	infoBar.setEntryText(1, moneyText(city.funds) + (lastMonth ? " (" + moneyText(lastMonth->net(), true) + ")" : ""));

	updateBudgetPanel();
	if (city.isBankrupt()) bankruptMessage.show();
	infoBar.setEntryText(2, std::to_string(long(city.population)) + " (" + std::to_string(long(city.getHomeless())) + ")");
	infoBar.setEntryText(3, std::to_string(long(city.employable)) + " (" + std::to_string(long(city.getUnemployed())) + ")");
	infoBar.setEntryText(4, tileName(currentTile));

	const Demand demand = city.getDemand();
	demandMeters.setValues(demand.residential, demand.commercial, demand.industrial);
}

void GameStateEditor::handleInput() {
	while (const std::optional event = game->window.pollEvent()) {
		if (const auto* mouseMoved = event->getIf<sf::Event::MouseMoved>())                    onMouseMoved(*mouseMoved);
		else if (const auto* mousePressed = event->getIf<sf::Event::MouseButtonPressed>())     onMouseButtonPressed(*mousePressed);
		else if (const auto* mouseReleased = event->getIf<sf::Event::MouseButtonReleased>())   onMouseButtonReleased(*mouseReleased);
		else if (const auto* mouseWheel = event->getIf<sf::Event::MouseWheelScrolled>())       onMouseWheelScrolled(*mouseWheel);
		else if (event->is<sf::Event::Closed>())                                               game->window.close();
		else if (const auto* resized = event->getIf<sf::Event::Resized>())                     onResized(*resized);
		else if (const auto* key = event->getIf<sf::Event::KeyPressed>())                      onKeyPressed(*key);
	}
}

void GameStateEditor::onMouseMoved(const sf::Event::MouseMoved& mouseMoved) {
	if (actionState == ActionState::PANNING) {
		sf::Vector2f pos = sf::Vector2f(mouseMoved.position - panningAnchor);
		gameView.move(-1.0f * pos * zoomLevel);
		panningAnchor = mouseMoved.position;
	}
	else if (actionState == ActionState::SELECTING) {
		selectionEnd = tileAt(mouseMoved.position);
		city.selectForPlacing(selectionStart, selectionEnd, currentTile);

		/* Show the cost next to the mouse, highlighted (red) once it reaches the funds */
		const int cost = city.selectionCost(currentTile);
		selectionCostText.setEntryText(0, "$" + std::to_string(cost));
		if (city.funds <= cost)
			selectionCostText.highlight(0);
		else
			selectionCostText.highlight(-1);
		selectionCostText.setPosition(sf::Vector2f(mouseMoved.position) + sf::Vector2f(16, -16));
		selectionCostText.show();
	}
	/* Highlight entries of the right click context menu */
	rightClickMenu.highlight(rightClickMenu.getEntry(sf::Vector2f(mouseMoved.position)));
}

void GameStateEditor::onMouseButtonPressed(const sf::Event::MouseButtonPressed& mousePressed) {
	/* start panning */
	if (mousePressed.button == sf::Mouse::Button::Middle) {
		rightClickMenu.hide();
		selectionCostText.hide();

		if (actionState != ActionState::PANNING) {
			actionState = ActionState::PANNING;
			panningAnchor = mousePressed.position;
		}
	}
	else if (mousePressed.button == sf::Mouse::Button::Left) {
		/* Select a context menu entry */
		if (rightClickMenu.visible) {
			const int entry = rightClickMenu.getEntry(sf::Vector2f(mousePressed.position));
			if (entry >= 0) currentTile = menuTiles[entry];

			rightClickMenu.hide();
		}
		else {
			// Select map tile
			if (actionState != ActionState::SELECTING) {
				actionState = ActionState::SELECTING;
				selectionStart = tileAt(mousePressed.position);
			}
		}
	}
	else if (mousePressed.button == sf::Mouse::Button::Right) {
		/* Stop selecting */
		if (actionState == ActionState::SELECTING) {
			actionState = ActionState::NONE;
			city.map.clearSelected();
		}
		else {
			/* Open the tile select menu */
			sf::Vector2f pos = sf::Vector2f(mousePressed.position);

			if (pos.x > game->window.getSize().x - rightClickMenu.getSize().x) {
				pos -= sf::Vector2f(rightClickMenu.getSize().x, 0);
			}
			if (pos.y > game->window.getSize().y - rightClickMenu.getSize().y) {
				pos -= sf::Vector2f(0, rightClickMenu.getSize().y);
			}
			rightClickMenu.setPosition(pos);
			rightClickMenu.show();
		}
	}
}

void GameStateEditor::onMouseButtonReleased(const sf::Event::MouseButtonReleased& mouseReleased) {
	/* Stop panning */
	if (mouseReleased.button == sf::Mouse::Button::Middle) {
		actionState = ActionState::NONE;
	}
	else if (mouseReleased.button == sf::Mouse::Button::Left) {
		if(actionState == ActionState::SELECTING) {
			/* Place the chosen tile on the selection (does nothing if funds are short) */
			city.placeOnSelection(currentTile);
			selectionCostText.hide();
			actionState = ActionState::NONE;
			city.map.clearSelected();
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
	gameView.zoom(zoomLevel);   // keep the current zoom; keep the camera centred where it was
	guiView.setSize(sf::Vector2f(resized.size));
	guiView.setCenter(sf::Vector2f(resized.size) * 0.5f);
	game->fitBackground(resized.size);
	/* Keep the info bar along the bottom of the window, full width */
	infoBar.setDimensions(sf::Vector2f(resized.size.x / 5.0f, 16));
	infoBar.setPosition(sf::Vector2f(0, float(resized.size.y) - 16));
	placeDemandMeters(resized.size);
	placeBankruptMessage(resized.size);
}

void GameStateEditor::onKeyPressed(const sf::Event::KeyPressed& key) {
	if (key.code == sf::Keyboard::Key::Escape) game->window.close();
	else if (key.code == sf::Keyboard::Key::S && key.control) {
		/* Ctrl+S: save the city to saves/ (City::save prints the result) */
		city.save(cityName);
	}
	else if (key.code == sf::Keyboard::Key::Space) {
		/* Pause, or carry on at the speed from before the pause */
		if (city.getSpeed() == GameSpeed::PAUSED) {
			city.setSpeed(speedBeforePause);
		}
		else {
			speedBeforePause = city.getSpeed();
			city.setSpeed(GameSpeed::PAUSED);
		}
	}
	/* 1 / 2 / 3: slow / normal / fast (this also un-pauses) */
	else if (key.code == sf::Keyboard::Key::Num1 || key.code == sf::Keyboard::Key::Numpad1) city.setSpeed(GameSpeed::SLOW);
	else if (key.code == sf::Keyboard::Key::Num2 || key.code == sf::Keyboard::Key::Numpad2) city.setSpeed(GameSpeed::NORMAL);
	else if (key.code == sf::Keyboard::Key::Num3 || key.code == sf::Keyboard::Key::Numpad3) city.setSpeed(GameSpeed::FAST);
	/* + / -: raise or lower the tax rate by one point */
	else if (key.code == sf::Keyboard::Key::Equal || key.code == sf::Keyboard::Key::Add) city.changeTaxRate(+0.01);
	else if (key.code == sf::Keyboard::Key::Hyphen || key.code == sf::Keyboard::Key::Subtract) city.changeTaxRate(-0.01);
	/* B: show or hide the budget panel */
	else if (key.code == sf::Keyboard::Key::B) budgetPanelOpen = !budgetPanelOpen;
}
