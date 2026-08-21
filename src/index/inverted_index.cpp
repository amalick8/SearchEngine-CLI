#include "search_engine/index/inverted_index.hpp"

#include <algorithm>

namespace search_engine {

void InvertedIndex::clear() {
  documents_.clear();
  index_.clear();
  total_indexed_words_ = 0;
}

void InvertedIndex::reserve(std::size_t documents_hint) {
  documents_.reserve(documents_hint);
  index_.reserve(documents_hint * 32);
}

void InvertedIndex::addDocument(const ParsedDocument &document) {
  if (documents_.size() <= document.metadata.id) {
    documents_.resize(static_cast<std::size_t>(document.metadata.id) + 1);
  }
  documents_[document.metadata.id] = document.metadata;
  total_indexed_words_ += document.metadata.word_count;

  for (const auto &[term, frequency] : document.term_frequencies) {
    index_[term].push_back(Posting{document.metadata.id, frequency});
  }
}

const std::vector<Posting> *InvertedIndex::postingsFor(const std::string &term) const {
  const auto it = index_.find(term);
  if (it == index_.end()) {
    return nullptr;
  }
  return &it->second;
}

const DocumentMetadata *InvertedIndex::document(DocumentId id) const {
  const auto index = static_cast<std::size_t>(id);
  if (index >= documents_.size() || documents_[index].path.empty()) {
    return nullptr;
  }
  return &documents_[index];
}

const std::vector<DocumentMetadata> &InvertedIndex::documents() const { return documents_; }

const std::unordered_map<std::string, std::vector<Posting>> &InvertedIndex::terms() const { return index_; }

std::size_t InvertedIndex::documentFrequency(const std::string &term) const {
  const auto postings = postingsFor(term);
  return postings == nullptr ? 0 : postings->size();
}

std::size_t InvertedIndex::totalDocuments() const {
  return static_cast<std::size_t>(std::count_if(documents_.begin(), documents_.end(),
                                               [](const DocumentMetadata &doc) { return !doc.path.empty(); }));
}

std::size_t InvertedIndex::totalIndexedWords() const { return total_indexed_words_; }

double InvertedIndex::averageDocumentLength() const {
  const auto document_count = totalDocuments();
  if (document_count == 0) {
    return 0.0;
  }
  return static_cast<double>(total_indexed_words_) / static_cast<double>(document_count);
}

IndexStats InvertedIndex::stats() const {
  IndexStats stats;
  stats.total_documents = totalDocuments();
  stats.unique_terms = index_.size();
  stats.total_indexed_words = total_indexed_words_;

  for (const auto &[term, postings] : index_) {
    stats.postings += postings.size();
    stats.estimated_memory_bytes += term.capacity();
    stats.estimated_memory_bytes += postings.capacity() * sizeof(Posting);
  }
  stats.estimated_memory_bytes += documents_.capacity() * sizeof(DocumentMetadata);
  return stats;
}

} // namespace search_engine
