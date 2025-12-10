cmake_minimum_required(VERSION 3.30)
project(Spider)
set(PostgreSQL_ADDITIONAL_VERSIONS "14")
# Устанавливаем опцию компилятора для работы с UTF-8
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /utf-8")

# Установка пути к Boost
set(BOOST_ROOT "C:/LibraryC++/boost_1_89_0") # Путь к папке, в которой установлен Boost

# Установка пути к Gumbo
set(GUMBO_INCLUDE_DIR "C:/_Pavlov/C++Project/Netology/vcpkg/installed/x64-windows/include") # Путь к заголовочным файлам Gumbo
set(GUMBO_LIB_DIR "C:/_Pavlov/C++Project/Netology/vcpkg/installed/x64-windows/lib")         # Путь к библиотекам Gumbo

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
        HTTPclient.h
        HTTPclient.cpp
        HTMLparser.h
        HTMLparser.cpp
        indexator.h
        indexator.cpp
        main.cpp
)

#find_package(Boost 1.89.0 COMPONENTS locale REQUIRED)
find_package(Boost COMPONENTS locale REQUIRED)
if(Boost_FOUND)
  include_directories(${Boost_INCLUDE_DIRS})
endif()

find_package(OpenSSL REQUIRED)

add_executable(Spider ${PROJECT_SOURCES} ${COMMON_FILES})

# Включение директорий 
include_directories(${Boost_INCLUDE_DIRS} ${OPENSSL_INCLUDE_DIR})

# Связывание библиотек с проектом
target_link_libraries(Spider ${Boost_LIBRARIES} ${OPENSSL_LIBRARIES})

# Включение директорий Gumbo
include_directories(${GUMBO_INCLUDE_DIR})
target_link_libraries(Spider "${GUMBO_LIB_DIR}/gumbo.lib")

add_subdirectory("C:/LibraryC++/libpqxx_7_10_2" libpqxx-build)
target_compile_features(Spider PRIVATE cxx_std_17) # Включение C++17
target_link_libraries(Spider pqxx)