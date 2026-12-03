cmake_minimum_required(VERSION 3.23)
project(Ingpo LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CURSES_NEED_NCURSES TRUE)
set(CURSES_NEED_WIDE TRUE)
find_package(Curses REQUIRED)

add_executable(${PROJECT_NAME} 
    src/main.cpp
    src/interface/dashboard.cpp
    src/interface/editor.cpp
    src/interface/layout_manager.cpp
    src/interface/widgets/calendar.cpp
    src/interface/widgets/notes.cpp
    src/interface/widgets/placeholder.cpp)

target_include_directories(${PROJECT_NAME} PRIVATE include ${CURSES_INCLUDE_DIRS})
target_link_libraries(${PROJECT_NAME} PRIVATE ${CURSES_LIBRARIES})
