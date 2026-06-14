#pragma once

#include "search_engine/index/inverted_index.hpp"

#include <filesystem>

namespace search_engine {

class IndexStorage {
public:
  static void save(const InvertedIndex &index, const std::filesystem::path &path);
  static InvertedIndex load(const std::filesystem::path &path);
};

} // namespace search_engine
