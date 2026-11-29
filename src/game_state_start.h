#ifndef GAME_STATE_START_H
#define GAME_STATE_START_H

#include <SFML/Graphics.hpp>
#include <map>
#include <string>

#include "game_state.h"
#include "gui.h"

class GameStateStart : public GameState {
private:
	sf::View view;
	std::map<std::string, Gui> guiSystem;
	void loadgame();

public:
	virtual void draw(const float dt) override;
	virtual void update(const float dt) override;
	virtual void handleInput() override;

	GameStateStart(Game* game);
};


#endif /* GAME_STATE_START_H */
