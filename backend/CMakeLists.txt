cmake_minimum_required(VERSION 3.16)
project(a11y_checkup_backend LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/utf-8 /W3)
else()
    add_compile_options(-Wall -Wextra)
endif()

find_package(Threads REQUIRED)
find_package(OpenSSL REQUIRED)

add_executable(a11y_server
    src/main.cpp
    src/app.cpp
    src/http_server.cpp
    src/storage.cpp
    src/knowledge_base.cpp
    src/vision_api.cpp
    src/obstacle_classifier.cpp
    src/analyzer.cpp
)

target_include_directories(a11y_server PRIVATE include)
target_link_libraries(a11y_server PRIVATE Threads::Threads OpenSSL::SSL OpenSSL::Crypto)

if(WIN32)
    target_link_libraries(a11y_server PRIVATE ws2_32)
endif()
