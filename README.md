# City Builder

A simple city-building simulation game written in C++20 using [SFML 3](https://www.sfml-dev.org/).

The project is in an early stage. The core game loop, a state stack, a start screen, and an
empty editor state are in place; city simulation and tile editing are still to come.

## Requirements

| Tool | Version |
|------|---------|
| CMake | 3.28 or newer |
| C++ compiler | C++20 support (tested with MSVC from Visual Studio 2026) |
| Git | Needed by CMake to fetch SFML |
| SFML | 3.1.0 – downloaded and built automatically, no separate install needed |

SFML and its dependencies are fetched with CMake's `FetchContent` the first time the project
is configured, so the first configure needs an internet connection and takes a little longer.

On Linux, SFML needs some system development packages (X11, OpenGL, udev, etc.). See the
[SFML build documentation](https://www.sfml-dev.org/tutorials/3.0/getting-started/build-from-source/)
for the list for your distribution.

## Building

### Visual Studio

1. Open the project folder in Visual Studio (**File → Open → Folder**).
2. Visual Studio picks up `CMakeLists.txt` and `CMakeSettings.json` and configures the
   `x64-Debug` configuration automatically.
3. Select `CityBuilder.exe` as the startup item and build/run.

Build output goes to `out/build/<configuration>/`.

### Command line

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

The executable is written to `build/bin/` (with a multi-config generator such as the Visual
Studio generator it is `build/bin/<Config>/`).

## Running

The game loads its images and font from a `media/` folder relative to the working directory.
The build copies `media/` next to the executable automatically after every build, so run the
game from the folder that contains `CityBuilder.exe`:

```sh
cd build/bin
./CityBuilder
```

### Controls

| Input | Action |
|-------|--------|
| `Space` | Start screen → open the editor |
| `Esc` | Quit |
| Window close button | Quit |
| Resize window | Background scales to fill the window |

## Project layout

```
city-builder/
├── CMakeLists.txt          Build script (fetches SFML, copies media/ after build)
├── CMakeSettings.json      Visual Studio CMake configuration
├── media/                  Textures and font used by the game
└── src/
    ├── main.cpp                Entry point – creates Game and pushes the start state
    ├── game.h / game.cpp       Window, background texture, state stack, main loop
    ├── game_state.h / .cpp     Abstract base class for game states
    ├── game_state_start.*      Start screen state
    ├── game_state_editor.*     Editor state (city editing – work in progress)
    ├── texture_manager.*       Loads textures once and hands out references by name
    ├── animation_handler.*     Sprite-sheet animation (frame selection over time)
    └── tile.*                  Map tile: type, sprite/animation, population, production
```

### How it fits together

- `Game` owns the `sf::RenderWindow`, the shared background sprite, and a stack of
  `GameState` pointers. `gameLoop()` runs the top state's `handleInput()`, `update(dt)`, and
  `draw(dt)` every frame (capped at 60 FPS).
- Each state handles its own window events and owns its own `sf::View`s. On a resize it
  resizes and re-centres its views and rescales the background to fill the window.
- Pressing `Space` on the start screen pushes a `GameStateEditor` on top of the stack.

## Project history

The code was originally written for CMake 3.0, SFML 2.x, and C++11, and has been ported to
CMake 3.28, SFML 3.1, and C++20. The port was kept as small as possible: mainly the SFML 3
event API (`pollEvent()` returning `std::optional<sf::Event>`), vector-based `setSize` /
`setScale`, scoped `sf::Keyboard::Key` values, and sprites that must be constructed with a
texture. A few existing bugs were also fixed so the game builds and runs.

## Roadmap

- Tile map and the other tile textures in `media/` (grass, forest, water, road, zones)
- Editor interaction: camera panning/zooming with `gameView`, GUI with `guiView`
- City simulation (population, zones, economy)
- Code clean-up (ownership of states, resource management)
