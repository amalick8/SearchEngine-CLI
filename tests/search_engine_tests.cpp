#include "search_engine/index/index_builder.hpp"
#include "search_engine/index/inverted_index.hpp"
#include "search_engine/parser/document_parser.hpp"
#include "search_engine/ranking/bm25_ranker.hpp"
#include "search_engine/ranking/tfidf_ranker.hpp"
#include "search_engine/ranking/top_k.hpp"
#include "search_engine/search/query_engine.hpp"
#include "search_engine/storage/index_storage.hpp"
#include "search_engine/tokenizer/tokenizer.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <numeric>
#include <random>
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
  static int counter = 0;
  auto dir = std::filesystem::temp_directory_path() / ("search_engine_cli_tests_" + std::to_string(++counter));
  std::filesystem::remove_all(dir);
  std::filesystem::create_directories(dir);
  return dir;
}

void writeFile(const std::filesystem::path &path, const std::string &content) {
  std::ofstream out(path, std::ios::binary);
  out << content;
}

// ---------------------------------------------------------------------------
// Tokenizer
// ---------------------------------------------------------------------------

void testTokenizerBasic() {
  const search_engine::Tokenizer tokenizer;
  const auto tokens = tokenizer.tokenize("The Quick Brown Foxes!");
  require(tokens.size() == 3, "tokenizer should remove stop words and punctuation");
  require(tokens[0] == "quick", "tokenizer lowercases first token");
  require(tokens[1] == "brown", "tokenizer preserves middle token");
  require(tokens[2] == "fox", "tokenizer stems plural token");
}

void testTokenizerEdgeCases() {
  const search_engine::Tokenizer tokenizer;

  require(tokenizer.tokenize("").empty(), "empty string tokenizes to nothing");
  require(tokenizer.tokenize("!!! ... ---").empty(), "pure punctuation tokenizes to nothing");
  require(tokenizer.tokenize("the a an of to").empty(), "all-stopword input tokenizes to nothing");

  const auto numeric = tokenizer.tokenize("Q3-2026 revenue up 12%");
  require(std::find(numeric.begin(), numeric.end(), "q3") != numeric.end(), "alphanumeric tokens are kept");
  require(std::find(numeric.begin(), numeric.end(), "12") != numeric.end(), "numeric tokens are kept");

  const auto collapsed = tokenizer.tokenize("revenue,,,,pricing....leakage");
  require(collapsed.size() == 3, "runs of punctuation collapse into a single delimiter");

  const auto whitespace_only = tokenizer.tokenize("   \t\n  ");
  require(whitespace_only.empty(), "whitespace-only input tokenizes to nothing");
}

void testTokenizerStemmingRules() {
  const search_engine::Tokenizer tokenizer;

  require(tokenizer.tokenize("companies").front() == "company", "'ies' stems to 'y'");
  require(tokenizer.tokenize("pricing").front() == "price", "'cing' stems with a trailing 'e'");
  require(tokenizer.tokenize("forecasted").front() == "forecast", "'ed' suffix is stripped");
  require(tokenizer.tokenize("analysis").front() == "analysis", "'sis' endings are excluded from plural stripping");
  require(tokenizer.tokenize("status").front() == "status", "'us' endings are not treated as plurals");
}

// ---------------------------------------------------------------------------
// Parser
// ---------------------------------------------------------------------------

void testParserSupportedExtensions() {
  const search_engine::DocumentParser parser;
  require(parser.supports("report.txt"), ".txt is supported");
  require(parser.supports("README.MD"), "extension matching is case-insensitive");
  require(parser.supports("data.csv"), ".csv is supported");
  require(parser.supports("service.log"), ".log is supported");
  require(!parser.supports("archive.pdf"), ".pdf is not supported");
  require(!parser.supports("image.png"), ".png is not supported");
  require(!parser.supports("noextension"), "files without an extension are skipped");
}

void testParserDuplicateTermsAndMetadata() {
  const auto dir = testDir();
  const auto path = dir / "doc.txt";
  writeFile(path, "revenue revenue revenue leakage");

  const search_engine::DocumentParser parser;
  const auto parsed = parser.parse(path, 0);

  require(parsed.term_frequencies.at("revenue") == 3, "duplicate terms accumulate frequency correctly");
  require(parsed.term_frequencies.at("leakage") == 1, "single-occurrence terms are counted once");
  require(parsed.metadata.word_count == 4, "word_count reflects total tokens, not unique terms");
  require(parsed.metadata.filename == "doc.txt", "filename metadata is captured");
}

void testParserEmptyFile() {
  const auto dir = testDir();
  const auto path = dir / "empty.txt";
  writeFile(path, "");

  const search_engine::DocumentParser parser;
  const auto parsed = parser.parse(path, 0);
  require(parsed.metadata.word_count == 0, "empty file parses to zero tokens");
  require(parsed.term_frequencies.empty(), "empty file produces no postings");
}

void testParserMalformedBinaryContent() {
  const auto dir = testDir();
  const auto path = dir / "binary.txt";
  std::string garbage;
  for (int i = 0; i < 256; ++i) {
    garbage.push_back(static_cast<char>(i));
  }
  writeFile(path, garbage);

  const search_engine::DocumentParser parser;
  // Should not throw or crash on arbitrary byte content, even though it's not valid text.
  const auto parsed = parser.parse(path, 0);
  require(parsed.metadata.file_size == 256, "file size is recorded even for binary content");
}

void testParserNonexistentDirectoryThrows() {
  const search_engine::DocumentParser parser;
  bool threw = false;
  try {
    parser.discoverFiles("/path/that/does/not/exist/hopefully");
  } catch (const std::exception &) {
    threw = true;
  }
  require(threw, "discoverFiles throws for a missing root path");
}

// ---------------------------------------------------------------------------
// InvertedIndex
// ---------------------------------------------------------------------------

void testIndexDuplicateDocumentIdOverwrites() {
  search_engine::InvertedIndex index;
  search_engine::ParsedDocument first;
  first.metadata.id = 0;
  first.metadata.path = "/a.txt";
  first.metadata.filename = "a.txt";
  first.metadata.word_count = 2;
  first.term_frequencies["alpha"] = 2;
  index.addDocument(first);

  search_engine::ParsedDocument replacement;
  replacement.metadata.id = 0;
  replacement.metadata.path = "/b.txt";
  replacement.metadata.filename = "b.txt";
  replacement.metadata.word_count = 1;
  replacement.term_frequencies["beta"] = 1;
  index.addDocument(replacement);

  require(index.document(0)->filename == "b.txt", "re-adding a document id overwrites its metadata");
  require(index.totalDocuments() == 1, "overwritten document id does not double-count");
}

void testIndexMissingTermAndDocumentLookups() {
  search_engine::InvertedIndex index;
  require(index.documentFrequency("nonexistent") == 0, "unknown term has document frequency 0");
  require(index.postingsFor("nonexistent") == nullptr, "unknown term has no postings list");
  require(index.document(999) == nullptr, "out-of-range document id returns nullptr");
  require(index.averageDocumentLength() == 0.0, "empty index has zero average document length");
}

void testIndexAverageDocumentLength() {
  const auto dir = testDir();
  writeFile(dir / "a.txt", "one two three four");
  writeFile(dir / "b.txt", "one two");

  const auto result = search_engine::IndexBuilder{}.buildSingleThreaded(dir);
  // "one","two","three","four" survive stop-word filtering (none are stop words), so word
  // counts are 4 and 2, averaging to 3.0.
  require(result.index.averageDocumentLength() == 3.0, "average document length matches manual calculation");
}

// ---------------------------------------------------------------------------
// QueryEngine / ranking
// ---------------------------------------------------------------------------

void testQueryEngineEmptyAndUnknownQueries() {
  const auto dir = testDir();
  writeFile(dir / "a.txt", "financial analysis revenue");
  const auto result = search_engine::IndexBuilder{}.buildSingleThreaded(dir);
  const search_engine::QueryEngine engine(result.index);

  require(engine.search("", 10).results.empty(), "empty query returns no results");
  require(engine.search("nonexistentterm", 10).results.empty(), "query for an unindexed term returns no results");
  require(engine.search("financial AND nonexistentterm", 10).results.empty(),
          "AND query with a missing term returns no results");
  require(engine.search("nonexistentterm OR alsomissing", 10).results.empty(),
          "OR query with only missing terms returns no results");
}

void testQueryEngineTopKBounds() {
  const auto dir = testDir();
  writeFile(dir / "a.txt", "revenue pricing");
  writeFile(dir / "b.txt", "revenue leakage");
  writeFile(dir / "c.txt", "revenue forecast");
  const auto result = search_engine::IndexBuilder{}.buildSingleThreaded(dir);
  const search_engine::QueryEngine engine(result.index);

  require(engine.search("revenue", 0).results.empty(), "top_k of 0 returns no results");
  require(engine.search("revenue", 100).results.size() == 3, "top_k larger than match count returns all matches");
  require(engine.search("revenue", 2).results.size() == 2, "top_k smaller than match count is respected");
}

void testQueryEngineBooleanAndOperatorCaseInsensitivity() {
  const auto dir = testDir();
  writeFile(dir / "a.txt", "financial analysis financial analysis revenue");
  writeFile(dir / "b.txt", "financial operations pricing");
  writeFile(dir / "c.txt", "customer retention pricing");

  const auto result = search_engine::IndexBuilder{}.build(dir, 2);
  const search_engine::QueryEngine engine(result.index);

  const auto and_upper = engine.search("financial AND analysis", 10);
  const auto and_lower = engine.search("financial and analysis", 10);
  require(and_upper.results.size() == 1, "uppercase AND intersects candidate sets");
  require(and_lower.results.size() == 1, "lowercase 'and' is treated as the same operator");

  const auto or_result = engine.search("analysis OR retention", 10);
  require(or_result.results.size() == 2, "OR unions candidate sets");

  const auto quoted = engine.search("\"financial\"", 10);
  require(!quoted.results.empty(), "quoted terms are stripped and searched normally");
}

void testRankingMethodsAgreeOnObviousMatch() {
  const auto dir = testDir();
  writeFile(dir / "a.txt", "financial analysis financial analysis revenue");
  writeFile(dir / "b.txt", "financial operations pricing");
  writeFile(dir / "c.txt", "customer retention pricing");
  const auto result = search_engine::IndexBuilder{}.buildSingleThreaded(dir);
  const search_engine::QueryEngine engine(result.index);

  const auto bm25 = engine.search("financial analysis", 10, search_engine::RankingMethod::Bm25);
  const auto tfidf = engine.search("financial analysis", 10, search_engine::RankingMethod::TfIdf);
  require(!bm25.results.empty() && !tfidf.results.empty(), "both ranking methods return results");
  require(bm25.results.front().metadata.filename == "a.txt", "BM25 ranks the clearly relevant document first");
  require(tfidf.results.front().metadata.filename == "a.txt", "TF-IDF ranks the clearly relevant document first");
}

void testBm25TermFrequencySaturation() {
  // BM25's saturation curve means a document repeating a term many more times should not
  // score proportionally higher forever, unlike raw term-frequency weighting.
  const auto dir = testDir();
  std::string heavy_repeat;
  for (int i = 0; i < 50; ++i) {
    heavy_repeat += "revenue ";
  }
  writeFile(dir / "heavy.txt", heavy_repeat + "context filler words here to pad length out a bit more");
  writeFile(dir / "light.txt", "revenue context filler words here to pad length out a bit more too");

  const auto result = search_engine::IndexBuilder{}.buildSingleThreaded(dir);
  const search_engine::Bm25Ranker ranker(result.index);
  const auto response = ranker.rank({"revenue"}, {0, 1}, 10);
  require(response.size() == 2, "both documents match the query term");
  require(response.front().metadata.filename == "heavy.txt",
          "the document with more occurrences still ranks first");
  // The ratio should be nowhere near 50x despite one document repeating the term 50x more.
  const double ratio = response[0].score / response[1].score;
  require(ratio < 5.0, "BM25 saturates repeated-term reward instead of scaling linearly");
}

// ---------------------------------------------------------------------------
// Heap-based top-k regression test
// ---------------------------------------------------------------------------

void testTopKHeapMatchesFullSort() {
  std::mt19937 rng(42);
  std::uniform_real_distribution<double> score_dist(0.0, 1000.0);

  std::vector<search_engine::SearchResult> items;
  for (int i = 0; i < 500; ++i) {
    search_engine::DocumentMetadata metadata;
    metadata.id = static_cast<search_engine::DocumentId>(i);
    metadata.path = "/doc_" + std::to_string(i) + ".txt";
    items.push_back(search_engine::SearchResult{metadata, score_dist(rng)});
  }

  const auto better = [](const search_engine::SearchResult &lhs, const search_engine::SearchResult &rhs) {
    if (lhs.score == rhs.score) {
      return lhs.metadata.path < rhs.metadata.path;
    }
    return lhs.score > rhs.score;
  };

  auto fully_sorted = items;
  std::sort(fully_sorted.begin(), fully_sorted.end(), better);

  for (const std::size_t k : {std::size_t{1}, std::size_t{5}, std::size_t{50}, std::size_t{500}, std::size_t{999}}) {
    const auto top_k = search_engine::selectTopK(items, k, better);
    const auto expected_size = std::min(k, items.size());
    require(top_k.size() == expected_size, "selectTopK returns min(k, n) results");
    for (std::size_t i = 0; i < top_k.size(); ++i) {
      require(top_k[i].metadata.path == fully_sorted[i].metadata.path,
              "heap-based top-k must match a full sort at position " + std::to_string(i));
    }
  }
}

// ---------------------------------------------------------------------------
// Concurrency determinism
// ---------------------------------------------------------------------------

void testConcurrentBuildIsDeterministic() {
  const auto dir = testDir();
  for (int i = 0; i < 40; ++i) {
    writeFile(dir / ("doc_" + std::to_string(i) + ".txt"),
              "revenue pricing leakage financial analysis growth forecast " + std::to_string(i));
  }

  const auto single = search_engine::IndexBuilder{}.build(dir, 1);
  const auto parallel = search_engine::IndexBuilder{}.build(dir, 8);

  require(single.index.totalDocuments() == parallel.index.totalDocuments(),
          "thread count does not change document count");
  require(single.index.stats().unique_terms == parallel.index.stats().unique_terms,
          "thread count does not change vocabulary size");
  require(single.index.stats().postings == parallel.index.stats().postings,
          "thread count does not change total posting count");

  // Work is parallelized per-file but merged back into the index in original file order,
  // so postings lists must come out byte-for-byte identical regardless of thread count.
  const auto *single_postings = single.index.postingsFor("revenue");
  const auto *parallel_postings = parallel.index.postingsFor("revenue");
  require(single_postings != nullptr && parallel_postings != nullptr, "both builds index 'revenue'");
  require(single_postings->size() == parallel_postings->size(), "posting list sizes match across thread counts");
  for (std::size_t i = 0; i < single_postings->size(); ++i) {
    require((*single_postings)[i].document_id == (*parallel_postings)[i].document_id,
            "posting order is deterministic across thread counts");
  }
}

// ---------------------------------------------------------------------------
// Suggest
// ---------------------------------------------------------------------------

void testSuggestPrefixMatchingAndLimits() {
  const auto dir = testDir();
  writeFile(dir / "a.txt", "revenue revenue revenue reversal report");
  writeFile(dir / "b.txt", "revenue growth");
  const auto result = search_engine::IndexBuilder{}.buildSingleThreaded(dir);
  const search_engine::QueryEngine engine(result.index);

  const auto suggestions = engine.suggest("REV", 10);
  require(!suggestions.empty(), "prefix matching is case-insensitive");
  require(suggestions.front() == "revenue", "the most frequent matching term is suggested first");

  require(engine.suggest("zzz", 10).empty(), "no matches returns an empty suggestion list");

  const auto limited = engine.suggest("re", 1);
  require(limited.size() == 1, "suggest respects the requested limit");
}

// ---------------------------------------------------------------------------
// Persistence
// ---------------------------------------------------------------------------

void testPersistenceRoundtrip() {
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

void testPersistenceEmptyIndexRoundtrip() {
  const auto dir = testDir();
  const search_engine::InvertedIndex empty_index;
  const auto index_path = dir / "empty.bin";
  search_engine::IndexStorage::save(empty_index, index_path);
  const auto loaded = search_engine::IndexStorage::load(index_path);
  require(loaded.totalDocuments() == 0, "an empty index round-trips to an empty index");
}

void testPersistenceRejectsCorruptFile() {
  const auto dir = testDir();
  const auto path = dir / "corrupt.bin";
  writeFile(path, "not a real index file");

  bool threw = false;
  try {
    search_engine::IndexStorage::load(path);
  } catch (const std::exception &) {
    threw = true;
  }
  require(threw, "loading a corrupt/foreign file throws instead of crashing");
}

} // namespace

int main() {
  const std::vector<std::pair<std::string, void (*)()>> tests = {
      {"tokenizer_basic", testTokenizerBasic},
      {"tokenizer_edge_cases", testTokenizerEdgeCases},
      {"tokenizer_stemming_rules", testTokenizerStemmingRules},
      {"parser_supported_extensions", testParserSupportedExtensions},
      {"parser_duplicate_terms_and_metadata", testParserDuplicateTermsAndMetadata},
      {"parser_empty_file", testParserEmptyFile},
      {"parser_malformed_binary_content", testParserMalformedBinaryContent},
      {"parser_nonexistent_directory_throws", testParserNonexistentDirectoryThrows},
      {"index_duplicate_document_id_overwrites", testIndexDuplicateDocumentIdOverwrites},
      {"index_missing_term_and_document_lookups", testIndexMissingTermAndDocumentLookups},
      {"index_average_document_length", testIndexAverageDocumentLength},
      {"query_engine_empty_and_unknown_queries", testQueryEngineEmptyAndUnknownQueries},
      {"query_engine_top_k_bounds", testQueryEngineTopKBounds},
      {"query_engine_boolean_and_operator_case_insensitivity", testQueryEngineBooleanAndOperatorCaseInsensitivity},
      {"ranking_methods_agree_on_obvious_match", testRankingMethodsAgreeOnObviousMatch},
      {"bm25_term_frequency_saturation", testBm25TermFrequencySaturation},
      {"top_k_heap_matches_full_sort", testTopKHeapMatchesFullSort},
      {"concurrent_build_is_deterministic", testConcurrentBuildIsDeterministic},
      {"suggest_prefix_matching_and_limits", testSuggestPrefixMatchingAndLimits},
      {"persistence_roundtrip", testPersistenceRoundtrip},
      {"persistence_empty_index_roundtrip", testPersistenceEmptyIndexRoundtrip},
      {"persistence_rejects_corrupt_file", testPersistenceRejectsCorruptFile},
  };

  int failures = 0;
  for (const auto &[name, test] : tests) {
    try {
      test();
      std::cout << "[PASS] " << name << "\n";
    } catch (const std::exception &error) {
      std::cerr << "[FAIL] " << name << ": " << error.what() << "\n";
      ++failures;
    }
  }

  std::cout << (tests.size() - static_cast<std::size_t>(failures)) << "/" << tests.size() << " tests passed.\n";
  return failures == 0 ? 0 : 1;
}
