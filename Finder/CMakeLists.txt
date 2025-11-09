cmake_minimum_required(VERSION 3.30)
project(Finder)
set(PostgreSQL_ADDITIONAL_VERSIONS "14")

# Путь к библиотекам Boost
set(Boost_INCLUDE_DIRS "C:/LibraryC++/boost_1_89_0/")  
 
# Пути к файлам общим файлам для проектов Spider и Finder
set(COMMON_SOURCE_DIR "${CMAKE_SOURCE_DIR}/../Common")

# Добавление общих файлов  Spyder и Finder
set(COMMON_FILES
    ${COMMON_SOURCE_DIR}/database.h
    ${COMMON_SOURCE_DIR}/database.cpp
    ${COMMON_SOURCE_DIR}/INIparser.h
    ${COMMON_SOURCE_DIR}/INIparser.cpp
)

set(PROJECT_SOURCES
    finder.h
    finder.cpp
    main.cpp
)

#find_package(Boost 1.89.0 COMPONENTS locale REQUIRED)
find_package(Boost COMPONENTS locale REQUIRED)
if(Boost_FOUND)
  include_directories(${Boost_INCLUDE_DIRS})
endif()


add_executable(Finder ${PROJECT_SOURCES} ${COMMON_FILES})

# Включение директорий Boost
include_directories(${Boost_INCLUDE_DIRS})

# Связывание библиотеки Boost с проектом
target_link_libraries(Finder ${Boost_LIBRARIES})


add_subdirectory("C:/LibraryC++/libpqxx_7_10_2" libpqxx-build)
target_compile_features(Finder PRIVATE cxx_std_17) # Включим C++17
target_link_libraries(Finder pqxx)