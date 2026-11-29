# City Builder

A simple city-building simulation game written in C++20 using [SFML 3](https://www.sfml-dev.org/).

The project is in an early stage. The core game loop, a state stack, a start screen, and an
editor that loads a 64 × 64 isometric map and lets you pan and zoom around it are in place;
tile editing and city simulation are still to come.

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

The game loads its images, font, and map from a `media/` folder relative to the working directory.
The build copies `media/` next to the executable automatically after every build, so run the
game from the folder that contains `CityBuilder.exe`:

```sh
cd build/bin
./CityBuilder
```

The game opens on the start screen. Press `Space` to open the editor and see the map.

### Controls

**Start screen**

| Input | Action |
|-------|--------|
| `Space` | Open the editor (map view) |
| `Esc` | Quit |

**Editor**

| Input | Action |
|-------|--------|
| Middle mouse button + drag | Pan the map |
| Mouse wheel up | Zoom in (×2) |
| Mouse wheel down | Zoom out (×2) |
| `Esc` | Quit |

**Anywhere**

| Input | Action |
|-------|--------|
| Window close button | Quit |
| Resize window | Background scales to fill the window; in the editor the map keeps its position and zoom |

## The map

The editor loads `media/city_map.dat` when it opens: a 64 × 64 grid of tiles drawn in an
isometric (diamond) layout, with the camera centred on the map. Each tile's footprint is
16 × 8 pixels at normal zoom; zone and road tiles use taller sprites. The current map is
grass and forest with a river running through it.

Tile types and their textures are set up in `Game::loadTiles()` (`game.cpp`):

| Tile | Texture | Notes |
|------|---------|-------|
| Grass | `grass.png` | |
| Forest | `forest.png` | |
| Water | `water.png` | Animated (4 frames) |
| Residential | `residential.png` | 6 building levels |
| Commercial | `commercial.png` | 4 building levels |
| Industrial | `industrial.png` | 4 building levels |
| Road | `road.png` | 11 variants, chosen by neighbouring roads |

### Map file format

`city_map.dat` is a raw binary file with no header: 64 × 64 = 4096 tile records, row by row,
24 bytes each (native byte order, little-endian on x86/x64):

| Field | Type | Bytes |
|-------|------|-------|
| Tile type (`TileType`: 0 Void, 1 Grass, 2 Forest, 3 Water, 4 Residential, 5 Commercial, 6 Industrial, 7 Road) | `int` | 4 |
| Tile variant | `int` | 4 |
| Transport region | `int` | 4 |
| Population | `double` | 8 |
| Stored goods | `float` | 4 |

`Map::load()` reads this format and `Map::save()` writes it. If the file is missing, the
editor shows an empty map and an error is printed to the console. Saving is implemented but
not yet hooked up to any control.

## Project layout

```
city-builder/
├── CMakeLists.txt          Build script (fetches SFML, copies media/ after build)
├── CMakeSettings.json      Visual Studio CMake configuration
├── media/                  Textures, font, and the map file (city_map.dat)
└── src/
    ├── main.cpp                Entry point – creates Game and pushes the start state
    ├── game.h / game.cpp       Window, textures, tile atlas, state stack, main loop
    ├── game_state.h / .cpp     Abstract base class for game states
    ├── game_state_start.*      Start screen state
    ├── game_state_editor.*     Editor state: shows the map, pan and zoom
    ├── map.*                   Map: load/save, isometric drawing, connected regions, road directions
    ├── texture_manager.*       Loads textures once and hands out references by name
    ├── animation_handler.*     Sprite-sheet animation (frame selection over time)
    └── tile.*                  Map tile: type, sprite/animation, population, production
```

### How it fits together

- `Game` owns the `sf::RenderWindow`, the `TextureManager`, the shared background sprite, the
  tile atlas (one prototype `Tile` per tile type), and a stack of `GameState` pointers.
  `gameLoop()` runs the top state's `handleInput()`, `update(dt)`, and `draw(dt)` every
  frame (capped at 60 FPS).
- Each state handles its own window events and owns its own `sf::View`s.
- Pressing `Space` on the start screen pushes a `GameStateEditor` on top of the stack.
- The editor owns a `Map`, which copies tiles from the atlas as it reads the map file. It
  draws the background in `guiView` (fixed to the window) and the map in `gameView` (the
  camera that pans and zooms).

## Project history

The code was originally written for CMake 3.0, SFML 2.x, and C++11, and has been ported to
CMake 3.28, SFML 3.1, and C++20. The port was kept as small as possible: mainly the SFML 3
event API (`pollEvent()` returning `std::optional<sf::Event>`), vector-based `setSize` /
`setScale`, scoped `sf::Keyboard::Key` values, and sprites that must be constructed with a
texture. A few existing bugs were also fixed so the game builds and runs.

## Roadmap

- Tile editing in the editor: select tiles and place grass, forest, water, roads, and zones
- Save the map from the editor (`Map::save()` already exists)
- GUI in `guiView` (tile picker, money, population) using `media/font.ttf`
- City simulation (population, zones, economy)
- Code clean-up (ownership of states, resource management)
