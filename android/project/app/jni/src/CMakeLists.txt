cmake_minimum_required(VERSION 3.6)

project(mk64_player)

if(NOT TARGET SDL3::SDL3)
    find_package(SDL3 CONFIG REQUIRED)
endif()

set(PLAYER_SRC ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../src)

add_library(main SHARED
    ${PLAYER_SRC}/main.cpp
)
target_include_directories(main PRIVATE ${PLAYER_SRC})
target_link_libraries(main PRIVATE SDL3::SDL3 log)
