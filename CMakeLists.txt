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

# Add the source files from src/
file(GLOB CITYBUILDER_SRC CONFIGURE_DEPENDS
    "src/*.h"
    "src/*.cpp"
)

add_executable(CityBuilder ${CITYBUILDER_SRC})

target_compile_features(CityBuilder PRIVATE cxx_std_20)
# Show all useful warnings for our code (SFML's headers are SYSTEM, so they add none)
target_compile_options(CityBuilder PRIVATE "$<IF:$<CXX_COMPILER_ID:MSVC>,/W4,-Wall;-Wextra>")
target_link_libraries(CityBuilder PRIVATE SFML::Graphics SFML::Window SFML::System)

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

