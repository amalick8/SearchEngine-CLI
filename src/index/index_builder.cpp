#include "search_engine/index/index_builder.hpp"

#include "search_engine/util/thread_pool.hpp"
#include "search_engine/util/timer.hpp"

#include <atomic>
#include <future>
#include <thread>

namespace search_engine {

IndexBuilder::IndexBuilder(DocumentParser parser) : parser_(std::move(parser)) {}

BuildResult IndexBuilder::buildSingleThreaded(const std::filesystem::path &root) const {
  return build(root, 1);
}

BuildResult IndexBuilder::build(const std::filesystem::path &root, std::size_t thread_count) const {
  Timer timer;
  BuildResult result;
  const auto files = parser_.discoverFiles(root);
  result.files_seen = files.size();

  InvertedIndex index;
  index.reserve(files.size());

  if (thread_count <= 1) {
    for (std::size_t i = 0; i < files.size(); ++i) {
      try {
        index.addDocument(parser_.parse(files[i], static_cast<DocumentId>(i)));
        ++result.files_indexed;
      } catch (...) {
        ++result.files_failed;
      }
    }
    result.index = std::move(index);
    result.elapsed = timer.elapsed<std::chrono::milliseconds>();
    return result;
  }

  ThreadPool pool(thread_count);
  std::vector<std::future<ParsedDocument>> futures;
  futures.reserve(files.size());

  for (std::size_t i = 0; i < files.size(); ++i) {
    const auto file = files[i];
    futures.push_back(pool.enqueue([this, file, i]() {
      return parser_.parse(file, static_cast<DocumentId>(i));
    }));
  }

  for (auto &future : futures) {
    try {
      index.addDocument(future.get());
      ++result.files_indexed;
    } catch (...) {
      ++result.files_failed;
    }
  }

  result.index = std::move(index);
  result.elapsed = timer.elapsed<std::chrono::milliseconds>();
  return result;
}

} // namespace search_engine
