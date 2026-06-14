#pragma once

#include "search_engine/index/inverted_index.hpp"

#include <string>
#include <unordered_map>
#include <vector>

namespace search_engine {

struct SearchResult {
  DocumentMetadata metadata;
  double score = 0.0;
};

class TfidfRanker {
public:
  explicit TfidfRanker(const InvertedIndex &index);

  std::vector<SearchResult> rank(const std::vector<std::string> &terms,
                                 const std::vector<DocumentId> &candidate_documents,
                                 std::size_t top_k) const;

private:
  const InvertedIndex &index_;

  double scoreTerm(const std::string &term, const Posting &posting) const;
};

} // namespace search_engine
