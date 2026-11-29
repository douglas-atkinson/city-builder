#ifndef GAME_STATE_EDITOR_H
#define GAME_STATE_EDITOR_H

#include <SFML/Graphics.hpp>
#include "game_state.h"
#include "map.h"

enum class ActionState {NONE, PANNING};

class GameStateEditor : public GameState {
private:
	ActionState actionState;

	Map map;            // declared before gameView: gameView is centred on the map

	sf::View gameView;
	sf::View guiView;

	sf::Vector2i panningAnchor;
	float zoomLevel;

	/* Snap gameView's top-left edge to whole screen pixels (avoids dotted seams between tiles) */
	void alignGameViewToPixels();

public:
	void draw(const float dt) override;
	void update(const float dt) override;
	void handleInput() override;

	GameStateEditor(Game* game);
};

#endif /* GAME_STATE_EDITOR_H */
