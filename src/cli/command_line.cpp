#include "search_engine/cli/command_line.hpp"

#include "search_engine/benchmark/benchmark.hpp"
#include "search_engine/index/index_builder.hpp"
#include "search_engine/search/query_engine.hpp"
#include "search_engine/storage/index_storage.hpp"

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <thread>

namespace search_engine {
namespace {

const std::filesystem::path kDefaultIndex = ".search_engine_index.bin";

std::string humanBytes(std::size_t bytes) {
  const char *units[] = {"B", "KB", "MB", "GB"};
  double value = static_cast<double>(bytes);
  std::size_t unit = 0;
  while (value >= 1024.0 && unit < 3) {
    value /= 1024.0;
    ++unit;
  }
  std::ostringstream out;
  out << std::fixed << std::setprecision(unit == 0 ? 0 : 2) << value << units[unit];
  return out.str();
}

void printStats(const InvertedIndex &index) {
  const auto stats = index.stats();
  std::cout << "Documents: " << stats.total_documents << "\n";
  std::cout << "Unique Terms: " << stats.unique_terms << "\n";
  std::cout << "Indexed Words: " << stats.total_indexed_words << "\n";
  std::cout << "Postings: " << stats.postings << "\n";
  std::cout << "Estimated Memory: " << humanBytes(stats.estimated_memory_bytes) << "\n";
}

std::size_t parseThreads(const std::vector<std::string> &args) {
  for (std::size_t i = 0; i + 1 < args.size(); ++i) {
    if (args[i] == "--threads") {
      return static_cast<std::size_t>(std::stoul(args[i + 1]));
    }
  }
  return std::max(1u, std::thread::hardware_concurrency());
}

std::size_t parseTopK(const std::vector<std::string> &args) {
  for (std::size_t i = 0; i + 1 < args.size(); ++i) {
    if (args[i] == "--top") {
      return static_cast<std::size_t>(std::stoul(args[i + 1]));
    }
  }
  return 10;
}

std::filesystem::path parseIndexPath(const std::vector<std::string> &args) {
  for (std::size_t i = 0; i + 1 < args.size(); ++i) {
    if (args[i] == "--index") {
      return args[i + 1];
    }
  }
  return kDefaultIndex;
}

RankingMethod parseRankingMethod(const std::vector<std::string> &args) {
  for (std::size_t i = 0; i + 1 < args.size(); ++i) {
    if (args[i] == "--rank") {
      return args[i + 1] == "tfidf" ? RankingMethod::TfIdf : RankingMethod::Bm25;
    }
  }
  return RankingMethod::Bm25;
}

} // namespace

int CommandLine::run(const std::vector<std::string> &args) const {
  if (args.empty() || args[0] == "help" || args[0] == "--help") {
    printHelp();
    return 0;
  }

  try {
    const auto &command = args[0];
    if (command == "build") {
      if (args.size() < 2) {
        throw std::runtime_error("build requires a directory");
      }
      const auto threads = parseThreads(args);
      const auto result = IndexBuilder{}.build(args[1], threads);
      IndexStorage::save(result.index, kDefaultIndex);

      std::cout << "Indexed " << result.files_indexed << " files";
      if (result.files_failed != 0) {
        std::cout << " (" << result.files_failed << " failed)";
      }
      std::cout << "\n";
      std::cout << "Index Build Time: " << result.elapsed.count() << "ms\n";
      printStats(result.index);
      std::cout << "Saved: " << kDefaultIndex << "\n";
      return 0;
    }

    if (command == "search") {
      if (args.size() < 2) {
        throw std::runtime_error("search requires a query");
      }
      const auto index = IndexStorage::load(parseIndexPath(args));
      const auto response = QueryEngine(index).search(args[1], parseTopK(args), parseRankingMethod(args));
      std::cout << "Query Time: " << response.elapsed.count() << "us\n\n";
      for (std::size_t i = 0; i < response.results.size(); ++i) {
        const auto &result = response.results[i];
        std::cout << (i + 1) << ". " << result.metadata.filename << "\n";
        std::cout << "   Score: " << std::fixed << std::setprecision(6) << result.score << "\n";
        std::cout << "   Path: " << result.metadata.path << "\n";
      }
      if (response.results.empty()) {
        std::cout << "No results.\n";
      }
      return 0;
    }

    if (command == "suggest") {
      if (args.size() < 2) {
        throw std::runtime_error("suggest requires a prefix");
      }
      const auto index = IndexStorage::load(parseIndexPath(args));
      for (const auto &suggestion : QueryEngine(index).suggest(args[1], parseTopK(args))) {
        std::cout << suggestion << "\n";
      }
      return 0;
    }

    if (command == "stats") {
      printStats(IndexStorage::load(parseIndexPath(args)));
      return 0;
    }

    if (command == "save") {
      if (args.size() < 2) {
        throw std::runtime_error("save requires a destination path");
      }
      std::filesystem::copy_file(kDefaultIndex, args[1], std::filesystem::copy_options::overwrite_existing);
      std::cout << "Saved index to " << args[1] << "\n";
      return 0;
    }

    if (command == "load") {
      if (args.size() < 2) {
        throw std::runtime_error("load requires an index path");
      }
      const auto index = IndexStorage::load(args[1]);
      IndexStorage::save(index, kDefaultIndex);
      std::cout << "Loaded active index from " << args[1] << "\n";
      printStats(index);
      return 0;
    }

    if (command == "benchmark") {
      std::size_t max_files = 10000;
      std::size_t queries_per_size = 500;
      for (std::size_t i = 1; i + 1 < args.size(); ++i) {
        if (args[i] == "--max-files") {
          max_files = static_cast<std::size_t>(std::stoul(args[i + 1]));
        }
        if (args[i] == "--queries") {
          queries_per_size = static_cast<std::size_t>(std::stoul(args[i + 1]));
        }
      }
      const auto report = BenchmarkRunner{}.run("benchmark_data", max_files, queries_per_size);
      std::cout << report;
      std::ofstream out("benchmark_report.txt");
      out << report;
      return 0;
    }

    if (command == "clear") {
      std::filesystem::remove(kDefaultIndex);
      std::cout << "Cleared active index.\n";
      return 0;
    }

    throw std::runtime_error("unknown command: " + command);
  } catch (const std::exception &error) {
    std::cerr << "Error: " << error.what() << "\n\n";
    printHelp();
    return 1;
  }
}

void CommandLine::printHelp() {
  std::cout << "SearchEngine-CLI\n\n";
  std::cout << "Commands:\n";
  std::cout << "  search-engine build <dir> [--threads N]\n";
  std::cout << "  search-engine search <query> [--top K] [--index path] [--rank bm25|tfidf]\n";
  std::cout << "  search-engine suggest <prefix> [--top K] [--index path]\n";
  std::cout << "  search-engine stats [--index path]\n";
  std::cout << "  search-engine save <index.bin>\n";
  std::cout << "  search-engine load <index.bin>\n";
  std::cout << "  search-engine benchmark [--max-files N] [--queries N]\n";
  std::cout << "  search-engine clear\n";
}

} // namespace search_engine
