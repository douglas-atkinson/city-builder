#ifndef GAME_STATE_START_HPP
#define GAME_STATE_START_HPP

#include <SFML/Graphics.hpp>
#include "game_state.hpp"

class GameStateStart : public GameState {
private:
	sf::View view;
	void loadgame();

public:
	virtual void draw(const float dt) override;
	virtual void update(const float dt) override;
	virtual void handleInput() override;

	GameStateStart(Game* game);
};


#endif /* GAME_STATE_START_HPP */