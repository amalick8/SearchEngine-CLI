#pragma once

#include "search_engine/index/inverted_index.hpp"
#include "search_engine/ranking/search_result.hpp"

#include <string>
#include <vector>

namespace search_engine {

// Okapi BM25 ranking. Unlike raw TF-IDF, BM25 saturates term-frequency reward
// (a term appearing 40 times shouldn't score ~4x higher than 10 times) and
// normalizes against how the document's length compares to the corpus
// average, which is why it's the default ranking function used by most real
// search engines and search libraries (Lucene, Elasticsearch, etc).
class Bm25Ranker {
public:
  explicit Bm25Ranker(const InvertedIndex &index, double k1 = 1.5, double b = 0.75);

  std::vector<SearchResult> rank(const std::vector<std::string> &terms,
                                 const std::vector<DocumentId> &candidate_documents,
                                 std::size_t top_k) const;

private:
  const InvertedIndex &index_;
  double k1_;
  double b_;

  double scoreTerm(const std::string &term, const Posting &posting, double avg_doc_length) const;
};

} // namespace search_engine
