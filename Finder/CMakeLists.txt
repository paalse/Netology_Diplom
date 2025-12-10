cmake_minimum_required(VERSION 3.10)
project(Finder)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- Dependencies ---
find_package(Boost REQUIRED COMPONENTS locale system thread)
find_package(Threads REQUIRED)

find_package(PkgConfig REQUIRED)
pkg_check_modules(PQXX REQUIRED libpqxx)

# --- Sources ---
set(COMMON_DIR "${CMAKE_SOURCE_DIR}/../Common")

add_executable(Finder
    main.cpp
    finder.cpp
    finder.h
    ${COMMON_DIR}/database.cpp
    ${COMMON_DIR}/database.h
    ${COMMON_DIR}/INIparser.cpp
    ${COMMON_DIR}/INIparser.h
)

# --- Include Directories ---
target_include_directories(Finder PRIVATE
    ${COMMON_DIR}
    ${Boost_INCLUDE_DIRS}
    ${PQXX_INCLUDE_DIRS}
)

# --- Linking ---
target_link_libraries(Finder
    ${Boost_LIBRARIES}
    ${PQXX_LIBRARIES}
    Threads::Threads
)