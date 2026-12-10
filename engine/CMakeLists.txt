cmake_minimum_required(VERSION 3.21)
project(CatarinaMotor LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Network Multimedia Widgets Concurrent)
# Compile the operational mixer and core from the exact source used by the UI.
# EXCLUDE_FROM_ALL avoids building unrelated GUI/core test executables here.
set(CATARINA_BUILD_GUI OFF CACHE BOOL "Build GUI in embedded operational core" FORCE)
add_subdirectory(../source-117 operational-core EXCLUDE_FROM_ALL)
add_executable(CatarinaMotor main.cpp mix_host.hpp
    ../source-117/src/ui/airmixsession.cpp
    ../source-117/src/ui/airmixsession.hpp
    ../source-117/src/ui/fixojournal.cpp
    ../source-117/src/ui/markerstore.cpp
    ../source-117/src/ui/tts_worker.cpp
    ../source-117/src/ui/programbackground.cpp
    ../source-117/src/ui/programbackground.hpp)
target_include_directories(CatarinaMotor PRIVATE ../source-117/src/ui ../source-117/src/core)
target_link_libraries(CatarinaMotor PRIVATE Qt6::Core Qt6::Network Qt6::Multimedia Qt6::Widgets Qt6::Concurrent catarina_core)
