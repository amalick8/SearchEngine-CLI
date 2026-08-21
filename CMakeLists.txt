cmake_minimum_required(VERSION 3.16)
project(SearchEngineCLI VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_compile_options(
  $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall>
  $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wextra>
  $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wpedantic>
  $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wconversion>
)

set(SEARCH_ENGINE_HEADERS
  include/search_engine/benchmark/benchmark.hpp
  include/search_engine/cli/command_line.hpp
  include/search_engine/index/index_builder.hpp
  include/search_engine/index/inverted_index.hpp
  include/search_engine/parser/document_parser.hpp
  include/search_engine/ranking/bm25_ranker.hpp
  include/search_engine/ranking/search_result.hpp
  include/search_engine/ranking/tfidf_ranker.hpp
  include/search_engine/ranking/top_k.hpp
  include/search_engine/search/query_engine.hpp
  include/search_engine/storage/index_storage.hpp
  include/search_engine/tokenizer/tokenizer.hpp
  include/search_engine/util/thread_pool.hpp
  include/search_engine/util/timer.hpp
)

set(SEARCH_ENGINE_SOURCES
  src/benchmark/benchmark.cpp
  src/cli/command_line.cpp
  src/index/index_builder.cpp
  src/index/inverted_index.cpp
  src/parser/document_parser.cpp
  src/ranking/bm25_ranker.cpp
  src/ranking/tfidf_ranker.cpp
  src/search/query_engine.cpp
  src/storage/index_storage.cpp
  src/tokenizer/tokenizer.cpp
  src/util/thread_pool.cpp
)

add_library(search_engine_core ${SEARCH_ENGINE_HEADERS} ${SEARCH_ENGINE_SOURCES})
target_include_directories(search_engine_core PUBLIC include)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9)
  target_link_libraries(search_engine_core PUBLIC stdc++fs)
endif()

add_executable(search-engine src/main.cpp)
target_link_libraries(search-engine PRIVATE search_engine_core)

enable_testing()
add_executable(search_engine_tests tests/search_engine_tests.cpp)
target_link_libraries(search_engine_tests PRIVATE search_engine_core)
add_test(NAME search_engine_tests COMMAND search_engine_tests)
