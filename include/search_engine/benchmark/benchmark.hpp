#pragma once

#include <filesystem>
#include <string>

namespace search_engine {

class BenchmarkRunner {
public:
  std::string run(const std::filesystem::path &workspace, std::size_t max_files = 10000) const;
};

} // namespace search_engine
