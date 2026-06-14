#include "search_engine/tokenizer/tokenizer.hpp"

#include <algorithm>
#include <cctype>

namespace search_engine {
namespace {

bool endsWith(const std::string &value, const std::string &suffix) {
  return value.size() >= suffix.size() &&
         value.compare(value.size() - suffix.size(), suffix.size(), suffix) == 0;
}

} // namespace

Tokenizer::Tokenizer(bool enable_stemming)
    : enable_stemming_(enable_stemming),
      stop_words_({"a",     "an",    "and",   "are",  "as",   "at",    "be",
                   "but",   "by",    "for",   "from", "has",  "have",  "he",
                   "her",   "his",   "i",     "in",   "is",   "it",    "its",
                   "of",    "on",    "or",    "our",  "she",  "that",  "the",
                   "their", "them",  "this",  "to",   "was",  "were",  "will",
                   "with",  "you",   "your",  "we",   "they", "not"}) {}

std::vector<std::string> Tokenizer::tokenize(const std::string &text) const {
  std::vector<std::string> tokens;
  std::string current;

  auto flush = [&]() {
    if (current.empty()) {
      return;
    }
    auto normalized = normalizeToken(current);
    if (!normalized.empty() && !isStopWord(normalized)) {
      tokens.push_back(std::move(normalized));
    }
    current.clear();
  };

  for (char raw : text) {
    const auto ch = static_cast<unsigned char>(raw);
    if (std::isalnum(ch)) {
      current.push_back(static_cast<char>(std::tolower(ch)));
    } else {
      flush();
    }
  }
  flush();
  return tokens;
}

std::string Tokenizer::normalizeToken(const std::string &token) const {
  std::string normalized;
  normalized.reserve(token.size());
  for (char raw : token) {
    const auto ch = static_cast<unsigned char>(raw);
    if (std::isalnum(ch)) {
      normalized.push_back(static_cast<char>(std::tolower(ch)));
    }
  }

  if (enable_stemming_) {
    normalized = stem(normalized);
  }
  return normalized;
}

bool Tokenizer::isStopWord(const std::string &token) const {
  return stop_words_.find(token) != stop_words_.end();
}

std::string Tokenizer::stem(const std::string &token) {
  if (token.size() > 5 && endsWith(token, "ies")) {
    return token.substr(0, token.size() - 3) + "y";
  }
  if (token.size() > 5 && endsWith(token, "ing")) {
    auto root = token.substr(0, token.size() - 3);
    if (!root.empty() && root.back() == 'c') {
      root.push_back('e');
    }
    return root;
  }
  if (token.size() > 4 && endsWith(token, "ed")) {
    return token.substr(0, token.size() - 2);
  }
  if (token.size() > 4 && endsWith(token, "es")) {
    return token.substr(0, token.size() - 2);
  }
  if (token.size() > 3 && endsWith(token, "s") && !endsWith(token, "sis") && !endsWith(token, "ss") &&
      !endsWith(token, "us")) {
    return token.substr(0, token.size() - 1);
  }
  return token;
}

} // namespace search_engine
