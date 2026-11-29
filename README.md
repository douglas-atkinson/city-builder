# City Builder

A simple city-building simulation game written in C++20 using [SFML 3](https://www.sfml-dev.org/).

The project is in an early stage. In place so far:

- the core game loop, a state stack, and a simple GUI (menu) system
- a start screen with a **Load Game** button
- an editor that loads a city (a 64 × 64 isometric map plus its settings)
- in the editor, you can pan and zoom, pick a tile from a right-click menu, and drag to place
  it for money
- a daily simulation of population, jobs, goods, and taxes, shown in an info bar
- saving the city with `Ctrl+S`; the editor picks up the save the next time it opens

A fuller HUD and more simulation features are still to come.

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

The game loads everything it needs from a `media/` folder relative to the working directory:
images, the GUI font (`media/font.ttf`), and the city (`media/city_cfg.dat` and
`media/city_map.dat`). Every build copies `media/` next to the executable, so run the game
from the folder that contains `CityBuilder.exe`:

```sh
cd build/bin
./CityBuilder
```

The copy is done by a separate `CopyMedia` build target, which `CityBuilder` depends on. It
uses `cmake -E copy_directory_if_different`:

- It runs on every build, even when no code changed. If you only edit files in `media/`
  (for example `city_cfg.dat`), a normal build is enough to bring them across.
- Only new or changed files are copied.
- Files in the destination that you deleted from `media/` are not removed.

The game opens on the start screen. Click **Load Game** (or press `Space`) to open the editor
with the city loaded: your saved city if there is one, otherwise the supplied city (see
[Saving and loading](#saving-and-loading)).

The game prints messages to its console window, for example which folder the city was loaded
from, where it was saved, and any file errors.

### Controls

**Start screen**

| Input | Action |
|-------|--------|
| Mouse over **Load Game** | Highlights the button |
| Left click **Load Game** | Open the editor |
| `Space` | Open the editor |
| `Esc` | Quit |

**Editor**

| Input | Action |
|-------|--------|
| Right click | Open the tile menu at the mouse |
| Left click a menu entry | Choose that tile for placing (shown at the right of the info bar) |
| Left click outside the menu | Close the menu |
| Left mouse button + drag | Select a rectangle of tiles; the total cost is shown next to the mouse |
| Release left button | Place the chosen tile on the selected tiles, if you can afford it |
| Right click while dragging | Cancel the selection |
| Middle mouse button + drag | Pan the map (also closes the menu) |
| Mouse wheel up | Zoom in (×2) |
| Mouse wheel down | Zoom out (×2) |
| `Ctrl+S` | Save the city to `saves/` |
| `Esc` | Quit (does not save) |

**Anywhere**

| Input | Action |
|-------|--------|
| Window close button | Quit |
| Resize window | Background scales to fill the window. The start menu stays centred, and the editor's info bar stays along the bottom. In the editor, the map keeps its position and zoom. |

### Placing tiles

The tile menu offers:

| Entry | Tile | Cost per tile |
|-------|------|---------------|
| Flatten | Grass | $50 |
| Forest | Forest | $100 |
| Residential Zone | Residential | $300 |
| Commercial Zone | Commercial | $300 |
| Industrial Zone | Industrial | $300 |
| Road | Road | $100 |

The chosen tile starts as Flatten (grass). While you drag, selected tiles are shaded grey.
Only valid tiles count towards the cost:

- **Flatten** works on any tile except water and grass, so it also clears forest, roads, and
  zones.
- **Every other tile** can only be placed on grass. Use Flatten first to clear anything else.
- Tiles that already are the chosen type are always skipped.

The cost next to the mouse turns red when it reaches your funds. When you let go, the
tiles are placed only if you can afford all of them. Roads join up with neighbouring roads
automatically. Bulldozing a zone sends its people back to the pool of homeless or
unemployed people.

### The info bar

Along the bottom of the editor, from left to right:

| Entry | Shows |
|-------|-------|
| Day | Days since the city started (one day passes every second) |
| Funds | Money available for building |
| Population | Total population (homeless in brackets) |
| Employment | People who can work (unemployed in brackets) |
| Tile | The tile chosen for placing |

## The city simulation

`City` (`city.h` / `city.cpp`) owns the `Map` and runs the simulation. `City::update()`
advances one day every second, in three passes over the tiles, which are visited in a random
order shuffled once when the editor opens:

1. **People and jobs.**
   - Residential zones take up to 4 people per day from the population pool (the homeless),
     and their population changes with the birth and death rates.
   - Commercial and industrial zones hire from the employment pool (the unemployed). Higher
     taxes make them less likely to hire.
   - Industrial zones also extract resources from the ground. Each tile starts with 255.
2. **Manufacturing.** Industrial zones collect resources from other industrial zones in the
   same road-connected region and turn them into goods.
3. **Trade.** Commercial zones buy goods from connected industry. Their revenue depends on the
   goods they get and on how many residents live in their region.

Zones whose population is at its limit occasionally grow to the next building level, which
raises the limit. Tax income is added up as `earnings` each day, and every 30 days the
earnings are added to `funds`. Income comes from three taxes, each 5% by default:

- residential tax on housed residents
- commercial tax on shop revenue
- industrial tax on goods sold

"Connected" means linked by a chain of roads and zones. The regions are recalculated
whenever tiles change (`City::tileChanged()`).

The supplied `city_cfg.dat` starts the city with **$10000** and **500 homeless residents**
(`populationPool=500`). They move into residential zones as soon as you build some. Change
the number in the config file to start with a bigger or smaller population.

## City files

A city named `city` is stored as two files, `city_cfg.dat` and `city_map.dat`. The supplied
starting city is in `media/`; saved cities use the same two files in `saves/` (see
[Saving and loading](#saving-and-loading)).

### `city_cfg.dat` – settings

A text file of `key=value` lines. Keys that are missing keep their defaults:

| Key | Meaning | Default |
|-----|---------|---------|
| `width`, `height` | Map size in tiles (must match the map file) | 0 (empty map) |
| `day` | Current day | 0 |
| `funds` | Money available | 0 |
| `earnings` | Earnings so far this month | 0 |
| `populationPool` | Homeless residents | 0 |
| `employmentPool` | Unemployed workers | 0 |
| `population`, `employable` | City totals | 0 |
| `birthRate`, `deathRate` | Daily birth and death rates | 0.00055, 0.00023 |
| `residentialTax`, `commercialTax`, `industrialTax` | Tax rates | 0.05 each |

If the file is missing, an error is printed to the console and the map is empty.

### `city_map.dat` – tiles

A 64 × 64 grid of tiles drawn in an isometric (diamond) layout, with the camera centred on the
map. Each tile's footprint is 16 × 8 pixels at normal zoom; zone and road tiles use taller
sprites. The supplied map is grass and forest with a river running through it.

Tile types and their textures are set up in `Game::loadTiles()` (`game.cpp`):

| Tile | Texture | Notes |
|------|---------|-------|
| Grass | `grass.png` | |
| Forest | `forest.png` | |
| Water | `water.png` | Animated (4 frames); cannot be built on |
| Residential | `residential.png` | 6 building levels, 50 residents per level |
| Commercial | `commercial.png` | 4 building levels, 50 workers per level |
| Industrial | `industrial.png` | 4 building levels, 50 workers per level |
| Road | `road.png` | 11 variants, chosen by neighbouring roads |

The file is raw binary with no header: width × height tile records, row by row, 24 bytes each
(native byte order, little-endian on x86/x64):

| Field | Type | Bytes |
|-------|------|-------|
| Tile type (`TileType`: 0 Void, 1 Grass, 2 Forest, 3 Water, 4 Residential, 5 Commercial, 6 Industrial, 7 Road) | `int` | 4 |
| Tile variant | `int` | 4 |
| Transport region | `int` | 4 |
| Population | `double` | 8 |
| Stored goods | `float` | 4 |

## Saving and loading

Press `Ctrl+S` in the editor to save the city. Nothing is saved automatically, and quitting
does not save.

| Folder (next to the executable) | Contains | Written by |
|---------------------------------|----------|------------|
| `saves/` | Your saved city: `city_cfg.dat`, `city_map.dat` | `Ctrl+S` (the folder is created on the first save) |
| `media/` | The supplied starting city, plus textures and font | The build (copied from the project's `media/`) |

- **Saving** writes both files to `saves/` and overwrites the previous save. The game never
  writes to `media/`, so the supplied city is always left as it was.
- **Loading** happens when the editor opens. If both files exist in `saves/`, the saved city
  is loaded; otherwise the supplied city in `media/` is loaded.
- **Rebuilding** only refreshes `media/`. It never touches `saves/`, so your save survives.
- **To start over** with the supplied city, delete the `saves/` folder (or the two files in
  it).

Save files use the same formats as the supplied city files above. Settings are written with
10 significant digits so funds and populations are not rounded. Saving is refused if the map
is empty (for example after a failed load), so a bad load can never overwrite a good save.
The console shows where the city was saved, or why saving failed.

`saves/` is listed in `.gitignore`, in case the game is ever run from the project folder.

## The GUI

`gui.h` / `gui.cpp` provide a small menu system:

- `GuiStyle` – colours (body, border, text, plus highlighted versions), border size, and font.
  `Game::loadStyleSheets()` creates two styles, `"button"` and `"text"`, using the font that
  `Game::loadFonts()` loads from `media/font.ttf` as `"main_font"`.
- `GuiEntry` – one menu entry: a rectangle, its text, and the message it returns when clicked.
- `Gui` – a list of entries laid out vertically or horizontally. It is drawable and
  transformable.
  - Set its position and origin, then call `show()` to lay the entries out.
  - `getEntry(mousePos)` returns the entry under the mouse, or -1.
  - `highlight(entry)` highlights one entry.
  - `activate(mousePos)` returns the message of the entry under the mouse, or `"null"`.
  - `setEntryText(entry, text)` changes an entry's text.

Each state keeps its menus in a `std::map<std::string, Gui>`:

| State | Gui | Contents |
|-------|-----|----------|
| Start screen | `"menu"` | **Load Game** button (message `"load_game"`) |
| Editor | `"rightClickMenu"` | Tile menu; each entry's message is the tile's name in the tile atlas |
| Editor | `"selectionCostText"` | Cost shown next to the mouse while selecting (`"text"` style) |
| Editor | `"infoBar"` | Horizontal bar of 5 entries along the bottom, updated every frame |

## Project layout

```
city-builder/
├── CMakeLists.txt          Build script (fetches SFML, CopyMedia target copies media/ every build)
├── CMakeSettings.json      Visual Studio CMake configuration
├── media/                  Textures, font, and the city (city_cfg.dat, city_map.dat)
└── src/
    ├── main.cpp                Entry point – creates Game and pushes the start state
    ├── game.h / game.cpp       Window, textures, tile atlas, fonts, styles, state stack, main loop
    ├── game_state.h / .cpp     Abstract base class for game states
    ├── game_state_start.*      Start screen state with the Load Game menu
    ├── game_state_editor.*     Editor state: map view, tile menu, selection and placing, info bar
    ├── city.*                  City: settings, simulation, placing tiles (bulldoze), load/save (media/ or saves/)
    ├── gui.*                   GUI system: styles, menu entries, menus
    ├── map.*                   Map: load/save, isometric drawing, selection, connected regions, road directions
    ├── texture_manager.*       Loads textures once and hands out references by name
    ├── animation_handler.*     Sprite-sheet animation (frame selection over time)
    └── tile.*                  Map tile: type, sprite/animation, cost, population, production
```

### How it fits together

- `Game` owns these, and runs the main loop:
  - the `sf::RenderWindow` and the `TextureManager`
  - the shared background sprite
  - the tile atlas (one prototype `Tile` per tile type)
  - the fonts and GUI style sheets
  - a stack of `GameState` pointers

  `gameLoop()` runs the top state's `handleInput()`, `update(dt)`, and `draw(dt)` every
  frame (capped at 60 FPS).
- Each state handles its own window events and owns its own `sf::View`s.
- Clicking **Load Game** (or pressing `Space`) on the start screen pushes a
  `GameStateEditor` on top of the stack.
- The editor owns a `City`, which loads `city_cfg.dat` and then its `Map`, from `saves/` if
  a save exists, otherwise from `media/`. The map copies tiles from the atlas as it reads
  `city_map.dat`. `Ctrl+S` calls `City::save()`, which writes both files to `saves/`.
- The editor draws three layers:
  1. the background, in `guiView` (fixed to the window)
  2. the map, in `gameView` (the camera that pans and zooms)
  3. its GUIs, in `guiView` again
- `GameStateEditor::update()` calls `City::update(dt)` and refreshes the info bar.
- When you drag with the left button:
  1. The editor converts the mouse position from screen to map tile coordinates.
  2. It calls `Map::select()`, which marks each tile in `Map::selected` as selected or
     invalid. `Map::draw()` shades those tiles.
  3. On release, `City::bulldoze()` copies the chosen tile from the atlas onto every
     selected tile.
  4. The funds are charged, and `City::tileChanged()` updates road directions and regions.

## Project history

The code was originally written for CMake 3.0, SFML 2.x, and C++11, and has been ported to
CMake 3.28, SFML 3.1, and C++20. The port was kept as small as possible. The main changes
were:

- the SFML 3 event API (`pollEvent()` returning `std::optional<sf::Event>`)
- vector-based `setSize` / `setScale`
- scoped `sf::Keyboard::Key` values
- sprites that must be constructed with a texture

A few existing bugs were also fixed so the game builds and runs.

## Roadmap

- More than one save (choose a city name, or a load menu on the start screen)
- An on-screen "saved" message instead of only the console
- More HUD: tax controls, a pause / speed control, and messages
- Immigration, so the population can keep growing after the starting pool is used up
- Code clean-up (ownership of states, resource management)
