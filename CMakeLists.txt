cmake_minimum_required(VERSION 3.25)
project(starspeed-edit CXX)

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

add_library(ss_edit_core STATIC src/save.cpp src/model.cpp src/text.cpp)
target_include_directories(ss_edit_core PUBLIC src ${STARSPEED_DIR})
target_link_libraries(ss_edit_core PUBLIC starspeed::formats starspeed::save starspeed::import starspeed::vfs
  starspeed::game_world starspeed::game_trade starspeed::game_survey starspeed::game_combat)

# The screens, drawn to a grid of cells; no ncurses, so they can be tested without a terminal.
add_library(ss_edit_ui STATIC src/ui/surface.cpp src/ui/theme.cpp src/ui/view.cpp src/ui/view_supplies.cpp
  src/ui/view_engine.cpp src/ui/view_spares.cpp src/ui/view_systems.cpp src/ui/view_species.cpp
  src/ui/view_expedition.cpp src/ui/popups.cpp src/ui/editor.cpp src/ui/picker.cpp)
target_include_directories(ss_edit_ui PUBLIC src/ui)
target_link_libraries(ss_edit_ui PUBLIC ss_edit_core)

add_executable(ss-edit src/main.cpp src/tui.cpp src/ui/terminal.cpp)
target_include_directories(ss-edit PRIVATE ${CURSES_INCLUDE_DIRS})
target_link_libraries(ss-edit PRIVATE ss_edit_ui ${CURSES_LIBRARIES})

enable_testing()
# Loads edited saves in the port itself, so it links the whole campaign.
add_executable(ss_edit_tests EXCLUDE_FROM_ALL tests/ss_edit_test.cpp)
target_link_libraries(ss_edit_tests PRIVATE ss_edit_core starspeed::game_campaign starspeed::game_hyperspeed)
add_test(NAME ss_edit COMMAND ss_edit_tests)
add_executable(ss_edit_ui_tests EXCLUDE_FROM_ALL tests/ui_test.cpp)
target_link_libraries(ss_edit_ui_tests PRIVATE ss_edit_ui)
add_test(NAME ss_edit_ui COMMAND ss_edit_ui_tests)
