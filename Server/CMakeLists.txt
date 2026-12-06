cmake_minimum_required(VERSION 3.5)
project(Server)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_CXX_STANDARD 17)

find_package(Qt6 COMPONENTS Core Network Sql Widgets Gui REQUIRED)

include_directories(D:/QT/6.9.3/mingw_64/include)
include_directories(D:/QT/6.9.3/mingw_64/include/QtCore)
include_directories(D:/QT/6.9.3/mingw_64/include/QtGui)
include_directories(D:/QT/6.9.3/mingw_64/include/QtWidgets)
include_directories(D:/QT/6.9.3/mingw_64/include/QtNetwork)
include_directories(D:/QT/6.9.3/mingw_64/include/QtSql)

set(SOURCES
    main.cpp
    msghandler.cpp
    chatservice.cpp
    fileservice.cpp
    mytcpserver.cpp
    mytcpsocket.cpp
    operatedb.cpp
    protocol.cpp
    clienttask.cpp
    server.cpp
)

set(RCC_FILES
    config.qrc
)

add_executable(Server ${SOURCES} ${RCC_FILES})
target_include_directories(Server PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(Server PRIVATE Qt6::Core Qt6::Network Qt6::Sql Qt6::Widgets Qt6::Gui)
