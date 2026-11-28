#ifndef GAME_HPP
#define GAME_HPP

#include <stack>
#include <SFML/Graphics.hpp>

class GameState;

class Game {
public:
	std::stack<GameState*> states;

	sf::RenderWindow window;

	sf::Texture backgroundTexture;               // must be declared before background
	sf::Sprite background{ backgroundTexture };

	void pushState(GameState* state);
	void popState();
	void changeState(GameState* state);
	GameState* peekState();

	void gameLoop();

	Game();
	virtual ~Game();
};


#endif /* GAME_HPP */