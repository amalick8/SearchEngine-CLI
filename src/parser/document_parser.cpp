#include "search_engine/parser/document_parser.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace search_engine {
namespace {

std::int64_t toEpochSeconds(std::filesystem::file_time_type file_time) {
  const auto system_time = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
      file_time - std::filesystem::file_time_type::clock::now() + std::chrono::system_clock::now());
  return std::chrono::duration_cast<std::chrono::seconds>(system_time.time_since_epoch()).count();
}

} // namespace

DocumentParser::DocumentParser(Tokenizer tokenizer) : tokenizer_(std::move(tokenizer)) {}

bool DocumentParser::supports(const std::filesystem::path &path) const {
  auto extension = path.extension().string();
  std::transform(extension.begin(), extension.end(), extension.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return extension == ".txt" || extension == ".md" || extension == ".csv" || extension == ".log";
}

ParsedDocument DocumentParser::parse(const std::filesystem::path &path, DocumentId id) const {
  std::ifstream input(path, std::ios::binary);
  if (!input) {
    throw std::runtime_error("failed to open " + path.string());
  }

  const std::string content((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
  const auto tokens = tokenizer_.tokenize(content);

  ParsedDocument parsed;
  parsed.metadata.id = id;
  parsed.metadata.filename = path.filename().string();
  parsed.metadata.path = std::filesystem::absolute(path).lexically_normal().string();
  parsed.metadata.file_size = std::filesystem::file_size(path);
  parsed.metadata.word_count = tokens.size();
  parsed.metadata.last_modified_epoch_seconds = toEpochSeconds(std::filesystem::last_write_time(path));

  for (const auto &token : tokens) {
    ++parsed.term_frequencies[token];
  }
  return parsed;
}

std::vector<std::filesystem::path> DocumentParser::discoverFiles(const std::filesystem::path &root) const {
  if (!std::filesystem::exists(root)) {
    throw std::runtime_error("path does not exist: " + root.string());
  }

  std::vector<std::filesystem::path> files;
  if (std::filesystem::is_regular_file(root)) {
    if (supports(root)) {
      files.push_back(root);
    }
    return files;
  }

  for (const auto &entry : std::filesystem::recursive_directory_iterator(root)) {
    if (entry.is_regular_file() && supports(entry.path())) {
      files.push_back(entry.path());
    }
  }
  std::sort(files.begin(), files.end());
  return files;
}

} // namespace search_engine
