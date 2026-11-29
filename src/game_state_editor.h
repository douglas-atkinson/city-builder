#ifndef GAME_STATE_EDITOR_H
#define GAME_STATE_EDITOR_H

#include <SFML/Graphics.hpp>
#include "game_state.h"
#include "map.h"

enum class ActionState {NONE, PANNING};

class GameStateEditor : public GameState {
private:
	ActionState actionState;
	sf::View gameView;
	sf::View guiView;

	Map map;

	sf::Vector2i panningAnchor;
	float zoomLevel;

public:
	void draw(const float dt) override;
	void update(const float dt) override;
	void handleInput() override;

	GameStateEditor(Game* game);
};

#endif /* GAME_STATE_EDITOR_H */
