# SearchEngine-CLI

High-performance C++17 command-line search engine with inverted indexing, TF-IDF ranking, multi-threaded document processing, binary persistence, and microsecond-to-millisecond query execution.

## Overview

SearchEngine-CLI is a compact but realistic information retrieval system built to demonstrate production-quality C++ engineering. It recursively scans document directories, tokenizes supported text files, builds an inverted index, ranks matching documents with TF-IDF, and persists the index so future searches do not require a rebuild.

The core search flow mirrors a simplified real search engine:

- Documents are parsed into normalized tokens.
- Tokens are stored in an inverted index as `term -> postings`.
- Queries are normalized through the same text pipeline.
- Candidate documents are selected with boolean query logic.
- Results are ranked by TF-IDF relevance.
- The full index can be saved and loaded as a binary artifact.

## Features

- C++17
- Inverted Index
- TF-IDF Ranking
- Boolean Search with `AND` and `OR`
- Multi-threaded Indexing
- Binary Persistence
- Autocomplete Suggestions
- Benchmark Suite
- Unit Testing

## Architecture

```text
Documents
    |
    v
Tokenizer
    |
    v
Parser
    |
    v
Inverted Index
    |
    v
TF-IDF Ranker
    |
    v
Query Engine
    |
    v
Ranked Results
```

The implementation is split by responsibility:

- `tokenizer`: lowercasing, punctuation removal, stop-word filtering, lightweight stemming.
- `parser`: file discovery, metadata extraction, document term-frequency generation.
- `index`: document table and inverted index storage.
- `ranking`: TF-IDF scoring.
- `search`: query parsing, boolean candidate selection, suggestions.
- `storage`: binary save/load.
- `benchmark`: synthetic dataset generation and timing.
- `cli`: command routing and user-facing output.

See [docs/architecture.md](docs/architecture.md) for a deeper architecture diagram and complexity notes.

## Quick Start

Build with CMake:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Build with Make:

```bash
make
make test
```

Common commands:

```bash
./build/search-engine build ./documents --threads 4
./build/search-engine search "machine learning"
./build/search-engine search "revenue AND leakage"
./build/search-engine search "revenue OR pricing" --top 5
./build/search-engine suggest reve
./build/search-engine stats
./build/search-engine save index.bin
./build/search-engine load index.bin
./build/search-engine benchmark
./build/search-engine clear
```

`build` writes `.search_engine_index.bin` in the current directory. `search`, `stats`, `suggest`, and `save` use that active index by default. Pass `--index path/to/index.bin` to query a specific index.

## Terminal Demo

The following output was captured from a local validation run using three smoke-test documents.

```bash
./build/search-engine build tmp/smoke_docs --threads 4
```

```text
Indexed 3 files
Index Build Time: 1ms
Documents: 3
Unique Terms: 18
Indexed Words: 23
Postings: 23
Estimated Memory: 820B
Saved: ".search_engine_index.bin"
```

```bash
./build/search-engine search "revenue AND leakage"
```

```text
Query Time: 4us

1. annual_report.txt
   Score: 0.298083
   Path: /Users/ammarmalick/Documents/Codex/2026-06-14/build-a-production-quality-c-17/outputs/SearchEngine-CLI/tmp/smoke_docs/annual_report.txt
```

```bash
./build/search-engine stats
```

```text
Documents: 3
Unique Terms: 18
Indexed Words: 23
Postings: 23
Estimated Memory: 820B
```

```bash
./build/search-engine suggest reve
```

```text
revenue
```

```bash
./build/search-engine save tmp/smoke_index.bin
```

```text
Saved index to tmp/smoke_index.bin
```

```bash
./build/search-engine load tmp/smoke_index.bin
```

```text
Loaded active index from tmp/smoke_index.bin
Documents: 3
Unique Terms: 18
Indexed Words: 23
Postings: 23
Estimated Memory: 820B
```

## Performance

Benchmark command:

```bash
./build/search-engine benchmark
```

Measured output from the local validation run:

```text
SearchEngine-CLI Benchmark Report
Threads: 8

Files     Index(ms)         Query(us)         UniqueTerms     Memory(KB)
10        0                 20                12              2
100       2                 65                12              20
1000      19                1200              12              174
10000     491               160379            12              2317
```

| Documents | Unique Terms | Indexing Time | Query Time | Estimated Memory |
|---:|---:|---:|---:|---:|
| 10 | 12 | 0 ms | 20 us | 2 KB |
| 100 | 12 | 2 ms | 65 us | 20 KB |
| 1,000 | 12 | 19 ms | 1,200 us | 174 KB |
| 10,000 | 12 | 491 ms | 160,379 us | 2,317 KB |

The benchmark dataset is synthetic and intentionally small-vocabulary, which is why unique terms remain constant while postings and document volume grow.

## Complexity Analysis

- Index Build: `O(total_tokens)`
- Lookup: `O(1)` average for term lookup in the hash table
- Boolean Candidate Selection: `O(sum(document_frequency(query_terms)))`
- Ranking: `O(matches log matches)` after scoring candidate documents
- Memory: `O(unique_terms + postings + documents)`
- Persistence: `O(documents + postings)` for save/load

## Technical Highlights

The inverted index is implemented with `std::unordered_map<std::string, std::vector<Posting>>`, giving average constant-time term lookup and cache-friendly postings traversal.

Ranking uses normalized term frequency multiplied by smoothed inverse document frequency:

```text
tf = term_frequency / document_word_count
idf = log((1 + total_documents) / (1 + document_frequency)) + 1
score = sum(tf * idf)
```

Concurrency is handled by a small thread pool. Each worker independently parses and tokenizes a document into a local term-frequency map. Parsed documents are merged into the central index after worker completion, which keeps indexing deterministic and avoids high-contention shared writes.

Persistence uses a custom binary format that stores document metadata, term strings, and postings lists. This keeps the project dependency-free while still supporting realistic save/load workflows.

## Project Structure

```text
SearchEngine-CLI/
├── CMakeLists.txt
├── Makefile
├── README.md
├── docs/
│   └── architecture.md
├── include/search_engine/
│   ├── benchmark/
│   ├── cli/
│   ├── index/
│   ├── parser/
│   ├── ranking/
│   ├── search/
│   ├── storage/
│   ├── tokenizer/
│   └── util/
├── src/
│   ├── benchmark/
│   ├── cli/
│   ├── index/
│   ├── parser/
│   ├── ranking/
│   ├── search/
│   ├── storage/
│   ├── tokenizer/
│   ├── util/
│   └── main.cpp
└── tests/
    └── search_engine_tests.cpp
```

## Testing

```bash
make test
```

Validation output:

```text
[PASS] tokenizer
[PASS] parser_and_index
[PASS] query_engine_ranking_and_boolean
[PASS] persistence
4 tests passed.
```

## Recruiter Notes

This project demonstrates practical software engineering skills across:

- Data structures: hash maps, postings lists, metadata tables.
- Algorithms: tokenization, boolean retrieval, TF-IDF ranking, top-result sorting.
- Systems programming: filesystem traversal, binary serialization, CLI design.
- Concurrent programming: thread pool based document processing.
- Performance optimization: inverted index lookup, local per-document aggregation, benchmark instrumentation.
- Software architecture: modular boundaries, testable components, documented complexity.

## Resume Bullet

Built a high-performance C++17 search engine supporting multi-threaded indexing, TF-IDF ranking, inverted indexes, binary persistence, and millisecond query execution across thousands of documents.
