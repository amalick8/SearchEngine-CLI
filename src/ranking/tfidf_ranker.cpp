#include "search_engine/ranking/tfidf_ranker.hpp"

#include <algorithm>
#include <cmath>
#include <queue>
#include <unordered_set>

namespace search_engine {

TfidfRanker::TfidfRanker(const InvertedIndex &index) : index_(index) {}

double TfidfRanker::scoreTerm(const std::string &term, const Posting &posting) const {
  const auto *metadata = index_.document(posting.document_id);
  if (metadata == nullptr || metadata->word_count == 0) {
    return 0.0;
  }

  const double tf = static_cast<double>(posting.term_frequency) / static_cast<double>(metadata->word_count);
  const double idf = std::log((1.0 + static_cast<double>(index_.totalDocuments())) /
                              (1.0 + static_cast<double>(index_.documentFrequency(term)))) +
                     1.0;
  return tf * idf;
}

std::vector<SearchResult> TfidfRanker::rank(const std::vector<std::string> &terms,
                                            const std::vector<DocumentId> &candidate_documents,
                                            std::size_t top_k) const {
  std::unordered_set<DocumentId> candidate_set(candidate_documents.begin(), candidate_documents.end());
  std::unordered_map<DocumentId, double> scores;
  scores.reserve(candidate_set.size());

  for (const auto &term : terms) {
    const auto *postings = index_.postingsFor(term);
    if (postings == nullptr) {
      continue;
    }
    for (const auto &posting : *postings) {
      if (candidate_set.find(posting.document_id) != candidate_set.end()) {
        scores[posting.document_id] += scoreTerm(term, posting);
      }
    }
  }

  std::vector<SearchResult> results;
  results.reserve(scores.size());
  for (const auto &[document_id, score] : scores) {
    const auto *metadata = index_.document(document_id);
    if (metadata != nullptr) {
      results.push_back(SearchResult{*metadata, score});
    }
  }

  std::sort(results.begin(), results.end(), [](const SearchResult &lhs, const SearchResult &rhs) {
    if (lhs.score == rhs.score) {
      return lhs.metadata.path < rhs.metadata.path;
    }
    return lhs.score > rhs.score;
  });

  if (results.size() > top_k) {
    results.resize(top_k);
  }
  return results;
}

} // namespace search_engine
