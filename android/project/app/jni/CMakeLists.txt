cmake_minimum_required(VERSION 3.6)

project(MK64Player)

# SDL3 source tree lives next to this project.
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../../SDL3-3.4.22 SDL)

# The player frontend is shared with the Windows build.
add_subdirectory(src)
