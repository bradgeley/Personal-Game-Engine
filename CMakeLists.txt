cmake_minimum_required(VERSION 3.15)
project(PersonalGameEngine)

set(CMAKE_CXX_STANDARD 17)

# Which game to build (its folder name at the repo root, e.g. Daley or Louganis)
set(GAME "Daley" CACHE STRING "Game folder to build")

# Add engine
add_subdirectory(Engine/Code/Engine)

# Add game
add_subdirectory(${GAME}/Code/Game)
