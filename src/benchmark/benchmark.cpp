#include "search_engine/benchmark/benchmark.hpp"

#include "search_engine/index/index_builder.hpp"
#include "search_engine/search/query_engine.hpp"
#include "search_engine/util/thread_pool.hpp"
#include "search_engine/util/timer.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <future>
#include <iomanip>
#include <sstream>
#include <thread>
#include <vector>

namespace search_engine {
namespace {

constexpr std::array<const char *, 12> kTopics = {"revenue",  "pricing",   "leakage",   "machine",
                                                  "learning", "risk",      "financial", "analysis",
                                                  "customer", "growth",    "retention", "forecast"};

// Files are written across sharded subdirectories and generated on a thread pool so that
// preparing a corpus of hundreds of thousands of documents stays fast; a flat single
// directory of that many files degrades filesystem lookups on most platforms.
void generateDataset(const std::filesystem::path &dir, std::size_t files, std::size_t threads) {
  std::filesystem::create_directories(dir);
  constexpr std::size_t kShardSize = 2000;
  const std::size_t shard_count = (files + kShardSize - 1) / kShardSize;
  for (std::size_t shard = 0; shard < shard_count; ++shard) {
    std::filesystem::create_directories(dir / ("shard_" + std::to_string(shard)));
  }

  ThreadPool pool(std::max<std::size_t>(1, threads));
  std::vector<std::future<void>> futures;
  futures.reserve(files);
  for (std::size_t i = 0; i < files; ++i) {
    futures.push_back(pool.enqueue([&dir, i]() {
      const auto shard = i / kShardSize;
      std::ofstream out(dir / ("shard_" + std::to_string(shard)) / ("doc_" + std::to_string(i) + ".txt"));
      for (std::size_t j = 0; j < 80; ++j) {
        out << kTopics[(i + j) % kTopics.size()] << ' ' << kTopics[(i * 3 + j) % kTopics.size()] << ' ';
      }
    }));
  }
  for (auto &future : futures) {
    future.get();
  }
}

struct LatencyStats {
  double p50_us = 0.0;
  double p95_us = 0.0;
  double p99_us = 0.0;
  double queries_per_second = 0.0;
};

double percentile(const std::vector<double> &sorted_values, double fraction) {
  if (sorted_values.empty()) {
    return 0.0;
  }
  const auto rank = static_cast<std::size_t>(fraction * static_cast<double>(sorted_values.size() - 1));
  return sorted_values[rank];
}

// Fires `query_count` concurrent queries across a thread pool (mirroring real multi-client
// traffic) and records each query's own wall-clock latency so we can report percentiles
// rather than a single best-case number.
LatencyStats benchmarkQueries(const InvertedIndex &index, std::size_t query_count, std::size_t threads) {
  static constexpr std::array<const char *, 6> kQueries = {
      "financial AND analysis", "revenue OR pricing", "customer retention",
      "machine learning",       "growth forecast",    "risk leakage",
  };

  const QueryEngine engine(index);
  ThreadPool pool(std::max<std::size_t>(1, threads));
  std::vector<std::future<double>> futures;
  futures.reserve(query_count);

  Timer wall_clock;
  for (std::size_t i = 0; i < query_count; ++i) {
    const std::string query = kQueries[i % kQueries.size()];
    futures.push_back(pool.enqueue([&engine, query]() {
      const auto response = engine.search(query, 10);
      return static_cast<double>(response.elapsed.count());
    }));
  }

  std::vector<double> latencies;
  latencies.reserve(query_count);
  for (auto &future : futures) {
    latencies.push_back(future.get());
  }
  const auto total_seconds = static_cast<double>(wall_clock.elapsed<std::chrono::microseconds>().count()) / 1e6;

  std::sort(latencies.begin(), latencies.end());
  LatencyStats stats;
  stats.p50_us = percentile(latencies, 0.50);
  stats.p95_us = percentile(latencies, 0.95);
  stats.p99_us = percentile(latencies, 0.99);
  stats.queries_per_second = total_seconds > 0.0 ? static_cast<double>(query_count) / total_seconds : 0.0;
  return stats;
}

} // namespace

std::string BenchmarkRunner::run(const std::filesystem::path &workspace, std::size_t max_files,
                                 std::size_t queries_per_size) const {
  const std::array<std::size_t, 7> sizes = {1000, 10000, 50000, 100000, 250000, 500000, 1200000};
  const auto threads = std::max(1u, std::thread::hardware_concurrency());

  std::ostringstream report;
  report << "SearchEngine-CLI Benchmark Report\n";
  report << "Threads: " << threads << "\n\n";
  report << std::left << std::setw(10) << "Files" << std::setw(12) << "Index(ms)" << std::setw(14)
         << "Docs/sec" << std::setw(10) << "p50(us)" << std::setw(10) << "p95(us)" << std::setw(10)
         << "p99(us)" << std::setw(10) << "QPS" << std::setw(14) << "UniqueTerms" << std::setw(12)
         << "Memory(KB)" << "\n";

  std::filesystem::create_directories(workspace);
  for (const auto size : sizes) {
    if (size > max_files) {
      continue;
    }
    const auto dataset = workspace / ("dataset_" + std::to_string(size));
    if (!std::filesystem::exists(dataset)) {
      generateDataset(dataset, size, threads);
    }

    const auto result = IndexBuilder{}.build(dataset, threads);
    const auto stats = result.index.stats();
    const auto elapsed_ms = static_cast<double>(result.elapsed.count());
    const double docs_per_second =
        elapsed_ms > 0.0 ? static_cast<double>(result.files_indexed) / (elapsed_ms / 1000.0)
                         : static_cast<double>(result.files_indexed);

    const auto latency = benchmarkQueries(result.index, queries_per_size, threads);

    report << std::left << std::setw(10) << size << std::setw(12) << result.elapsed.count()
           << std::setw(14) << static_cast<std::size_t>(docs_per_second) << std::setw(10)
           << std::fixed << std::setprecision(0) << latency.p50_us << std::setw(10) << latency.p95_us
           << std::setw(10) << latency.p99_us << std::setw(10)
           << static_cast<std::size_t>(latency.queries_per_second) << std::setw(14) << stats.unique_terms
           << std::setw(12) << stats.estimated_memory_bytes / 1024 << "\n";
  }
  return report.str();
}

} // namespace search_engine
