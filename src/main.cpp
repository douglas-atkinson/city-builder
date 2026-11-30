#include <memory>
#include "game.h"
#include "game_state_start.h"

int main() {
	Game game;

	game.pushState(std::make_unique<GameStateStart>(&game));
	game.gameLoop();

	return 0;
}
