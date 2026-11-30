cmake_minimum_required(VERSION 3.28)
project(CityBuilder LANGUAGES CXX)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

include(FetchContent)

FetchContent_Declare(SFML
    GIT_REPOSITORY https://github.com/SFML/SFML.git
    GIT_TAG 3.1.0
    GIT_SHALLOW TRUE
    EXCLUDE_FROM_ALL
    SYSTEM
)
FetchContent_MakeAvailable(SFML)

# Show all useful warnings for our code (SFML's and GoogleTest's headers are SYSTEM, so they add none)
set(CITYBUILDER_WARNINGS "$<IF:$<CXX_COMPILER_ID:MSVC>,/W4,-Wall;-Wextra>")

# --- Game logic: the city, map, tiles, and simulation ---
# A separate library that does NOT link SFML, so the game logic can't start depending on it
# by accident (an SFML #include here would fail to build). The game and the tests use it.
set(CITYLOGIC_SRC
    src/tile.h src/tile.cpp
    src/map.h  src/map.cpp
    src/city.h src/city.cpp
    src/vec2.h
)
add_library(CityLogic STATIC ${CITYLOGIC_SRC})
target_include_directories(CityLogic PUBLIC src)
target_compile_features(CityLogic PUBLIC cxx_std_20)
target_compile_options(CityLogic PRIVATE ${CITYBUILDER_WARNINGS})

# --- The game: everything else in src/ (window, states, drawing, GUI) ---
file(GLOB CITYBUILDER_SRC CONFIGURE_DEPENDS
    "src/*.h"
    "src/*.cpp"
)
list(FILTER CITYBUILDER_SRC EXCLUDE REGEX "/src/(tile|map|city|vec2)\\.(h|cpp)$")   # in CityLogic

add_executable(CityBuilder ${CITYBUILDER_SRC})

target_compile_features(CityBuilder PRIVATE cxx_std_20)
target_compile_options(CityBuilder PRIVATE ${CITYBUILDER_WARNINGS})
target_link_libraries(CityBuilder PRIVATE CityLogic SFML::Graphics SFML::Window SFML::System)

# Copy media/ next to the executable so relative paths like "media/background.png" resolve.
# A custom target runs on every build (a POST_BUILD step only runs when the exe is relinked,
# so edits to media files alone were not copied); copy_directory_if_different only copies
# files that changed.
add_custom_target(CopyMedia ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
            "${CMAKE_SOURCE_DIR}/media" "$<TARGET_FILE_DIR:CityBuilder>/media"
    COMMENT "Copying media/ next to the executable"
    VERBATIM
)
add_dependencies(CityBuilder CopyMedia)

# --- Tests for the game logic (GoogleTest, no window or SFML needed) ---
option(CITYBUILDER_BUILD_TESTS "Build the game logic tests" ON)
if(CITYBUILDER_BUILD_TESTS)
    FetchContent_Declare(googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.15.2
        GIT_SHALLOW TRUE
        EXCLUDE_FROM_ALL
        SYSTEM
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)   # use the same C runtime as the game (MSVC)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)

    enable_testing()
    file(GLOB CITYLOGIC_TEST_SRC CONFIGURE_DEPENDS "tests/*.h" "tests/*.cpp")
    add_executable(CityLogicTests ${CITYLOGIC_TEST_SRC})
    target_compile_options(CityLogicTests PRIVATE ${CITYBUILDER_WARNINGS})
    target_link_libraries(CityLogicTests PRIVATE CityLogic GTest::gtest_main)

    include(GoogleTest)
    gtest_discover_tests(CityLogicTests DISCOVERY_MODE PRE_TEST)   # each test shows up in CTest / Test Explorer
endif()

