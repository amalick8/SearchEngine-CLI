#include "search_engine/storage/index_storage.hpp"

#include <fstream>
#include <stdexcept>

namespace search_engine {
namespace {

constexpr char kMagic[] = {'S', 'E', 'C', 'L', 'I', '1', '\0', '\0'};

template <typename T> void writePod(std::ostream &out, const T &value) {
  out.write(reinterpret_cast<const char *>(&value), sizeof(T));
}

template <typename T> T readPod(std::istream &in) {
  T value{};
  in.read(reinterpret_cast<char *>(&value), sizeof(T));
  if (!in) {
    throw std::runtime_error("corrupt index file");
  }
  return value;
}

void writeString(std::ostream &out, const std::string &value) {
  const auto size = static_cast<std::uint64_t>(value.size());
  writePod(out, size);
  out.write(value.data(), static_cast<std::streamsize>(value.size()));
}

std::string readString(std::istream &in) {
  const auto size = readPod<std::uint64_t>(in);
  std::string value(size, '\0');
  in.read(value.data(), static_cast<std::streamsize>(size));
  if (!in) {
    throw std::runtime_error("corrupt index file");
  }
  return value;
}

} // namespace

void IndexStorage::save(const InvertedIndex &index, const std::filesystem::path &path) {
  std::ofstream out(path, std::ios::binary);
  if (!out) {
    throw std::runtime_error("failed to open index for writing: " + path.string());
  }

  out.write(kMagic, sizeof(kMagic));

  const auto &documents = index.documents();
  writePod(out, static_cast<std::uint64_t>(documents.size()));
  for (const auto &metadata : documents) {
    writePod(out, metadata.id);
    writeString(out, metadata.filename);
    writeString(out, metadata.path);
    writePod(out, static_cast<std::uint64_t>(metadata.file_size));
    writePod(out, static_cast<std::uint64_t>(metadata.word_count));
    writePod(out, metadata.last_modified_epoch_seconds);
  }

  const auto &terms = index.terms();
  writePod(out, static_cast<std::uint64_t>(terms.size()));
  for (const auto &[term, postings] : terms) {
    writeString(out, term);
    writePod(out, static_cast<std::uint64_t>(postings.size()));
    for (const auto &posting : postings) {
      writePod(out, posting.document_id);
      writePod(out, posting.term_frequency);
    }
  }
}

InvertedIndex IndexStorage::load(const std::filesystem::path &path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    throw std::runtime_error("failed to open index for reading: " + path.string());
  }

  char magic[sizeof(kMagic)]{};
  in.read(magic, sizeof(magic));
  if (std::string(magic, sizeof(magic)) != std::string(kMagic, sizeof(kMagic))) {
    throw std::runtime_error("unsupported index format: " + path.string());
  }

  const auto document_count = readPod<std::uint64_t>(in);
  std::vector<DocumentMetadata> documents;
  documents.reserve(static_cast<std::size_t>(document_count));
  for (std::uint64_t i = 0; i < document_count; ++i) {
    DocumentMetadata metadata;
    metadata.id = readPod<DocumentId>(in);
    metadata.filename = readString(in);
    metadata.path = readString(in);
    metadata.file_size = static_cast<std::uintmax_t>(readPod<std::uint64_t>(in));
    metadata.word_count = static_cast<std::size_t>(readPod<std::uint64_t>(in));
    metadata.last_modified_epoch_seconds = readPod<std::int64_t>(in);
    documents.push_back(std::move(metadata));
  }

  std::vector<ParsedDocument> parsed_documents(documents.size());
  for (const auto &metadata : documents) {
    if (metadata.id < parsed_documents.size()) {
      parsed_documents[metadata.id].metadata = metadata;
    }
  }

  const auto term_count = readPod<std::uint64_t>(in);
  for (std::uint64_t i = 0; i < term_count; ++i) {
    const auto term = readString(in);
    const auto posting_count = readPod<std::uint64_t>(in);
    for (std::uint64_t j = 0; j < posting_count; ++j) {
      const auto document_id = readPod<DocumentId>(in);
      const auto frequency = readPod<std::uint32_t>(in);
      if (document_id < parsed_documents.size()) {
        parsed_documents[document_id].term_frequencies[term] = frequency;
      }
    }
  }

  InvertedIndex index;
  index.reserve(parsed_documents.size());
  for (const auto &document : parsed_documents) {
    if (!document.metadata.path.empty()) {
      index.addDocument(document);
    }
  }
  return index;
}

} // namespace search_engine
