cmake_minimum_required(VERSION 3.14)
project(EXT3 VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(CTest)
enable_testing()

find_package(OpenSSL REQUIRED)
find_package(Threads REQUIRED)

find_package(GTest QUIET)
if(NOT GTest_FOUND)
    include(FetchContent)
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
endif()

add_executable(main main.cpp fs.cpp sha256.cpp)
target_link_libraries(main PRIVATE GTest::gtest OpenSSL::Crypto Threads::Threads)
set_target_properties(main PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")

add_test(NAME FsTest COMMAND main WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
