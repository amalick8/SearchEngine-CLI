#include "search_engine/search/query_engine.hpp"

#include "search_engine/ranking/bm25_ranker.hpp"
#include "search_engine/ranking/tfidf_ranker.hpp"
#include "search_engine/util/timer.hpp"

#include <algorithm>
#include <cctype>
#include <set>
#include <unordered_map>
#include <unordered_set>

namespace search_engine {
namespace {

std::string upperAscii(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(),
                 [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
  return value;
}

} // namespace

QueryEngine::QueryEngine(const InvertedIndex &index, Tokenizer tokenizer)
    : index_(index), tokenizer_(std::move(tokenizer)) {}

ParsedQuery QueryEngine::parseQuery(const std::string &raw_query) const {
  ParsedQuery parsed;
  QueryMode explicit_mode = QueryMode::Any;

  std::string cleaned = raw_query;
  cleaned.erase(std::remove(cleaned.begin(), cleaned.end(), '"'), cleaned.end());

  std::vector<std::string> rough_tokens;
  std::string token;
  for (char ch : cleaned) {
    if (std::isspace(static_cast<unsigned char>(ch))) {
      if (!token.empty()) {
        rough_tokens.push_back(token);
        token.clear();
      }
    } else {
      token.push_back(ch);
    }
  }
  if (!token.empty()) {
    rough_tokens.push_back(token);
  }

  for (const auto &rough : rough_tokens) {
    const auto op = upperAscii(rough);
    if (op == "AND") {
      explicit_mode = QueryMode::All;
      continue;
    }
    if (op == "OR") {
      explicit_mode = QueryMode::Any;
      continue;
    }
    auto normalized = tokenizer_.tokenize(rough);
    parsed.terms.insert(parsed.terms.end(), normalized.begin(), normalized.end());
  }

  std::sort(parsed.terms.begin(), parsed.terms.end());
  parsed.terms.erase(std::unique(parsed.terms.begin(), parsed.terms.end()), parsed.terms.end());
  parsed.mode = explicit_mode;
  return parsed;
}

std::vector<DocumentId> QueryEngine::candidateDocuments(const ParsedQuery &query) const {
  if (query.terms.empty()) {
    return {};
  }

  std::unordered_map<DocumentId, std::size_t> counts;
  for (const auto &term : query.terms) {
    const auto *postings = index_.postingsFor(term);
    if (postings == nullptr && query.mode == QueryMode::All) {
      return {};
    }
    if (postings == nullptr) {
      continue;
    }
    for (const auto &posting : *postings) {
      ++counts[posting.document_id];
    }
  }

  std::vector<DocumentId> candidates;
  for (const auto &[document_id, count] : counts) {
    if (query.mode == QueryMode::Any || count == query.terms.size()) {
      candidates.push_back(document_id);
    }
  }
  return candidates;
}

QueryResponse QueryEngine::search(const std::string &raw_query, std::size_t top_k, RankingMethod method) const {
  Timer timer;
  QueryResponse response;
  response.query = parseQuery(raw_query);
  const auto candidates = candidateDocuments(response.query);
  if (method == RankingMethod::TfIdf) {
    response.results = TfidfRanker(index_).rank(response.query.terms, candidates, top_k);
  } else {
    response.results = Bm25Ranker(index_).rank(response.query.terms, candidates, top_k);
  }
  response.elapsed = timer.elapsed<std::chrono::microseconds>();
  return response;
}

std::vector<std::string> QueryEngine::suggest(const std::string &prefix, std::size_t limit) const {
  const auto tokens = tokenizer_.tokenize(prefix);
  if (tokens.empty()) {
    return {};
  }
  const auto normalized_prefix = tokens.front();

  std::vector<std::pair<std::string, std::size_t>> matches;
  for (const auto &[term, postings] : index_.terms()) {
    if (term.rfind(normalized_prefix, 0) == 0) {
      matches.emplace_back(term, postings.size());
    }
  }

  std::sort(matches.begin(), matches.end(), [](const auto &lhs, const auto &rhs) {
    if (lhs.second == rhs.second) {
      return lhs.first < rhs.first;
    }
    return lhs.second > rhs.second;
  });

  std::vector<std::string> suggestions;
  for (const auto &[term, ignored] : matches) {
    (void)ignored;
    suggestions.push_back(term);
    if (suggestions.size() == limit) {
      break;
    }
  }
  return suggestions;
}

} // namespace search_engine
