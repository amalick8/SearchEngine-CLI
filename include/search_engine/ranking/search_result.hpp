#pragma once

#include "search_engine/parser/document_parser.hpp"

namespace search_engine {

struct SearchResult {
  DocumentMetadata metadata;
  double score = 0.0;
};

} // namespace search_engine
