#include "search_engine/benchmark/benchmark.hpp"

#include "search_engine/index/index_builder.hpp"
#include "search_engine/search/query_engine.hpp"

#include <array>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <thread>

namespace search_engine {
namespace {

void generateDataset(const std::filesystem::path &dir, std::size_t files) {
  std::filesystem::create_directories(dir);
  const std::array<std::string, 12> topics = {"revenue",     "pricing", "leakage",    "machine",
                                             "learning",    "risk",    "financial",  "analysis",
                                             "customer",    "growth",  "retention",  "forecast"};
  for (std::size_t i = 0; i < files; ++i) {
    std::ofstream out(dir / ("doc_" + std::to_string(i) + ".txt"));
    for (std::size_t j = 0; j < 80; ++j) {
      out << topics[(i + j) % topics.size()] << ' ' << topics[(i * 3 + j) % topics.size()] << ' ';
    }
  }
}

} // namespace

std::string BenchmarkRunner::run(const std::filesystem::path &workspace, std::size_t max_files) const {
  const std::array<std::size_t, 4> sizes = {10, 100, 1000, 10000};
  std::ostringstream report;
  report << "SearchEngine-CLI Benchmark Report\n";
  report << "Threads: " << std::max(1u, std::thread::hardware_concurrency()) << "\n\n";
  report << std::left << std::setw(10) << "Files" << std::setw(18) << "Index(ms)" << std::setw(18)
         << "Query(us)" << std::setw(16) << "UniqueTerms" << std::setw(16) << "Memory(KB)" << "\n";

  std::filesystem::create_directories(workspace);
  for (const auto size : sizes) {
    if (size > max_files) {
      continue;
    }
    const auto dataset = workspace / ("dataset_" + std::to_string(size));
    if (!std::filesystem::exists(dataset)) {
      generateDataset(dataset, size);
    }

    const auto result = IndexBuilder{}.build(dataset, std::max(1u, std::thread::hardware_concurrency()));
    const auto query = QueryEngine(result.index).search("financial AND analysis", 5);
    const auto stats = result.index.stats();

    report << std::left << std::setw(10) << size << std::setw(18) << result.elapsed.count()
           << std::setw(18) << query.elapsed.count() << std::setw(16) << stats.unique_terms
           << std::setw(16) << stats.estimated_memory_bytes / 1024 << "\n";
  }
  return report.str();
}

} // namespace search_engine
