#pragma once

#include "search_engine/tokenizer/tokenizer.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace search_engine {

using DocumentId = std::uint32_t;

struct DocumentMetadata {
  DocumentId id = 0;
  std::string filename;
  std::string path;
  std::uintmax_t file_size = 0;
  std::size_t word_count = 0;
  std::int64_t last_modified_epoch_seconds = 0;
};

struct ParsedDocument {
  DocumentMetadata metadata;
  std::unordered_map<std::string, std::uint32_t> term_frequencies;
};

class DocumentParser {
public:
  explicit DocumentParser(Tokenizer tokenizer = Tokenizer{});

  bool supports(const std::filesystem::path &path) const;
  ParsedDocument parse(const std::filesystem::path &path, DocumentId id) const;
  std::vector<std::filesystem::path> discoverFiles(const std::filesystem::path &root) const;

private:
  Tokenizer tokenizer_;
};

} // namespace search_engine
