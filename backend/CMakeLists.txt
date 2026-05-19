cmake_minimum_required(VERSION 3.14)
project(naive_bayes_classifier)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# httplib is header-only, we bundle it
add_executable(classifier
    src/main.cpp
    src/tokenizer.cpp
    src/naive_bayes.cpp
    src/api_server.cpp
)

target_include_directories(classifier PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(classifier pthread)
