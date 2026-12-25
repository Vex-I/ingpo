cmake_minimum_required(VERSION 3.23)
project(Ingpo LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()


set(CURSES_NEED_NCURSES TRUE)
set(CURSES_NEED_WIDE TRUE)
find_package(Curses REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(Threads REQUIRED)

add_executable(${PROJECT_NAME} 
    src/main.cpp
    src/calendar_file.cpp
    src/github.cpp
    src/process.cpp
    src/taskwarrior.cpp
    src/interface/dashboard.cpp
    src/interface/editor.cpp
    src/interface/layout_manager.cpp
    src/interface/text.cpp
    src/interface/theme.cpp
    src/interface/widgets/calendar.cpp
    src/interface/widgets/clock.cpp
    src/interface/widgets/events.cpp
    src/interface/widgets/github_activity.cpp
    src/interface/widgets/notes.cpp
    src/interface/widgets/placeholder.cpp
    src/interface/widgets/system.cpp
    src/interface/widgets/timer.cpp
    src/interface/widgets/todo.cpp)

target_include_directories(${PROJECT_NAME} PRIVATE include ${CURSES_INCLUDE_DIRS})
target_link_libraries(${PROJECT_NAME} PRIVATE ${CURSES_LIBRARIES} nlohmann_json::nlohmann_json Threads::Threads)
set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME ingpo)

# cmake --install build [--prefix ~/.local]
include(GNUInstallDirs)
install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES README.md docs/usage.md DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/doc/ingpo)

# cmake --build build --target uninstall removes what the last install put in
add_custom_target(uninstall
    COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/uninstall.cmake
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
