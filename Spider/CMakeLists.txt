cmake_minimum_required(VERSION 3.10)
project(Spider)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- Dependencies ---
# 1. Boost (Locale, System, Thread are required for networking/parsing)
find_package(Boost REQUIRED COMPONENTS locale system thread)

# 2. OpenSSL (Required for HTTPS support in HTTPClient)
find_package(OpenSSL REQUIRED)

# 3. Threads (Standard Pthreads)
find_package(Threads REQUIRED)

# 4. libpqxx (PostgreSQL client) and Gumbo (HTML parser)
# We use PkgConfig to find these installed via apt-get
find_package(PkgConfig REQUIRED)
pkg_check_modules(PQXX REQUIRED libpqxx)
pkg_check_modules(GUMBO REQUIRED gumbo)

# --- Sources ---
# Define the path to Common files relative to this directory
set(COMMON_DIR "${CMAKE_SOURCE_DIR}/../Common")

# Add executable with all source files
add_executable(Spider
    main.cpp
    HTTPclient.cpp
    HTTPclient.h
    HTMLparser.cpp
    HTMLparser.h
    indexator.cpp
    indexator.h
    ${COMMON_DIR}/database.cpp
    ${COMMON_DIR}/database.h
    ${COMMON_DIR}/INIparser.cpp
    ${COMMON_DIR}/INIparser.h
)

# --- Include Directories ---
target_include_directories(Spider PRIVATE
    ${COMMON_DIR}
    ${Boost_INCLUDE_DIRS}
    ${OPENSSL_INCLUDE_DIR}
    ${PQXX_INCLUDE_DIRS}
    ${GUMBO_INCLUDE_DIRS}
)

# --- Linking ---
target_link_libraries(Spider
    ${Boost_LIBRARIES}
    OpenSSL::SSL
    OpenSSL::Crypto
    ${PQXX_LIBRARIES}
    ${GUMBO_LIBRARIES}
    Threads::Threads
)