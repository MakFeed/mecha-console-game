cmake_minimum_required(VERSION 3.16)
project(mech_duel LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(mech_duel
    src/game.cpp
    src/json_parser.cpp
    src/main.cpp
    src/text_database.cpp
    src/world.cpp
)

target_include_directories(mech_duel PRIVATE include)
