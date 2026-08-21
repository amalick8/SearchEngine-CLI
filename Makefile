CXX ?= clang++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic -Wconversion -Iinclude
BUILD_DIR := build

CORE_SRCS := \
	src/benchmark/benchmark.cpp \
	src/cli/command_line.cpp \
	src/index/index_builder.cpp \
	src/index/inverted_index.cpp \
	src/parser/document_parser.cpp \
	src/ranking/bm25_ranker.cpp \
	src/ranking/tfidf_ranker.cpp \
	src/search/query_engine.cpp \
	src/storage/index_storage.cpp \
	src/tokenizer/tokenizer.cpp \
	src/util/thread_pool.cpp

.PHONY: all test clean

all: $(BUILD_DIR)/search-engine

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/search-engine: $(CORE_SRCS) src/main.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(CORE_SRCS) src/main.cpp -o $@

$(BUILD_DIR)/search_engine_tests: $(CORE_SRCS) tests/search_engine_tests.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $(CORE_SRCS) tests/search_engine_tests.cpp -o $@

test: $(BUILD_DIR)/search_engine_tests
	$(BUILD_DIR)/search_engine_tests

clean:
	rm -rf $(BUILD_DIR)
