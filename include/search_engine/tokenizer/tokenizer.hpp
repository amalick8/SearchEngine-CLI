#pragma once

#include <string>
#include <unordered_set>
#include <vector>

namespace search_engine {

class Tokenizer {
public:
  explicit Tokenizer(bool enable_stemming = true);

  std::vector<std::string> tokenize(const std::string &text) const;
  std::string normalizeToken(const std::string &token) const;
  bool isStopWord(const std::string &token) const;

private:
  bool enable_stemming_;
  std::unordered_set<std::string> stop_words_;

  static std::string stem(const std::string &token);
};

} // namespace search_engine
