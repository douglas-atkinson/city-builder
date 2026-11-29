#ifndef GAME_STATE_EDITOR_H
#define GAME_STATE_EDITOR_H

#include <SFML/Graphics.hpp>
#include <string>
#include <map>

#include "game_state.h"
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

	sf::Vector2i selectionStart;
	sf::Vector2i selectionEnd;

	/* The type of tile chosen for placing */
	TileType currentTile;

	std::map<std::string, Gui> guiSystem;

	/* Snap gameView's top-left edge to whole screen pixels (avoids dotted seams between tiles) */
	void alignGameViewToPixels();

public:
	void draw(const float dt) override;
	void update(const float dt) override;
	void handleInput() override;

	GameStateEditor(Game* game);
};

#endif /* GAME_STATE_EDITOR_H */
