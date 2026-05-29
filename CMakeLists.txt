cmake_minimum_required(VERSION 3.5)
project(QtProject)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 COMPONENTS Widgets Network Sql Core Gui REQUIRED)

add_subdirectory(Client)
add_subdirectory(Server)
