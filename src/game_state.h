#ifndef GAME_STATE_H
#define GAME_STATE_H

class Game;   // a state only holds a pointer; .cpp files that use Game include game.h

class GameState {
public:
	Game* game;

	explicit GameState(Game* game);
	virtual ~GameState() = default;

	/* Called once per frame by Game::gameLoop(), in this order. Everything that changes
	 * the state happens in handleInput() and update(); draw() only draws it. */
	virtual void handleInput() = 0;
	virtual void update(const float dt) = 0;
	virtual void draw() const = 0;
};

#endif /* GAME_STATE_H */
