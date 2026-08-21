#include "search_engine/ranking/bm25_ranker.hpp"

#include "search_engine/ranking/top_k.hpp"

#include <cmath>
#include <unordered_set>

namespace search_engine {

Bm25Ranker::Bm25Ranker(const InvertedIndex &index, double k1, double b) : index_(index), k1_(k1), b_(b) {}

double Bm25Ranker::scoreTerm(const std::string &term, const Posting &posting, double avg_doc_length) const {
  const auto *metadata = index_.document(posting.document_id);
  if (metadata == nullptr || avg_doc_length <= 0.0) {
    return 0.0;
  }

  const auto total_documents = static_cast<double>(index_.totalDocuments());
  const auto document_frequency = static_cast<double>(index_.documentFrequency(term));
  const double idf = std::log((total_documents - document_frequency + 0.5) / (document_frequency + 0.5) + 1.0);

  const double tf = static_cast<double>(posting.term_frequency);
  const double length_norm = 1.0 - b_ + b_ * (static_cast<double>(metadata->word_count) / avg_doc_length);
  const double denominator = tf + k1_ * length_norm;
  if (denominator == 0.0) {
    return 0.0;
  }

  return idf * (tf * (k1_ + 1.0)) / denominator;
}

std::vector<SearchResult> Bm25Ranker::rank(const std::vector<std::string> &terms,
                                           const std::vector<DocumentId> &candidate_documents,
                                           std::size_t top_k) const {
  std::unordered_set<DocumentId> candidate_set(candidate_documents.begin(), candidate_documents.end());
  std::unordered_map<DocumentId, double> scores;
  scores.reserve(candidate_set.size());

  const double avg_doc_length = index_.averageDocumentLength();

  for (const auto &term : terms) {
    const auto *postings = index_.postingsFor(term);
    if (postings == nullptr) {
      continue;
    }
    for (const auto &posting : *postings) {
      if (candidate_set.find(posting.document_id) != candidate_set.end()) {
        scores[posting.document_id] += scoreTerm(term, posting, avg_doc_length);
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

  return selectTopK(std::move(results), top_k, [](const SearchResult &lhs, const SearchResult &rhs) {
    if (lhs.score == rhs.score) {
      return lhs.metadata.path < rhs.metadata.path;
    }
    return lhs.score > rhs.score;
  });
}

} // namespace search_engine
