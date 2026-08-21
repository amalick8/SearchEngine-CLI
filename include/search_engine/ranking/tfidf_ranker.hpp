#pragma once

#include "search_engine/index/inverted_index.hpp"
#include "search_engine/ranking/search_result.hpp"

#include <string>
#include <vector>

namespace search_engine {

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
