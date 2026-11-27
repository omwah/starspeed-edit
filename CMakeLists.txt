cmake_minimum_required(VERSION 3.25)
project(starspeed-saveed CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

set(STARSPEED_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../starspeed" CACHE PATH "starspeed checkout")
set(STARSPEED_BUILD_TESTS OFF CACHE BOOL "" FORCE)
# Only the libraries linked below are built.
add_subdirectory(${STARSPEED_DIR} starspeed EXCLUDE_FROM_ALL)

set(CURSES_NEED_WIDE TRUE)
find_package(Curses REQUIRED)

add_library(saveed_core STATIC src/save.cpp src/model.cpp)
target_include_directories(saveed_core PUBLIC src ${STARSPEED_DIR})
target_link_libraries(saveed_core PUBLIC starspeed::formats starspeed::save starspeed::import starspeed::vfs
  starspeed::game_world starspeed::game_trade starspeed::game_survey starspeed::game_combat)

add_executable(saveed src/main.cpp src/tui.cpp)
target_include_directories(saveed PRIVATE ${CURSES_INCLUDE_DIRS})
target_link_libraries(saveed PRIVATE saveed_core ${CURSES_LIBRARIES})

enable_testing()
# Loads edited saves in the port itself, so it links the whole campaign.
add_executable(saveed_tests EXCLUDE_FROM_ALL tests/saveed_test.cpp)
target_link_libraries(saveed_tests PRIVATE saveed_core starspeed::game_campaign starspeed::game_hyperspeed)
add_test(NAME saveed COMMAND saveed_tests)
