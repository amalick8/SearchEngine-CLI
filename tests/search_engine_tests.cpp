#include "search_engine/index/index_builder.hpp"
#include "search_engine/index/inverted_index.hpp"
#include "search_engine/parser/document_parser.hpp"
#include "search_engine/search/query_engine.hpp"
#include "search_engine/storage/index_storage.hpp"
#include "search_engine/tokenizer/tokenizer.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

void require(bool condition, const std::string &message) {
  if (!condition) {
    throw std::runtime_error(message);
  }
}

std::filesystem::path testDir() {
  auto dir = std::filesystem::temp_directory_path() / "search_engine_cli_tests";
  std::filesystem::remove_all(dir);
  std::filesystem::create_directories(dir);
  return dir;
}

void writeFile(const std::filesystem::path &path, const std::string &content) {
  std::ofstream out(path);
  out << content;
}

void testTokenizer() {
  const search_engine::Tokenizer tokenizer;
  const auto tokens = tokenizer.tokenize("The Quick Brown Foxes!");
  require(tokens.size() == 3, "tokenizer should remove stop words and punctuation");
  require(tokens[0] == "quick", "tokenizer lowercases first token");
  require(tokens[1] == "brown", "tokenizer preserves middle token");
  require(tokens[2] == "fox", "tokenizer stems plural token");
}

void testParserAndIndex() {
  const auto dir = testDir();
  writeFile(dir / "annual_report.txt", "Revenue leakage revenue pricing.");
  writeFile(dir / "notes.md", "Machine learning pricing.");
  writeFile(dir / "ignore.pdf", "pricing");

  const auto result = search_engine::IndexBuilder{}.buildSingleThreaded(dir);
  require(result.files_indexed == 2, "builder should index supported files only");
  require(result.index.totalDocuments() == 2, "index document count");
  require(result.index.documentFrequency("revenue") == 1, "document frequency for revenue");
  require(result.index.documentFrequency("price") == 2, "document frequency for stemmed pricing");
}

void testQueryEngineRankingAndBoolean() {
  const auto dir = testDir();
  writeFile(dir / "a.txt", "financial analysis financial analysis revenue");
  writeFile(dir / "b.txt", "financial operations pricing");
  writeFile(dir / "c.txt", "customer retention pricing");

  const auto result = search_engine::IndexBuilder{}.build(dir, 2);
  const search_engine::QueryEngine engine(result.index);

  const auto ranked = engine.search("financial analysis", 10);
  require(!ranked.results.empty(), "query should return results");
  require(ranked.results.front().metadata.filename == "a.txt", "highest tf-idf result should rank first");

  const auto and_result = engine.search("financial AND analysis", 10);
  require(and_result.results.size() == 1, "AND query should intersect candidate sets");
  require(and_result.results.front().metadata.filename == "a.txt", "AND query returns matching document");

  const auto or_result = engine.search("analysis OR retention", 10);
  require(or_result.results.size() == 2, "OR query should union candidate sets");
}

void testPersistence() {
  const auto dir = testDir();
  writeFile(dir / "persist.log", "revenue leakage leakage forecast");

  const auto result = search_engine::IndexBuilder{}.buildSingleThreaded(dir);
  const auto index_path = dir / "index.bin";
  search_engine::IndexStorage::save(result.index, index_path);
  const auto loaded = search_engine::IndexStorage::load(index_path);

  const auto response = search_engine::QueryEngine(loaded).search("leakage", 5);
  require(response.results.size() == 1, "loaded index should preserve postings");
  require(response.results.front().metadata.filename == "persist.log", "loaded metadata should survive roundtrip");
}

} // namespace

int main() {
  const std::vector<std::pair<std::string, void (*)()>> tests = {
      {"tokenizer", testTokenizer},
      {"parser_and_index", testParserAndIndex},
      {"query_engine_ranking_and_boolean", testQueryEngineRankingAndBoolean},
      {"persistence", testPersistence},
  };

  for (const auto &[name, test] : tests) {
    try {
      test();
      std::cout << "[PASS] " << name << "\n";
    } catch (const std::exception &error) {
      std::cerr << "[FAIL] " << name << ": " << error.what() << "\n";
      return 1;
    }
  }

  std::cout << tests.size() << " tests passed.\n";
  return 0;
}
