#include <SFML/Graphics.hpp>
#include <cmath>
#include <string>
#include <iterator>
#include <optional>
#include <vector>

#include "game.h"
#include "game_state.h"
#include "game_state_editor.h"
#include "map.h"

/* The city the editor loads and saves: saves/city_*.dat if saved, otherwise media/city_*.dat */
static const std::string cityName = "city";

/* The tiles offered by the right-click menu, in menu order (entry i places menuTiles[i]) */
static const TileType menuTiles[] = {
	TileType::GRASS, TileType::FOREST, TileType::RESIDENTIAL,
	TileType::COMMERCIAL, TileType::INDUSTRIAL, TileType::ROAD, TileType::PARK
};

/* Where the park is in the tile menu (it shows when parks unlock) */
static constexpr int parkMenuEntry = 6;

/* The name shown for a tile type in the tile menu and the info bar */
/* The date as shown in the info bar, e.g. "12 Mar, Year 2" */
static std::string dateText(const GameDate& date) {
	static const char* const monthNames[] = {
		"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
	};
	return std::to_string(date.day) + " " + monthNames[date.month - 1] + ", Year " + std::to_string(date.year);
}

/* A whole number with thousands separators, e.g. "12,345" (no sign) */
static std::string groupedDigits(long long value) {
	std::string digits = std::to_string(value < 0 ? -value : value);
	for (int i = int(digits.size()) - 3; i > 0; i -= 3) digits.insert(std::size_t(i), ",");
	return digits;
}

/* A count of people or goods, e.g. "1,250" */
static std::string countText(double amount) {
	const long long whole = std::llround(amount);
	return (whole < 0 ? "-" : "") + groupedDigits(whole);
}

/* Money as shown to the player: "$12,345", "-$1,234", or with a sign: "+$920" */
static std::string moneyText(double amount, bool showPlus = false) {
	const long long whole = std::llround(amount);
	const std::string sign = whole < 0 ? "-" : (showPlus ? "+" : "");
	return sign + "$" + groupedDigits(whole);
}

/* Population milestones that get an announcement */
static const double populationMilestones[] = { 1000, 2000, 5000, 10000, 20000, 50000 };

/* How long a milestone announcement shows, in real seconds */
static constexpr float milestoneSeconds = 8.0f;

static std::string percentText(double rate) {
	return std::to_string(std::lround(rate * 100.0)) + "%";
}

/* The game speed as shown in the info bar: || paused, then > slow, >> normal, >>> fast */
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
	case TileType::PARK:			return "Park";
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
	  budgetPanelOpen(false),
	  tileInfo(sf::Vector2f(330, 16), 2, false, game->stylesheets.at("button"),
		  { std::make_pair("", ""), std::make_pair("", ""), std::make_pair("", ""),
		    std::make_pair("", ""), std::make_pair("", ""), std::make_pair("", "") }),
	  adviceLine(sf::Vector2f(560, 18), 3, false, game->stylesheets.at("button"), { std::make_pair("", "") }),
	  showProblems(true),
	  mousePixel(0, 0),
	  mouseInWindow(false),
	  nextMilestone(0),
	  milestoneSecondsLeft(0.0f) {

	infoBar.setPosition(sf::Vector2f(0, float(game->window.getSize().y - 16)));
	placeDemandMeters(game->window.getSize());
	budgetPanel.setPosition({ 8.0f, 8.0f });
	placeBankruptMessage(game->window.getSize());
	placeAdviceLine(game->window.getSize());

	/* Only announce milestones the city hasn't passed yet (e.g. when loading a big city) */
	while (nextMilestone < std::size(populationMilestones) && city.population >= populationMilestones[nextMilestone])
		++nextMilestone;
	infoBar.show();

	/* Start paused, so the player can look around and plan before time starts */
	city.setSpeed(GameSpeed::PAUSED);
}

void GameStateEditor::placeDemandMeters(sf::Vector2u windowSize) {
	const sf::Vector2f size = demandMeters.getSize();
	demandMeters.setPosition({ float(windowSize.x) - size.x - 4.0f, float(windowSize.y) - 16.0f - size.y - 4.0f });
}

void GameStateEditor::placeAdviceLine(sf::Vector2u windowSize) {
	const sf::Vector2f size = adviceLine.getSize();
	adviceLine.setPosition({ (float(windowSize.x) - size.x) * 0.5f, float(windowSize.y) - 16.0f - size.y - 6.0f });
}

/* The name of a tile type as shown in the tile info */
static std::string tileInfoName(TileType type) {
	switch (type) {
	case TileType::GRASS:       return "Grass";
	case TileType::FOREST:      return "Forest";
	case TileType::WATER:       return "Water";
	case TileType::RESIDENTIAL: return "Residential zone";
	case TileType::COMMERCIAL:  return "Commercial zone";
	case TileType::INDUSTRIAL:  return "Industrial zone";
	case TileType::ROAD:        return "Road";
	case TileType::PARK:        return "Park";
	default:                    return "Empty";
	}
}

void GameStateEditor::updateTileInfo() {
	/* Only while the mouse is just pointing at the map */
	const bool pointing = mouseInWindow && actionState == ActionState::NONE && !rightClickMenu.visible;
	const Vec2i at = tileAt(mousePixel);
	const Map& map = city.map;
	if (!pointing || at.x < 0 || at.y < 0 || at.x >= map.width || at.y >= map.height) {
		tileInfo.hide();
		return;
	}

	const Tile& tile = map.tiles[std::size_t(at.y) * map.width + at.x];
	std::vector<std::string> lines;
	const bool isZone = tile.tileType == TileType::RESIDENTIAL || tile.tileType == TileType::COMMERCIAL ||
		tile.tileType == TileType::INDUSTRIAL;
	if (isZone) {
		const double room = double(tile.maxPopPerLevel) * (tile.tileVariant + 1);
		lines.push_back(tileInfoName(tile.tileType) + ", level " + std::to_string(tile.tileVariant + 1));
		if (tile.tileType == TileType::RESIDENTIAL) {
			const Desirability nice = city.desirabilityAt(at.x, at.y);
			auto signedText = [](int value) { return (value > 0 ? "+" : "") + std::to_string(value); };
			lines.push_back("Desirability " + signedText(nice.score) +
				" (nature " + signedText(nice.nature) + ", industry " + signedText(-nice.industry) + ")");
		}
		lines.push_back(std::string(tile.tileType == TileType::RESIDENTIAL ? "Residents " : "Workers ") +
			countText(tile.population) + " / " + countText(room));
		if (tile.tileType == TileType::COMMERCIAL)
			lines.push_back("Customers in reach " + countText(city.regionInfo(tile.region).residents));
		if (tile.tileType == TileType::INDUSTRIAL)
			lines.push_back("Goods " + countText(tile.storedGoods) + ", resources left " +
				countText(city.resourcesLeft(at.x, at.y)) + " / 255");

		const int problems = city.zoneProblems(at.x, at.y);
		if (problems & ZoneProblem::NoGoods)      lines.push_back("! No goods: connect it to industry");
		if (problems & ZoneProblem::FewCustomers) lines.push_back("! Few customers: connect it to homes");
		if (problems & ZoneProblem::NoShops)      lines.push_back("! Goods unsold: connect it to shops");
		if (problems & ZoneProblem::NoResources)  lines.push_back("! Resources used up: works at 1/4 speed");
		if (problems & ZoneProblem::NoRoad)       lines.push_back("! No road: build one within 2 tiles");
	}
	else {
		lines.push_back(tileInfoName(tile.tileType));
		if (tile.tileType == TileType::PARK) lines.push_back("Makes homes within 2 tiles nicer");
	}

	const int count = std::min(int(lines.size()), int(tileInfo.entries.size()));
	for (int i = 0; i < count; ++i) tileInfo.setEntryText(i, lines[std::size_t(i)]);
	tileInfo.setVisibleEntries(count);

	/* Next to the mouse, kept inside the window */
	const sf::Vector2u window = game->window.getSize();
	const sf::Vector2f size = tileInfo.getSize();
	sf::Vector2f pos = sf::Vector2f(mousePixel) + sf::Vector2f(16, 20);
	if (pos.x + size.x > float(window.x)) pos.x = float(mousePixel.x) - size.x - 8.0f;
	if (pos.y + size.y > float(window.y) - 16.0f) pos.y = float(mousePixel.y) - size.y - 8.0f;
	tileInfo.setPosition(pos);
	tileInfo.show();
}

void GameStateEditor::updateMilestones(float dt) {
	if (milestoneSecondsLeft > 0.0f) milestoneSecondsLeft -= dt;
	if (nextMilestone < std::size(populationMilestones) && city.population >= populationMilestones[nextMilestone]) {
		milestoneText = populationMilestones[nextMilestone] == City::parkUnlockPopulation()
			? "Population " + countText(populationMilestones[nextMilestone]) + "! Parks unlocked: build them near homes"
			: "Population " + countText(populationMilestones[nextMilestone]) + "! Your city is growing.";
		milestoneSecondsLeft = milestoneSeconds;
		++nextMilestone;
	}
}

std::string GameStateEditor::currentAdvice() {
	if (city.isBankrupt()) return "";   // the bankrupt message says it all
	if (city.getMonthsInDebt() > 0) return "In debt! Raise taxes with + or bulldoze roads you don't need";
	if (city.day == 0 && city.getSpeed() == GameSpeed::PAUSED)
		return "Paused: build your town, then press Space to start the clock";
	if (milestoneSecondsLeft > 0.0f) return milestoneText;

	/* Zones that can't work at all come first */
	const ProblemCounts noRoad = city.getProblemCounts();
	if (noRoad.noRoad > 0)
		return std::to_string(noRoad.noRoad) + " zone tile" + (noRoad.noRoad == 1 ? "" : "s") +
			" without a road: build roads within 2 tiles";

	/* What the city is short of most */
	const Demand demand = city.getDemand();
	if (demand.residential > 0.5 && city.getHomeless() >= 20) return "People are homeless: build residential zones";
	if (demand.industrial > 0.5 && city.getUnemployed() >= 20) return "People need jobs: build industrial zones";
	if (demand.commercial > 0.5) return "Residents want shops: build commercial zones";

	/* Zones with problems (they are tinted red) */
	const ProblemCounts problems = city.getProblemCounts();
	auto tiles = [](int count, const char* what) { return std::to_string(count) + " " + what + (count == 1 ? "" : "s"); };
	if (problems.noGoods > 0)      return tiles(problems.noGoods, "shop tile") + " without goods: connect to industry";
	if (problems.noShops > 0)      return tiles(problems.noShops, "industrial tile") + " can't sell: connect to shops";
	if (problems.noResources > 0)  return tiles(problems.noResources, "industrial tile") + " used up: build industry elsewhere";
	if (problems.fewCustomers > 0) return tiles(problems.fewCustomers, "shop tile") + " need customers: connect homes";
	return "";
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
	game->window.draw(adviceLine);
	game->window.draw(bankruptMessage);
	game->window.draw(tileInfo);   // last: the tooltip goes on top of everything
	game->window.draw(rightClickMenu);
	game->window.draw(selectionCostText);
}

void GameStateEditor::update(const float dt) {
	city.update(dt);

	/* After everything that can change the map this frame (placing in handleInput(), zone
	 * growth in city.update()), so the renderer shows the map as it is now */
	mapRenderer.update(city.map, dt, showProblems ? &city.getProblemFlags() : nullptr);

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

	rightClickMenu.setEntryText(parkMenuEntry, city.parksUnlocked()
		? "Park $" + std::to_string(game->tileAtlas.at(TileType::PARK).cost)
		: "Park (at " + countText(City::parkUnlockPopulation()) + " people)");

	updateMilestones(dt);
	const std::string advice = currentAdvice();
	adviceLine.setEntryText(0, advice);
	if (advice.empty()) adviceLine.hide(); else adviceLine.show();

	updateTileInfo();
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
		else if (event->is<sf::Event::MouseLeft>())                                            mouseInWindow = false;
	}
}

void GameStateEditor::onMouseMoved(const sf::Event::MouseMoved& mouseMoved) {
	mousePixel = mouseMoved.position;
	mouseInWindow = true;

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
			if (entry >= 0 && menuTiles[entry] == TileType::PARK && !city.parksUnlocked()) {
				/* Not yet: say when */
				milestoneText = "Parks unlock when the city reaches " + countText(City::parkUnlockPopulation()) + " people";
				milestoneSecondsLeft = 4.0f;
			}
			else if (entry >= 0) currentTile = menuTiles[entry];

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
	placeAdviceLine(resized.size);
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
	/* P: show or hide the red tint on zones with problems */
	else if (key.code == sf::Keyboard::Key::P) showProblems = !showProblems;
}
