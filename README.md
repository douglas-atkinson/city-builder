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
| Git | Needed by CMake to fetch SFML and GoogleTest |
| SFML | 3.1.0 – downloaded and built automatically, no separate install needed |
| GoogleTest | 1.15.2 – for the tests; downloaded automatically |

SFML, its dependencies, and GoogleTest are fetched with CMake's `FetchContent` the first time
the project is configured, so the first configure needs an internet connection and takes a
little longer.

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

The project's own code is compiled with extra warnings: `/W4` on MSVC, `-Wall -Wextra` on GCC
and Clang. It currently builds with no warnings. SFML's and GoogleTest's headers are treated
as system headers, so they add none.

The build makes three targets:

| Target | What it is |
|--------|------------|
| `CityLogic` | Static library with the game logic (`tile`, `map`, `city`, `vec2`). It does not link SFML. |
| `CityBuilder` | The game. It links `CityLogic` and SFML. |
| `CityLogicTests` | The tests (see [Tests](#tests)). They link `CityLogic` and GoogleTest. |

## Tests

The game logic has automated tests in `tests/`, written with
[GoogleTest](https://github.com/google/googletest). The game logic doesn't use SFML, so the
tests run without opening a window. All 25 take about a second.

### Running the tests

- **Visual Studio:** build, then open **Test → Test Explorer**. Each test is listed
  separately; run them all, or one at a time.
- **Command line:**

  ```sh
  cmake --build build
  ctest --test-dir build --output-on-failure
  ```

  To run some of the tests, filter by name, e.g. `ctest --test-dir build -R MapRoads`.

The tests are built by default. To leave them out (and skip downloading GoogleTest), configure
with `-DCITYBUILDER_BUILD_TESTS=OFF`.

### What they cover

**`map_tests.cpp`**

| Test group | Checks |
|------------|--------|
| `MapProjection` | `worldToTile()` finds the right tile for every tile's centre; the corners of the diamond are where they should be |
| `MapSelect` | Selecting with the corners in either order; clamping off the map; blacklisted tiles marked invalid; clearing |
| `MapRegions` | Connected groups numbered in scan order, and old numbers reset; a 512 × 512 connected area (which used to overflow the stack) |
| `MapRoads` | Straight, crossroads, corner, and T-junction variants; a road with no road neighbours keeps its variant |
| `MapFileTest` | Save then load gives the same tiles (24 bytes each); a short file is filled with grass; an unknown tile type loads as grass; a missing file gives an empty map |

**`city_tests.cpp`**

| Test group | Checks |
|------------|--------|
| `CityTest` | Loading the settings and map; saving every setting in order; a saved city is loaded instead of the supplied one; an empty map is never saved; bulldozing a zone sends its residents back to the pool; a day lasts 5 s at normal speed, 10 s slow, 1 s fast; nothing happens while paused; changing speed keeps the progress through the day; the calendar (12 months of 30 days); residents move into a zone one a day; a month's taxes and upkeep are paid on the 1st, with exact amounts; the tax rate is set for all three taxes and kept between 0% and 20%; higher taxes bring fewer newcomers and make more people leave; totals counted when a new city loads, and kept from a saved city; demand for a new city, with empty homes, and as shops and jobs are built; the homeless and jobless leave (and a shrinking population loses workers); newcomers arrive when there are spare homes, more with spare jobs, and none while the homeless still need the homes |
| `PlacingTest` | Flatten clears forest but not water; roads and zones only go on grass, and never on their own type; nothing changes without enough funds; placed roads get directions and a region |
| `DebtTest` | A city in debt for 3 months in a row goes bankrupt and time stops; paying off the debt resets the count |

`CityTest` also checks the growth rules:
- A zone with a road 3 tiles away gets nobody; at 2 tiles, people move in.
- Desirability counts forest, water, parks (double), and industry (negative) within 2 tiles,
  and stays between −4 and +4.
- A home among forest fills at 1.5 a day, and one next to industry at 0.5.
- Parks can't be built below 1,000 people, and can be at 1,000.

Most city tests place a road next to their zones, since zones now need one. The slow output of
depleted industry isn't tested, because it depends on random numbers.

`CityTest` also checks zone problems:
- A shop on its own has no goods and few customers.
- Connecting industry, and homes with 100 residents, solves both.
- Industry with no shops, or with its resources used up, has problems.
- Grass, homes, roads, and tiles off the map have none.

`test_helpers.h` has the shared pieces:
- `makeAtlas()`: the game's tile types and costs
- `makeMap()` and `setTile()`: build a map in code, without a file
- `TempFolderTest`: runs a test in its own temporary folder, so tests that load and save
  cities never touch the real files

### Adding a test

Add a `TEST(...)` or `TEST_F(...)` to one of the files in `tests/`, or add a new `.cpp` file
there; the build picks it up automatically. Tests that read or write files should derive
their fixture from `TempFolderTest`. For tests that run the simulation, use
`advanceDays(city, n)`, which switches the city to fast speed and runs n days. `writeGrassCity()`
switches off births, deaths, and migration, so the results are exact. A test can switch one
back on by repeating its key later in the settings, e.g. `"homelessLeaveRate=0.01\n"`. Avoid
situations that depend on random numbers. `place(city, x, y, type)` puts a zone or road on one
tile.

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

The editor opens **paused**, so you can look around and plan before time starts. Press
`Space` to start the clock, and `Space` again whenever you want to stop and think.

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
| `Space` | Pause, or carry on at the speed from before the pause |
| `1` | Slow speed (also un-pauses) |
| `2` | Normal speed (also un-pauses) |
| `3` | Fast speed (also un-pauses) |
| `+` | Raise the tax rate by 1 point (up to 20%) |
| `-` | Lower the tax rate by 1 point (down to 0%) |
| `B` | Show or hide the [budget panel](#the-budget-panel) |
| `P` | Show or hide the red [problem highlighting](#problem-zones) (on to start) |
| Point at a tile | Show the [tile info](#tile-info) next to the mouse |
| `Ctrl+S` | Save the city to `saves/` |
| `Esc` | Quit (does not save) |

You can place tiles, use the menu, pan, zoom, change taxes, and save while the game is
paused. The number keys and `+` / `-` work on the main keyboard and on the number pad.
Holding a key down counts as one press.

**Anywhere**

| Input | Action |
|-------|--------|
| Window close button | Quit |
| Resize window | Background scales to fill the window. The start menu stays centred, and the editor's info bar stays along the bottom. In the editor, the map keeps its position and zoom. |

### Game speed

| Speed | Info bar | One game day | One month |
|-------|----------|--------------|-----------|
| Paused | `\|\|` | the clock is stopped | |
| Slow | `>` | 10 seconds | 5 minutes |
| Normal | `>>` | 5 seconds | 2½ minutes |
| Fast | `>>>` | 1 second | 30 seconds |

The calendar has 12 months of 30 days. Changing speed in the middle of a day keeps the
progress through that day.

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
| Park | Park | $200, once the city has had 1,000 people (see [Parks](#parks)) |

The chosen tile starts as Flatten (grass). While you drag, selected tiles are shaded grey.
Only valid tiles count towards the cost:

- **Flatten** works on any tile except water and grass, so it also clears forest, roads,
  parks, and zones.
- **Every other tile** can only be placed on grass. Use Flatten first to clear anything else.
- Tiles that already are the chosen type are always skipped.

**Zones need a road within 2 tiles** to work (see [Growth rules](#growth-rules)). Lay a road
first, and keep zones within 2 tiles of it.

The cost next to the mouse turns red when it reaches your funds. When you let go, the
tiles are placed only if you can afford all of them. Roads join up with neighbouring roads
automatically. Bulldozing a zone sends its people back to the pool of homeless or
unemployed people.

### The info bar

Along the bottom of the editor, from left to right:

| Entry | Shows |
|-------|-------|
| Date and speed | The date on the game calendar and the current speed, e.g. `12 Mar, Year 2  >>` (see [Game speed](#game-speed)) |
| Funds | Money available, with last month's result in brackets once a month has ended, e.g. `$12,345 (+$920)` |
| Population | Total population (homeless in brackets) |
| Employment | People who can work (unemployed in brackets) |
| Tile | The tile chosen for placing |

### The R/C/I meters

At the bottom right, just above the info bar, three bars show what the city needs (see
[Demand and migration](#demand-and-migration)):

| Bar | Colour | Up (more wanted) | Down (too much) |
|-----|--------|------------------|-----------------|
| **R** – residential | green | people are homeless or would move here: build homes | homes stand empty |
| **C** – commercial | blue | residents want more shops | more shop jobs than residents need |
| **I** – industrial | yellow | workers are unemployed: build jobs | more free jobs than unemployed workers |

A full bar means a shortfall (or surplus) of 50 or more people. The meters update as soon as
you build, even while the game is paused, so you can see the effect of a zone before time
starts.

### The budget panel

Press `B` to show or hide the budget panel at the top left. It shows:

| Line | Shows |
|------|-------|
| Tax rate | The current tax rate (change it with `+` / `-`) |
| Last month: taxes | Total taxes, and how much came from residential (R), commercial (C), and industrial (I) |
| Last month: upkeep | Total upkeep, split into roads and city services |
| Last month: result | Taxes minus upkeep: what was added to (or taken from) funds |
| This month so far | Taxes collected since the 1st, or a warning while in debt |

Before the first month has ended it explains that taxes are paid, and upkeep taken, on the
1st of each month.

**Debt and bankruptcy.**
- If funds are below zero on the 1st of a month, the panel opens by itself and warns
  `IN DEBT 1 month - bankrupt after 2 more!`.
- After **3 months in a row** in debt the city goes **bankrupt**. Time stops for good, and a
  message in the middle of the window says so. You can still look around and quit.
- Getting back above zero by the next 1st resets the count. You could raise taxes, for
  example, or bulldoze roads you don't need.
- You can't build without enough funds, so a city in debt can't spend its way deeper.

### Tile info

Point at a tile to see a small box about it next to the mouse:

| Tile | Shows |
|------|-------|
| Residential zone | Level, [desirability](#desirability) (e.g. `Desirability +3 (nature +5, industry -2)`), and residents / room (e.g. `Residents 37 / 100`) |
| Commercial zone | Level, workers / room, and customers in reach (residents in its connected region) |
| Industrial zone | Level, workers / room, goods in stock, and resources left (out of 255) |
| Park | The name, and `Makes homes within 2 tiles nicer` |
| Grass, forest, water, road | Just the name |

Zones also list any [problems](#problem-zones), e.g. `! No goods: connect it to industry`.
The box stays inside the window, and is hidden while you drag a selection, pan, or have the
tile menu open.

### Problem zones

Zones that can't do their job get a see-through **red diamond** over their ground, and their
tile info says why:

| Zone | Problem | Fix |
|------|---------|-----|
| Shop | No goods: there is no industry in its connected region | Connect it to industry (roads, or zones touching) |
| Shop | Few customers: fewer than 100 residents in its region | Connect homes to it |
| Any zone | No road: no road within 2 tiles, so it can't take people, hire, or grow | Build a road within 2 tiles |
| Industry | Goods unsold: there are no shops in its region | Connect it to shops |
| Industry | Resources used up: its 255 units are gone, so it works at 1/4 speed | Build new industry elsewhere for full output |

"Connected" means in the same region: linked by a chain of roads and zones. Press `P` to hide
or show the red highlighting. Problems are worked out again each day and whenever you build.

### Advice and milestones

A single line just above the info bar gives the most useful hint for right now, in this order:

1. In debt: raise taxes or bulldoze roads you don't need
2. On the first day while paused: build your town, then press `Space` to start the clock
3. A population milestone (see below), or why the Park can't be picked yet
4. Zones without a road, e.g. `4 zone tiles without a road: build roads within 2 tiles`
5. People are homeless (build homes), need jobs (build industry), or want shops
6. Other problem zones, with how many tiles have each problem, e.g.
   `3 shop tiles without goods: connect to industry`

When there's nothing to say, the line is hidden.

**Milestones.** When the population first reaches 1,000, 2,000, 5,000, 10,000, 20,000, or
50,000, the advice line announces it for 8 seconds. At 1,000 it also says that parks are
unlocked: `Population 1,000! Parks unlocked: build them near homes`. When you load a city,
milestones it has already passed aren't announced again.

### Growth rules

Three things decide how well zones grow: roads, desirability, and parks.

#### Road access

A zone needs a **road within 2 tiles** of it: anywhere in the 5 × 5 square around it. Without
one:
- nobody moves into a residential zone
- commercial and industrial zones don't hire, and industry doesn't produce
- the zone never grows a building level
- its homes and jobs don't count when deciding whether newcomers come, or in the
  [R/C/I meters](#the-rci-meters)

Such zones are highlighted red with the problem `No road`, and the advice line counts them.
People already living or working there stay. A 2-tile reach means a road can serve a block
two zones deep on each side.

#### Desirability

Homes care about what's around them, within 2 tiles (the 5 × 5 square, not counting the
home itself):

| Nearby tile | Points |
|-------------|--------|
| Forest or water | +1 each |
| Park | +2 each |
| Industrial zone | −2 each |

The total is the home's **desirability**, kept between −4 and +4. It changes how fast people
move in and how likely the home is to grow a level:

| Desirability | Moving in | Chance to grow a level when full |
|--------------|-----------|----------------------------------|
| +4 | 1.5 people a day | twice as likely |
| +2 | 1.25 a day | 1.5 times |
| 0 | 1 a day | as normal |
| −2 | 0.75 a day | half as likely |
| −4 | 0.5 a day | never |

So homes by the river, the forest, or a park fill and grow faster, and homes next to industry
fill slowly and stay small. Keep industry at least 3 tiles from homes. The tile info for a home
shows its desirability and where it comes from.

#### Parks

A park is a $200 tile with paths, bushes, and flowers. It's the strongest boost to
desirability: +2 for every home within 2 tiles.
- **Unlocked at 1,000 people.** Until the city has had 1,000 people, the tile menu shows
  `Park (at 1,000 people)`, and picking it only shows when parks unlock.
- **Once unlocked, parks stay unlocked,** even if the population falls again. The city
  remembers the most people it has had (the `peakPopulation` setting, which is saved).
- **Placing:** parks go on grass, like zones and roads, and Flatten clears them.
- Parks aren't zones: they need no road, and have no problems.

#### Industry that has run out

Each industrial tile has 255 units of resources in its ground, and uses one on most days. Once
they are used up, the industry doesn't stop: it still makes something on about 1 day in 4, as
if importing. Its tile info warns `Resources used up: works at 1/4 speed`. For full output,
build new industry on fresh ground.

## The city simulation

`City` (`city.h` / `city.cpp`) owns the `Map` and runs the simulation.

`City::update(dt)` advances game time by `dt` real seconds, at the city's speed (see
[Game speed](#game-speed)):
- `setSpeed()` and `getSpeed()` set and read the speed.
- `date()` gives today's date on the calendar.
- The city tracks how far through the current day it is, so changing speed keeps that
  progress.

At the start of each new day it runs the day's simulation, in three passes over the tiles,
which are visited in a random order shuffled when the city loads:

1. **People and jobs** (`distributePeople()`).
   - Residential zones take people from the population pool (the homeless): 1 a day, more
     or less with [desirability](#desirability) (0.5 to 1.5). So a zone fills over about 50
     days. Their population changes with the birth and death rates.
   - Commercial and industrial zones hire from the employment pool (the unemployed), up to 4
     people at a time. Higher taxes make them less likely to hire.
   - Industrial zones also extract resources from the ground. Each tile starts with 255. Once
     they're used up, industry still produces on about 1 day in 4.
   - Zones without a [road within 2 tiles](#road-access) do none of this. Their residents'
     births and deaths still happen.
2. **Manufacturing** (`manufacture()`). Industrial zones collect resources from other
   industrial zones in the same road-connected region and turn them into goods.
3. **Trade** (`trade()`). Commercial zones buy goods from connected industry, and sell them
   to the residents in their region. A shop sells everything it has with 100 or more
   residents in its region, and proportionally less with fewer.

After the passes:
- Births and deaths change the homeless pool.
- People arrive and leave (`migrate()`, see [Demand and migration](#demand-and-migration)).
- The population and employment are updated.
- The day's taxes are collected (see [Budget and taxes](#budget-and-taxes)).
- Demand is updated.

On the 1st of each month, before the day's passes, the month's taxes are paid into funds
and the upkeep is taken (`payMonth()`).

Zones whose population is at its limit occasionally grow to the next building level, which
raises the limit (`growZone()`: a 1% chance per day at level 0, less at higher levels).

"Connected" means linked by a chain of roads and zones. The regions are recalculated
whenever tiles change (`City::tileChanged()`).

At the start of each day's manufacturing and trade passes, the zones are grouped by region,
keeping map order. Each zone then only looks at the zones in its own region, instead of
scanning the whole map. It sees the same zones in the same order as a full scan would, so the
results are the same.

The simulation's numbers have names at the top of `city.cpp`, so they are easy to find and
tune:
- `daysPerMonth` (30) and `monthsPerYear` (12)
- `secondsPerDaySlow` / `Normal` / `Fast` (10, 5, 1)
- `hireChancePercent` (15)
- `maxResidentsMovingInPerDay` (1) and `maxWorkersHiredPerDay` (4)
- `goodsPrice` (100), `shopRevenueNoise` (20), and `customersPerShop` (100)
- `zoneGrowthChance`
- `demandScale` (50 people for a full meter) and `shopJobsPerResident` (0.25)
- `residentIncomePerDay` (2), `roadUpkeepPerMonth` (5), and `serviceCostPerResidentPerMonth` (2)
- `maxTaxRate` (20%), `neutralTaxRate` (5%), and `taxSensitivity` (10% per point)
- `monthsInDebtToGoBankrupt` (3)

All random numbers come from one `std::mt19937`, seeded randomly, so every run plays out a
little differently.

The supplied `city_cfg.dat` starts the city with **$10000** and **500 homeless residents**
(`populationPool=500`). Once the clock is running, they move into residential zones, one per
zone per day. Change the number in the config file to start with a bigger or smaller
population.

### Budget and taxes

**Taxes** are collected every day and paid into funds on the 1st of the next month. There are
three, each a share of something the city produces:

| Tax | Collected on |
|-----|--------------|
| Residential | Each housed resident earns $2 a day. The homeless pay nothing. |
| Commercial | Shop sales: the value of the goods a shop sold, plus up to $19 more, limited by customers |
| Industrial | Goods sold by industry to shops ($100 each, less the industrial tax) |

**Upkeep** is taken on the 1st of each month:

| Upkeep | Cost per month |
|--------|----------------|
| Roads | $5 per road tile |
| City services | $2 per resident (housed or homeless) |

**The tax rate.**
- One rate applies to all three taxes. It is 5% to start, and `+` / `-` change it by 1 point,
  between 0% and 20% (`City::setTaxRate()` / `changeTaxRate()`).
- At 5%, a housed resident brings in $3 a month against $2 of services. Below about 4% the
  city loses money on every resident.
- **The residential tax changes migration.** At 5% migration is as set in the settings. Each
  point above 5% means 10% fewer newcomers and 10% more people leaving, and each point
  below 5% the reverse. At 15% nobody new comes, and people leave twice as fast; at 0%,
  half as many again come, and half as many leave.
- Shops and industry are already less likely to hire when their taxes are higher.

That's the trade-off: higher taxes bring in more money but slow growth, and lower taxes speed
growth but can put the city in debt.

**In debt.** If funds are below zero on the 1st, that month counts as a month in debt; after
3 in a row the city is bankrupt and time stops (`City::isBankrupt()`). See
[the budget panel](#the-budget-panel).

`City::getLastMonth()` returns last month's `Budget`: taxes by type, upkeep by type, and the
result. It is empty until a month has ended. `getThisMonth()` gives the taxes collected so
far, and `getMonthsInDebt()` the months in debt in a row.

In a 3-year test of a starter town at 5% tax, the city made about +$1,000 to +$2,600 a month
and ended with about $57,000. Before the budget it had ended with $260,000, because shop
income was miscounted and nothing cost money except building.

### Problems and regions

After each day, and whenever tiles change, `City::updateProblems()` works out:
- **What each connected region contains** (`RegionInfo`): residents, shop tiles, and
  industrial tiles. `regionInfo(region)` reads it.
- **Each zone tile's problems,** as `ZoneProblem` flags: `NoGoods`, `FewCustomers`,
  `NoShops`, `NoResources`, and `NoRoad` (see [Problem zones](#problem-zones)).
  - `zoneProblems(x, y)` gives one tile's flags.
  - `getProblemFlags()` gives every tile's, which `MapRenderer` uses for the red diamonds.
  - `getProblemCounts()` gives how many tiles have each problem, for the advice line.
- `resourcesLeft(x, y)` gives the resources left under a tile.

Before that, `City::updateSurroundings()` works out, for every tile, whether it has a road
within 2 tiles and (for homes) its desirability. The day's passes, demand, and problems all
use these. The underlying functions can also be called directly:
- `roadNearby(x, y)` checks for a road within 2 tiles of a tile.
- `desirabilityAt(x, y)` returns a `Desirability`: its nature points, industry points, and
  score.
- `parksUnlocked()` says whether parks can be built yet, and `parkUnlockPopulation()` gives
  the population that unlocks them (1,000).

The growth constants are at the top of `city.cpp`:
- `roadAccessRadius` (2) and `desirabilityRadius` (2)
- `naturePerForestOrWater` (1), `naturePerPark` (2), `industryPenalty` (2), and
  `maxDesirability` (4)
- `moveInChangePerPoint` (0.125) and `growthChangePerPoint` (0.25)
- `parksUnlockAt` (1,000)
- `depletedIndustryOneDayIn` (4)

### Demand and migration

People come to the city, and leave it, once a day (`City::migrate()`).

**Arriving.** Newcomers only come when there are **spare homes**: empty homes that the
homeless don't already need.
- `baseArrivals` people (default 2) come each day anyway.
- `jobAttraction` more come per spare job (default 0.1). A spare job is one the unemployed
  don't already fill, so 50 spare jobs bring 5 more a day.
- Arrivals never exceed the number of spare homes.
- Newcomers arrive homeless and move into zones over the following days, one per zone per day.

**Leaving.** Each day:
- `homelessLeaveRate` of the homeless (default 1%) give up and leave.
- `unemployedLeaveRate` of the unemployed who have no free job to go to (default 1%) leave,
  and so do their households. Half the population can work, so each leaving worker takes 2
  residents.

People leave from the homeless first, then from residential zones.

**Workers.** Half of everyone who arrives (or leaves) can work, so arrivals join the
unemployed, and departures leave from it. Before, a shrinking population added workers by
mistake; it now removes them.

**Demand** (`City::getDemand()`) measures what the city is short of, in people. 50 people is
a full meter (+1), and the same surplus is −1:

| Demand | Calculation |
|--------|-------------|
| Residential | homeless + would-be newcomers − empty homes |
| Commercial | shop jobs wanted (1 per 4 residents) − shop jobs in commercial zones |
| Industrial | unemployed workers − free jobs |

Demand is recalculated at the end of each day, and whenever tiles change (placing or
bulldozing). It's shown as the [R/C/I meters](#the-rci-meters).

**What this means for play:**
- Homes alone bring people, but without jobs they become unemployed and start leaving.
- Jobs bring more newcomers, but only if there are homes for them.
- Shops are needed as the population grows.
- Zones that are full occasionally grow a building level, adding homes or jobs, so a
  balanced city keeps growing by itself.

**Totals at load.** When a city loads without totals in its settings (like the supplied city,
which only has `populationPool`), the population, employable, and unemployed totals are
counted straight away. So the info bar is right before the first day: for the supplied city,
`500 (500)` and `250 (250)`. A saved city's totals are kept as saved.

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
| `residentialIncome`, `commercialIncome`, `industrialIncome` | Taxes collected so far this month (paid on the 1st) | 0 |
| `monthsInDebt` | Months in a row that ended in debt (3 = bankrupt) | 0 |
| `peakPopulation` | The most people the city has ever had; 1,000 or more unlocks parks | the population when loaded, if higher |
| `populationPool` | Homeless residents | 0 |
| `employmentPool` | Unemployed workers | 0 |
| `population`, `employable` | City totals | counted from the city's people if missing |
| `birthRate`, `deathRate` | Daily birth and death rates | 0.00055, 0.00023 |
| `baseArrivals` | Newcomers per day when there are spare homes | 2 |
| `jobAttraction` | Extra newcomers per day for each spare job | 0.1 |
| `homelessLeaveRate` | Share of the homeless who leave each day | 0.01 |
| `unemployedLeaveRate` | Share of the jobless unemployed who leave (with their households) each day | 0.01 |
| `residentialTax`, `commercialTax`, `industrialTax` | Tax rates (the `+` / `-` keys change all three together) | 0.05 each |

Cities saved before the budget had an `earnings` key instead of the three income keys. They
still load; the old key is ignored, so at most part of one month's taxes is lost.

The four migration settings let you tune how fast the city grows and shrinks without
recompiling. For example, set `homelessLeaveRate=0` to make homeless people wait forever.
`employmentPool` is also counted from the city's people if it is missing.

`peakPopulation` is updated every day. When a city loads, it is raised to the loaded
population if that is higher, so an older save that already has 1,000 people gets parks
straight away. You can also set it in the settings file to unlock parks from the start, e.g.
`peakPopulation=1000`.

If the file is missing, an error is printed to the console and the map is empty. Unknown keys
are ignored.

Loading and saving both use one table of keys, `City::settings()`. To add a setting, add one
line there. `width` and `height` are handled separately because they describe the map.

### `city_map.dat` – tiles

A 64 × 64 grid of tiles drawn in an isometric (diamond) layout, with the camera centred on the
map. Each tile's footprint is 16 × 8 pixels at normal zoom; zone tiles use sprites two tiles
(16 px) tall. The supplied map is grass and forest with a river running through it.

Tile types are set up in `Game::loadTiles()` (`game.cpp`). Each type gets its game data (a
`Tile`) and how it looks (a `TileArt`, see [Drawing the map](#drawing-the-map)):

| Tile | Texture | Sprite height | Notes |
|------|---------|---------------|-------|
| Grass | `grass.png` | 1 tile | |
| Forest | `forest.png` | 1 tile | |
| Water | `water.png` | 1 tile | Animated (4 frames, ½ second each); cannot be built on |
| Residential | `residential.png` | 2 tiles | 6 building levels, 50 residents per level |
| Commercial | `commercial.png` | 2 tiles | 4 building levels, 50 workers per level |
| Industrial | `industrial.png` | 2 tiles | 4 building levels, 50 workers per level |
| Road | `road.png` | 1 tile | 11 variants, chosen by neighbouring roads |
| Park | `park.png` | 1 tile | Unlocked at 1,000 people; +2 desirability for homes within 2 tiles |

`park.png` was made from the grass tile: the same 16 × 8 diamond, with a sandy path, two bushes,
and a few flowers. Like all flat tiles it must stay inside its diamond (see
[How the map is drawn](#how-the-map-is-drawn)), so a replacement should keep the grass tile's
shape.

A road's variant comes from which of its four neighbours (left, right, up, down) are roads,
looked up in a 16-entry table in `Map::updateDirection()`:

| Variant | Shape |
|---------|-------|
| 0, 1 | straight (along x, along y) |
| 2 | crossroads |
| 3–6 | corners |
| 7–10 | T-junctions |

A road with no road neighbours keeps its variant.

The file is raw binary with no header: width × height tile records, row by row, 24 bytes each
(native byte order, little-endian on x86/x64):

| Field | Type | Bytes |
|-------|------|-------|
| Tile type (`TileType`: 0 Void, 1 Grass, 2 Forest, 3 Water, 4 Residential, 5 Commercial, 6 Industrial, 7 Road, 8 Park) | `int` | 4 |
| Tile variant | `int` | 4 |
| Transport region | `int` | 4 |
| Population | `double` | 8 |
| Stored goods | `float` | 4 |

The tile type numbers are stored in map files, so new types are only ever added at the end of
`TileType`; Park was added as 8. Older map files load unchanged, and a type the game doesn't
know (e.g. from a newer save) loads as grass.

`map.cpp` reads and writes these fields with two small helpers, `readValue()` and
`writeValue()`. A `static_assert` checks that `int`, `float`, and `double` have the sizes this
format assumes.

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

## Drawing the map

Game data and drawing are kept apart:

- **`Tile`** (`tile.h`) is game data only: type, variant, region, cost, population, building
  levels, production, and goods. It doesn't use SFML, and it is 40 bytes.
- **`TileArt`** (`map_renderer.h`) is how a tile type looks:
  - its texture
  - its sprite height in tiles
  - one animation per variant
- **`MapRenderer`** (`map_renderer.h` / `.cpp`) draws a `Map` using the `TileArt`. The editor
  owns one.

A tile type's sprite sheet has one row per variant (building level or road direction) and one
column per animation frame. Each frame is 16 px wide and 8 px × the sprite height tall.

### How the map is drawn

Every frame, the editor's `update()` calls `MapRenderer::update()`, after anything that can
change the map that frame. It advances the animations and rebuilds the vertex arrays (two
triangles per tile, in world coordinates). `MapRenderer` is an `sf::Drawable`, so the editor's
`draw()` draws it with `window.draw(mapRenderer)`, which only submits the batches:

1. **All flat tiles** (sprite height 1): one draw call per tile type, in any order.
2. **All buildings** (taller sprites): back to front, one draw call per run of neighbouring
   buildings that share a texture.

That is a handful of draw calls for the whole map instead of one per tile (4,096). Selected
tiles get a grey vertex colour.

If the editor passes the city's problem flags to `MapRenderer::update()` (it does while
problem highlighting is on), tiles with a problem also get a see-through red diamond over
their footprint. The diamonds are drawn last, in one extra draw call, with no texture. A colour
tint wouldn't work for this, because multiplying red into the blue shop sprites just makes them
darker blue.

This order gives the same picture as drawing every tile back to front, because of two
properties of the tile art:

- Flat sprites stay inside their own diamond and have no semi-transparent pixels, so they
  never overlap each other.
- No flat tile covers any part of a building; only buildings can cover the tiles behind them.

**New tile art must keep both properties**, or the draw order would show. For example, a tree
that sticks up above its tile should be given a sprite height of 2.

Each sprite sheet keeps its own texture, so texture sampling is unchanged. At normal zoom,
zoomed in, and at any window size, the map looks exactly as it did when each tile was drawn
on its own. Zoomed out (×2 or more), a few hundred pixels on borders between different tile
types can show the neighbouring tile's colour instead. You can't see this in practice.

### Animation

Animations are timed per tile type and variant, not per tile. `MapRenderer` creates one
`AnimationHandler` clock per type and variant when it is constructed, and every tile showing
that type and variant shares the clock.

All water tiles animate in step, as they always did. A zone that grows one level past its
last sprite row keeps showing the last row.

## The GUI

`gui.h` / `gui.cpp` provide a small menu system:

- `GuiStyle` – colours (body, border, text, plus highlighted versions), border size, and font.
  `Game::loadStyleSheets()` creates two styles, `"button"` and `"text"`, using the font that
  `Game::loadFonts()` loads from `media/font.ttf` as `"main_font"`.
- `GuiEntry` – one menu entry: a rectangle, its text, and the message it returns when clicked.
- `Gui` – a list of entries laid out vertically or horizontally. It is drawable and
  transformable.
  - Position it with `setPosition()` and `setOrigin()`. The entries are laid out relative to
    the `Gui`, so a move takes effect immediately.
  - A new `Gui` is hidden. `show()` and `hide()` make it visible or hidden.
  - `getEntry(mousePos)` returns the entry under the mouse, or -1 (also when hidden).
  - `highlight(entry)` highlights one entry (-1 for none).
  - `activate(mousePos)` returns the message of the entry under the mouse as a
    `std::optional<std::string>`, empty if the mouse isn't over an entry.
  - `setEntryText(entry, text)` changes an entry's text.
  - `setDimensions(size)` changes the size of each entry.

Each state keeps its menus as named members:

| State | Member | Contents |
|-------|--------|----------|
| Start screen | `menu` | **Load Game** button (message `"load_game"`) |
| Editor | `rightClickMenu` | Tile menu, built from the editor's `menuTiles[]` list of tile types; a click picks the tile by entry index |
| Editor | `selectionCostText` | Cost shown next to the mouse while selecting (`"text"` style) |
| Editor | `infoBar` | Horizontal bar of 5 entries along the bottom, updated every frame |
| Editor | `budgetPanel` | The [budget panel](#the-budget-panel): 6 lines at the top left, shown with `B` or while in debt; the debt line is highlighted |
| Editor | `bankruptMessage` | One line in the middle of the window, shown once the city is bankrupt (kept centred on resize) |
| Editor | `adviceLine` | One line centred just above the info bar: the [advice](#advice-and-milestones), hidden when empty |
| Editor | `tileInfo` | The [tile info](#tile-info) tooltip: up to 5 lines next to the mouse, drawn last so it is on top |

`Gui::setVisibleEntries(count)` draws only the first `count` entries, so the tooltip can use
1 line for grass and 5 for a shop with two problems.

The editor draws its menus in that order (info bar first), so the tile menu and the cost
text appear on top of the info bar.

`DemandMeters` (also in `gui.h`) draws the [R/C/I meters](#the-rci-meters): a dark panel
with three bars that grow up or down from a middle line, labelled R, C, and I. It is drawable
and transformable like `Gui`. `setValues(residential, commercial, industrial)` takes values
from −1 to +1. The editor keeps it at the bottom right (`placeDemandMeters()`, also on
resize), updates it every frame from `City::getDemand()`, and draws it after the info bar.

## Project layout

```
city-builder/
├── CMakeLists.txt          Build script (fetches SFML and GoogleTest; CityLogic, CityBuilder, CityLogicTests; copies media/)
├── CMakeSettings.json      Visual Studio CMake configuration
├── media/                  Textures (including park.png), font, and the city (city_cfg.dat, city_map.dat)
├── tests/                  Game logic tests: map_tests.cpp, city_tests.cpp, test_helpers.h
└── src/
    ├── main.cpp                Entry point – creates Game and pushes the start state
    ├── game.h / game.cpp       Window, textures, tile data and art, fonts, styles, state stack, main loop
    ├── game_state.h / .cpp     Abstract base class for game states
    ├── game_state_start.*      Start screen state with the Load Game menu
    ├── game_state_editor.*     Editor state: map view, tile menu, selection and placing, info bar
    ├── city.*                  City: settings, simulation passes, growth rules (roads, desirability, parks), placing tiles, load/save
    ├── gui.*                   GUI system: styles, menu entries, menus
    ├── map.*                   Map: load/save, isometric projection, selection, connected regions, road directions (no SFML)
    ├── map_renderer.*          TileArt (how a tile type looks) and MapRenderer (draws a Map in a few batches)
    ├── texture_manager.*       Loads textures once and hands out references by name
    ├── animation_handler.*     Sprite-sheet animation (frame selection over time)
    ├── tile.*                  Map tile game data only: type, variant, region, cost, population, production (no SFML, no display text)
    └── vec2.h                  Vec2i / Vec2f: tile and world coordinates for the game logic (no SFML)
```

### Layers

The code is in three layers:

| Layer | Files | Uses SFML? |
|-------|-------|------------|
| **Game logic**: the city, its map and tiles, the simulation, placement rules, saving | `tile.*`, `map.*`, `city.*`, `vec2.h` | No |
| **Drawing**: how tiles look, drawing the map, menus, textures, animation | `map_renderer.*`, `gui.*`, `texture_manager.*`, `animation_handler.*` | Yes |
| **Glue**: the window, the main loop, and the states that turn input into calls on the game logic and hand its data to the drawing code | `game.*`, `game_state*.*`, `main.cpp` | Yes |

- **The game logic doesn't depend on SFML.** It's built as its own library, `CityLogic`, which
  doesn't link SFML, so adding an SFML `#include` to it would fail to build. That's what lets
  the [tests](#tests) run without a window. It could also be reused with a different graphics
  library.
- **Coordinates:** the game logic uses `Vec2i` (map tile coordinates) and `Vec2f` (world
  coordinates) from `vec2.h`. They are converted to and from SFML's vectors only at the
  boundary:
  - the editor's `tileAt(pixel)` turns a mouse position into a tile, through the camera
  - `MapRenderer` turns `Map::tileToWorld()` into vertex positions

### How it fits together

- `Game` owns these, and runs the main loop:
  - the `sf::RenderWindow` and the `TextureManager`
  - the shared background sprite
  - the tile atlas (one prototype `Tile` per tile type) and the tile art (one `TileArt` per
    tile type), both keyed by `TileType`
  - the fonts and GUI style sheets
  - the stack of game states, owned through `std::unique_ptr`

  `gameLoop()` runs the top state's `handleInput()`, `update(dt)`, and `draw()` every frame
  (capped at 60 FPS).
  - Everything that changes happens in `handleInput()` and `update()`.
  - `draw()` is `const`, so it can only draw.
  - `popState()` deletes the removed state at the start of the next frame, so a state can
    safely pop itself.
  - On exit, `~Game()` deletes the states before the window and textures they use.
- Each state handles its own window events and owns its own `sf::View`s. The editor's
  `handleInput()` hands each event to its own handler (`onMouseMoved()`,
  `onMouseButtonPressed()`, `onResized()`, ...). Both states call `Game::fitBackground()`
  when the window is resized.
- Clicking **Load Game** (or pressing `Space`) on the start screen pushes a
  `GameStateEditor` on top of the stack.
- The editor owns a `City`, which loads `city_cfg.dat` and then its `Map`, from `saves/` if
  a save exists, otherwise from `media/`. The map copies tiles from the atlas as it reads
  `city_map.dat`. `Ctrl+S` calls `City::save()`, which writes both files to `saves/`.
- The editor draws three layers:
  1. the background, in `guiView` (fixed to the window)
  2. the map, in `gameView` (the camera that pans and zooms), drawn by its `MapRenderer`
  3. its GUIs, in `guiView` again
- `GameStateEditor::update()` does the following, in order:
  1. calls `City::update(dt)`
  2. calls `MapRenderer::update()`, with the problem flags while highlighting is on
  3. snaps the camera to whole screen pixels (avoids dotted seams between tiles)
  4. refreshes the info bar, the R/C/I meters, and the budget panel
  5. announces milestones and picks the advice line
  6. fills in the tooltip for the tile under the mouse
- When you drag with the left button:
  1. The editor converts the mouse position to map tile coordinates with `tileAt()`, which
     goes through the camera (`gameView`) and then `Map::worldToTile()`.
  2. It calls `City::selectForPlacing()`. That applies the placement rules and calls
     `Map::select()`, which marks each tile in `Map::selected` as selected or invalid.
     `MapRenderer` shades those tiles, and `City::selectionCost()` gives the cost shown next
     to the mouse.
  3. On release, it calls `City::placeOnSelection()`:
     - checks the funds
     - copies the chosen tile from the atlas onto every valid selected tile
       (`City::bulldoze()`)
     - charges the funds
     - calls `City::tileChanged()` to update road directions and regions

## Project history

The code was originally written for CMake 3.0, SFML 2.x, and C++11, and has been ported to
CMake 3.28, SFML 3.1, and C++20. The port was kept as small as possible. The main changes
were:

- the SFML 3 event API (`pollEvent()` returning `std::optional<sf::Event>`)
- vector-based `setSize` / `setScale`
- scoped `sf::Keyboard::Key` values
- sprites that must be constructed with a texture

A few existing bugs were also fixed so the game builds and runs.

### Code improvements

The code is being improved step by step without changing how the game looks or behaves.
After each step, save files are compared byte for byte with the previous build, and
screenshots pixel for pixel.

1. `int` sizes and coordinates instead of mixed `unsigned`/`int`. A single `Tile::region`.
   Tile prototypes looked up by `TileType` instead of by name.
2. Placement rules, selection cost, and placing moved from the editor into `City`. The
   isometric maths is in one place (`Map::tileToWorld()` / `worldToTile()`).
3. Tile data split from tile art; the map is drawn by `MapRenderer` in a handful of batches.
   - Draw calls for the map: 4,096 per frame → a handful.
   - Time in the editor's `draw()`: 18.2 → 3.9 ms (Debug build).
   - Memory per tile: 384 → 40 bytes.
4. Further improvements:
   - **Faster daily simulation.** Zones are grouped by region once a day, so each zone only
     looks at its own region. A seeded 730-day test with 2,022 zones gives identical results
     and saves, and runs 1.461 → 0.163 ms per simulated day (optimised build).
   - **Named GUI members** (`infoBar`, `rightClickMenu`, ...) instead of string lookups in a
     `std::map`.
   - **`Gui` uses its own transform**, so moving a menu needs no `show()` call.
     `activate()` returns `std::optional`.
   - **Game states owned by `std::unique_ptr`**, with no raw `new`/`delete` left.
   - **Drawing changes nothing.** Animations, vertex arrays, and camera snapping happen in
     `update()`, and `draw()` is `const`.
   - **Shared code.** `Game::fitBackground()` replaces the background code copied in both
     states, and the editor's input handling is split into one function per event.
   - **Skipped:** refreshing the info bar only when its values change. SFML already skips
     rebuilding text that hasn't changed, so the saving would have been about 50 µs per
     frame.
5. Smaller improvements, each checked against the previous code:
   - **Road directions from a lookup table.** A 4-bit neighbour mask and a 16-entry table
     replace a 3×3 grid and a 15-branch `if` chain. Identical results on 200 random maps
     (400,244 roads).
   - **Iterative region search.** An explicit stack replaces recursion. Identical regions
     on 300 random maps. A 512 × 512 connected area used to overflow the stack; it now
     works.
   - **One key table for the settings file.** It drives both loading and saving. Identical
     files with every key, an unknown key, and a missing value.
   - **Simulation tidied:**
     - named constants
     - `City::update()` split into named passes
     - zone growth moved from `Tile` to `City`
     - one random number generator instead of `rand()`
     
     Exactly the same results before the switch from `rand()`. After it, the results
     match statistically over 12 seeds.
   - **Display text out of `Tile`.** Tile names and costs are formatted by the editor, so
     `Tile` is pure data.
   - **Typed helpers for the binary map file** instead of `(char*)` casts. Identical output
     for the real map, a truncated file, and random bytes.
   - **Style:**
     - no `this->`
     - functional casts instead of C-style casts
     - `const` getters
     - fewer headers included
     - builds with no warnings at `/W4`, now on by default
6. **The game logic no longer uses SFML.** `Map` and `City` use the small `Vec2i` / `Vec2f`
   types from `vec2.h` instead of `sf::Vector2i` / `sf::Vector2f`, and convert only where
   they meet SFML (see [Layers](#layers)). `tile.cpp`, `map.cpp`, and `city.cpp` compile
   without SFML's include folder. A seeded 730-day test gives identical results and saves.

7. **Automated tests.** 25 GoogleTest tests for the game logic (see [Tests](#tests)). The game
   logic became the `CityLogic` library so the game and the tests share it.

   Writing the tests found a bug. `City::update()` visits the tiles in a shuffled order, but
   the order was only set up if the caller remembered to call `shuffleTiles()`. The editor
   did; anything else read past the end of an empty list on the first day. `City::load()` now
   sets up the order itself.

   To check the tests can catch mistakes, small errors were put into `map.cpp` on purpose
   (a wrong road variant, a misplaced half tile). Each made exactly the matching test fail.

That completes the planned improvements. Across all of them:
- The map is drawn with a handful of draw calls instead of 4,096.
- Each tile takes 40 bytes instead of 384.
- A simulated day takes about a tenth of the time.
- The game logic is separate from SFML and covered by automated tests.
- The game still looks and behaves the same.

The screenshot checks post their mouse and keyboard input straight to the game window, and
move the window away from the real mouse pointer first, so using the computer during a check
can't disturb it.

## Roadmap

- More than one save (choose a city name, or a load menu on the start screen)
- An on-screen "saved" message instead of only the console
- Making the game more fun, in this order:
  1. ~~A slower game clock with pause and speeds~~ (done: see [Game speed](#game-speed))
  2. ~~Demand and migration with R/C/I meters~~ (done: see
     [Demand and migration](#demand-and-migration))
  3. ~~A real budget with upkeep, adjustable taxes, and bankruptcy~~ (done: see
     [Budget and taxes](#budget-and-taxes))
  4. ~~Information and feedback: tile info, problem highlighting, advice, and milestones~~
     (done: see [Tile info](#tile-info), [Problem zones](#problem-zones), and
     [Advice and milestones](#advice-and-milestones))
  5. ~~Better growth rules: road access, desirability, parks unlocked at 1,000 people, and
     industry that keeps going slowly~~ (done: see [Growth rules](#growth-rules))
- More unlocks at later milestones (for example new zone types or bigger buildings)
- Desirability for shops and industry too (e.g. shops prefer busy places)
- More tests: the manufacturing and trade passes, and zone growth. These need control over
  the random numbers, for example by letting tests seed the city's generator.
