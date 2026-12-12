cmake_minimum_required(VERSION 3.21)

project(ArisPaint VERSION 0.1.0
    DESCRIPTION "Open-source desktop drawing and illustration application"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets)

add_executable(arispaint
    src/main.cpp
    src/MainWindow.cpp
    src/CanvasWidget.cpp
    include/arispaint/MainWindow.hpp
    include/arispaint/CanvasWidget.hpp
)

target_include_directories(arispaint PRIVATE include)
target_link_libraries(arispaint PRIVATE Qt6::Widgets)
target_compile_definitions(arispaint PRIVATE ARISPAINT_VERSION="\${PROJECT_VERSION}")

if(MSVC)
    target_compile_options(arispaint PRIVATE /W4 /permissive-)
else()
    target_compile_options(arispaint PRIVATE -Wall -Wextra -Wpedantic)
endif()

install(TARGETS arispaint RUNTIME DESTINATION bin)
