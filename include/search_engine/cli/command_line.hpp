#pragma once

#include <string>
#include <vector>

namespace search_engine {

class CommandLine {
public:
  int run(const std::vector<std::string> &args) const;

private:
  static void printHelp();
};

} // namespace search_engine
