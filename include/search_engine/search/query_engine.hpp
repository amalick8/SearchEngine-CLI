#pragma once

#include "search_engine/index/inverted_index.hpp"
#include "search_engine/ranking/search_result.hpp"
#include "search_engine/tokenizer/tokenizer.hpp"

#include <chrono>
#include <string>
#include <vector>

namespace search_engine {

enum class QueryMode {
  Any,
  All
};

enum class RankingMethod {
  Bm25,
  TfIdf
};

struct ParsedQuery {
  std::vector<std::string> terms;
  QueryMode mode = QueryMode::Any;
};

struct QueryResponse {
  ParsedQuery query;
  std::vector<SearchResult> results;
  std::chrono::microseconds elapsed{0};
};

class QueryEngine {
public:
  QueryEngine(const InvertedIndex &index, Tokenizer tokenizer = Tokenizer{});

  ParsedQuery parseQuery(const std::string &raw_query) const;
  QueryResponse search(const std::string &raw_query, std::size_t top_k = 10,
                       RankingMethod method = RankingMethod::Bm25) const;
  std::vector<std::string> suggest(const std::string &prefix, std::size_t limit = 10) const;

private:
  const InvertedIndex &index_;
  Tokenizer tokenizer_;

  std::vector<DocumentId> candidateDocuments(const ParsedQuery &query) const;
};

} // namespace search_engine
