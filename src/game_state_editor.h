#ifndef GAME_STATE_EDITOR_H
#define GAME_STATE_EDITOR_H

#include <SFML/Graphics.hpp>

#include "game_state.h"
#include "gui.h"
#include "map.h"
#include "tile.h"
#include "city.h"
#include "map_renderer.h"

enum class ActionState {NONE, PANNING, SELECTING};

class GameStateEditor : public GameState {
private:
	ActionState actionState;

	City city;
	MapRenderer mapRenderer;

	sf::View gameView;
	sf::View guiView;

	sf::Vector2i panningAnchor;
	float zoomLevel;

	/* The selection being dragged, in map tile coordinates */
	Vec2i selectionStart;
	Vec2i selectionEnd;

	/* The type of tile chosen for placing */
	TileType currentTile;

	/* The speed Space returns to when it un-pauses */
	GameSpeed speedBeforePause;

	/* GUI, drawn in guiView (window pixels) */
	Gui rightClickMenu;       // tile menu: opened with a right click, picks currentTile
	Gui selectionCostText;    // cost of the selection, shown next to the mouse while dragging
	Gui infoBar;              // day, funds, population, employment, current tile; along the bottom
	DemandMeters demandMeters;   // R/C/I demand bars, at the right just above the info bar
	Gui budgetPanel;             // tax rate and last month's budget, top left (B shows / hides it)
	Gui bankruptMessage;         // shown in the middle of the window once the city is bankrupt

	/* Whether the player has the budget panel open (it also opens by itself while in debt) */
	bool budgetPanelOpen;

	Gui tileInfo;      // tooltip about the tile under the mouse (up to 5 lines)
	Gui adviceLine;    // one line of advice, centred just above the info bar

	/* Problem zones are tinted red while this is on (P switches it) */
	bool showProblems;

	/* Where the mouse is (window pixels), and whether it is over the window */
	sf::Vector2i mousePixel;
	bool mouseInWindow;

	/* Population milestones: the next one to announce, and the announcement showing now */
	std::size_t nextMilestone;
	std::string milestoneText;
	float milestoneSecondsLeft;

	/* Put the demand meters at the bottom right, just above the info bar */
	void placeDemandMeters(sf::Vector2u windowSize);

	/* Put the bankrupt message in the middle of the window */
	void placeBankruptMessage(sf::Vector2u windowSize);

	/* Fill in the budget panel from the city */
	void updateBudgetPanel();

	/* Fill in and place the tooltip for the tile under the mouse (or hide it) */
	void updateTileInfo();

	/* The most useful piece of advice right now ("" if none), and announce milestones */
	std::string currentAdvice();
	void updateMilestones(float dt);
	void placeAdviceLine(sf::Vector2u windowSize);

	/* The map tile under a window pixel, seen through the camera (gameView) */
	Vec2i tileAt(sf::Vector2i pixel) const;

	/* Snap gameView's top-left edge to whole screen pixels (avoids dotted seams between tiles) */
	void alignGameViewToPixels();

	/* One handler per window event, called by handleInput() */
	void onMouseMoved(const sf::Event::MouseMoved& mouseMoved);                 // pan, extend the selection, highlight the menu
	void onMouseButtonPressed(const sf::Event::MouseButtonPressed& mousePressed); // start panning / selecting, open or use the menu
	void onMouseButtonReleased(const sf::Event::MouseButtonReleased& mouseReleased); // stop panning, place tiles
	void onMouseWheelScrolled(const sf::Event::MouseWheelScrolled& mouseWheel);   // zoom
	void onResized(const sf::Event::Resized& resized);                           // fit the views, background, and info bar
	void onKeyPressed(const sf::Event::KeyPressed& key);                         // Esc quits, Ctrl+S saves, Space / 1-3 set the speed

public:
	void draw() const override;
	void update(const float dt) override;
	void handleInput() override;

	GameStateEditor(Game* game);
};

#endif /* GAME_STATE_EDITOR_H */
