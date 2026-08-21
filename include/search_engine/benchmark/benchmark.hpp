#pragma once

#include <filesystem>
#include <string>

namespace search_engine {

class BenchmarkRunner {
public:
  // Generates synthetic corpora at increasing sizes (capped by max_files), builds an
  // index for each, and measures indexing throughput plus concurrent query latency
  // (p50/p95/p99) and throughput. Returns a formatted text report.
  std::string run(const std::filesystem::path &workspace, std::size_t max_files = 10000,
                  std::size_t queries_per_size = 500) const;
};

} // namespace search_engine
