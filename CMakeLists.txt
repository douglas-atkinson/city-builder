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
    "src/*.hpp"
    "src/*.cpp"
)

add_executable(CityBuilder ${CITYBUILDER_SRC})

target_compile_features(CityBuilder PRIVATE cxx_std_20)
target_link_libraries(CityBuilder PRIVATE SFML::Graphics SFML::Window SFML::System)

# Copy media/ next to the executable so relative paths like "media/background.png" resolve
add_custom_command(TARGET CityBuilder POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/media" "$<TARGET_FILE_DIR:CityBuilder>/media"
)

