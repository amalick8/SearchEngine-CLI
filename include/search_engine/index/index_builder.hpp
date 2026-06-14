#pragma once

#include "search_engine/index/inverted_index.hpp"
#include "search_engine/parser/document_parser.hpp"

#include <chrono>
#include <filesystem>
#include <string>

namespace search_engine {

struct BuildResult {
  InvertedIndex index;
  std::size_t files_seen = 0;
  std::size_t files_indexed = 0;
  std::size_t files_failed = 0;
  std::chrono::milliseconds elapsed{0};
};

class IndexBuilder {
public:
  explicit IndexBuilder(DocumentParser parser = DocumentParser{});

  BuildResult build(const std::filesystem::path &root, std::size_t thread_count) const;
  BuildResult buildSingleThreaded(const std::filesystem::path &root) const;

private:
  DocumentParser parser_;
};

} // namespace search_engine
