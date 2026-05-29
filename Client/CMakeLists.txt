cmake_minimum_required(VERSION 3.5)
project(Client)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_CXX_STANDARD 17)

find_package(Qt6 COMPONENTS Widgets Network Sql Core Gui REQUIRED)

include_directories(D:/QT/6.9.3/mingw_64/include)
include_directories(D:/QT/6.9.3/mingw_64/include/QtCore)
include_directories(D:/QT/6.9.3/mingw_64/include/QtGui)
include_directories(D:/QT/6.9.3/mingw_64/include/QtWidgets)
include_directories(D:/QT/6.9.3/mingw_64/include/QtNetwork)
include_directories(D:/QT/6.9.3/mingw_64/include/QtSql)

set(SOURCES
    main.cpp
    chat.cpp
    client.cpp
    file.cpp
    uploader.cpp
    friend.cpp
    index.cpp
    onlineuser.cpp
    protocol.cpp
    reshandler.cpp
    share.cpp
)

set(UI_FILES
    chat.ui
    client.ui
    file.ui
    friend.ui
    index.ui
    onlineuser.ui
    share.ui
)

set(RCC_FILES
    config.qrc
    icon.qrc
)

add_executable(Client ${SOURCES} ${UI_FILES} ${RCC_FILES})
target_include_directories(Client PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(Client PRIVATE Qt6::Widgets Qt6::Network Qt6::Sql)
