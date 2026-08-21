#pragma once

#include "search_engine/parser/document_parser.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace search_engine {

struct Posting {
  DocumentId document_id = 0;
  std::uint32_t term_frequency = 0;
};

struct IndexStats {
  std::size_t total_documents = 0;
  std::size_t unique_terms = 0;
  std::size_t total_indexed_words = 0;
  std::size_t postings = 0;
  std::size_t estimated_memory_bytes = 0;
};

class InvertedIndex {
public:
  void clear();
  void addDocument(const ParsedDocument &document);

  const std::vector<Posting> *postingsFor(const std::string &term) const;
  const DocumentMetadata *document(DocumentId id) const;
  const std::vector<DocumentMetadata> &documents() const;
  const std::unordered_map<std::string, std::vector<Posting>> &terms() const;

  std::size_t documentFrequency(const std::string &term) const;
  std::size_t totalDocuments() const;
  std::size_t totalIndexedWords() const;
  double averageDocumentLength() const;
  IndexStats stats() const;

  void reserve(std::size_t documents_hint);

private:
  std::vector<DocumentMetadata> documents_;
  std::unordered_map<std::string, std::vector<Posting>> index_;
  std::size_t total_indexed_words_ = 0;
};

} // namespace search_engine
