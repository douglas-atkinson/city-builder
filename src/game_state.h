#ifndef GAME_STATE_H
#define GAME_STATE_H

#include "game.h"

class GameState {
public:
	Game* game;

	explicit GameState(Game* game);
	virtual ~GameState() = default;

	virtual void draw(const float dt) = 0;
	virtual void update(const float dt) = 0;
	virtual void handleInput() = 0;
};

#endif /* GAME_STATE_H */
