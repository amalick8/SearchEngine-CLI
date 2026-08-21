# SearchEngine-CLI

A C++17 command-line search engine I built to actually learn how information retrieval systems work under the hood, instead of just calling a library. It indexes a directory of text files with a multithreaded inverted-index builder, ranks results with BM25 (the same family of ranking function real search engines use), and persists everything to a compact binary index so repeat searches don't require a rebuild.

## Overview

The core pipeline mirrors a simplified real search engine:

- Documents are parsed and normalized through a shared tokenizer (lowercasing, punctuation stripping, stop-word removal, lightweight stemming).
- Tokens are aggregated into an inverted index: `term -> postings list`.
- Queries go through the same tokenizer, then boolean `AND`/`OR` candidate selection.
- Candidates are scored with BM25 (default) or TF-IDF, and the top-k results are pulled out with a bounded min-heap instead of a full sort.
- The whole index can be saved/loaded as a binary file.

## Features

- C++17, no external dependencies
- Inverted index with `O(1)`-average term lookup
- **BM25 ranking** (default) with selectable TF-IDF fallback (`--rank tfidf`)
- Boolean search with `AND` / `OR`
- **Heap-based top-k retrieval** — `O(n log k)` instead of `O(n log n)` for result selection
- Multithreaded indexing via a small thread pool, with deterministic output regardless of thread count
- Binary persistence
- Autocomplete/prefix suggestions
- Benchmark suite measuring indexing throughput and concurrent query latency (p50/p95/p99)
- 22 test cases / 70+ assertions covering tokenization, parsing, ranking, concurrency, and malformed/edge-case input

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
BM25 / TF-IDF Ranker
    |
    v
Heap-based Top-K Selection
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
- `ranking`: BM25 and TF-IDF scoring, plus the shared heap-based top-k selection utility.
- `search`: query parsing, boolean candidate selection, suggestions.
- `storage`: binary save/load.
- `benchmark`: synthetic dataset generation, indexing throughput, and concurrent query latency/throughput measurement.
- `cli`: command routing and user-facing output.

See [docs/architecture.md](docs/architecture.md) for a deeper architecture diagram, complexity notes, and why BM25 is the default ranker.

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
./build/search-engine search "revenue OR pricing" --top 5 --rank tfidf
./build/search-engine suggest reve
./build/search-engine stats
./build/search-engine save index.bin
./build/search-engine load index.bin
./build/search-engine benchmark --max-files 1200000 --queries 2000
./build/search-engine clear
```

`build` writes `.search_engine_index.bin` in the current directory. `search`, `stats`, `suggest`, and `save` use that active index by default. Pass `--index path/to/index.bin` to query a specific index, and `--rank bm25|tfidf` to pick the ranking method (BM25 is the default).

## Terminal Demo

```bash
./build/search-engine build /tmp/smoke_docs --threads 4
```

```text
Indexed 3 files
Index Build Time: 0ms
Documents: 3
Unique Terms: 12
Indexed Words: 12
Postings: 12
Estimated Memory: 564B
Saved: ".search_engine_index.bin"
```

```bash
./build/search-engine search "revenue AND leakage"
```

```text
Query Time: 16us

1. annual_report.txt
   Score: 1.601354
   Path: /tmp/smoke_docs/annual_report.txt
```

```bash
./build/search-engine search "revenue AND leakage" --rank tfidf
```

```text
Query Time: 15us

1. annual_report.txt
   Score: 0.564382
   Path: /tmp/smoke_docs/annual_report.txt
```

```bash
./build/search-engine suggest rev
```

```text
revenue
```

## Performance

<!-- BENCHMARK_TABLE -->

The benchmark command generates synthetic corpora at each size, builds an index on all available cores, then fires several hundred to a few thousand concurrent queries through a thread pool to measure p50/p95/p99 query latency and sustained queries/sec — not just a single best-case query. Full output is written to `benchmark_report.txt`.

## Complexity Analysis

- Index Build: `O(total_tokens)`
- Lookup: `O(1)` average for term lookup in the hash table
- Boolean Candidate Selection: `O(sum(document_frequency(query_terms)))`
- Scoring: `O(sum(postings_for_query_terms))` across `n` matched documents
- Top-k Selection: `O(n log k)` via a bounded min-heap (previously `O(n log n)` from a full sort)
- Memory: `O(unique_terms + postings + documents)`
- Persistence: `O(documents + postings)` for save/load

## Technical Highlights

**BM25 ranking.** The inverted index is implemented with `std::unordered_map<std::string, std::vector<Posting>>`, giving average constant-time term lookup and cache-friendly postings traversal. Ranking uses Okapi BM25:

```text
idf(term)  = ln((N - df + 0.5) / (df + 0.5) + 1)
score(D,Q) = sum over term in Q of:
             idf(term) * (tf * (k1 + 1)) / (tf + k1 * (1 - b + b * |D| / avgdl))
```

BM25 was chosen over plain TF-IDF because it saturates the reward for repeated terms (a document repeating a word 50 times doesn't score ~50x higher) and explicitly normalizes for document length against the corpus average. TF-IDF is still available via `--rank tfidf` for comparison.

**Heap-based top-k retrieval.** Earlier versions of this project scored every matching document, `std::sort`-ed the full result set, and then truncated to the requested `top_k` — `O(n log n)` work to answer a question that only needs the best `k` answers. Result selection now runs through a shared `selectTopK` helper that keeps a bounded min-heap of size `k`: each of the remaining `n - k` candidates costs one comparison against the heap's root instead of a full sort placement. That's `O(n log k)`, which is a meaningful difference once a broad query matches thousands of documents but the user only asked for the top 10.

**Concurrency.** Indexing is handled by a small thread pool. Each worker independently parses and tokenizes a document into a local term-frequency map; parsed documents are merged into the central index sequentially, in original file order, after each worker completes. That keeps index construction deterministic — the same corpus produces byte-identical postings lists whether it's indexed with 1 thread or 8 — while still parallelizing the I/O- and CPU-bound parsing work. Query execution is stateless and read-only against the index, so concurrent queries scale across threads without any locking.

**Persistence.** A custom binary format stores document metadata, term strings, and postings lists. This keeps the project dependency-free while still supporting realistic save/load workflows.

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
│   │   ├── bm25_ranker.hpp
│   │   ├── tfidf_ranker.hpp
│   │   ├── search_result.hpp
│   │   └── top_k.hpp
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
│   │   ├── bm25_ranker.cpp
│   │   └── tfidf_ranker.cpp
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

22 test cases (70+ individual assertions) covering:

- Tokenizer edge cases: empty input, punctuation-only input, all-stopword input, numeric tokens, stemming rules and their exceptions.
- Parser edge cases: unsupported extensions, duplicate-term frequency counting, empty files, malformed/binary byte content, missing directories.
- Index correctness: duplicate document-id handling, missing-term/out-of-range lookups, average document length.
- Query engine: empty/unknown-term queries, `top_k` boundary conditions, case-insensitive boolean operators, quoted terms.
- Ranking: BM25 vs. TF-IDF agreement on an obvious match, BM25 term-frequency saturation.
- **Regression test that the heap-based top-k selection matches a full sort exactly**, across multiple `k` values on a 500-item randomized dataset.
- **Concurrency determinism**: building the same corpus with 1 thread vs. 8 threads produces identical document counts, vocabulary size, posting counts, and posting order.
- Persistence: normal roundtrip, empty-index roundtrip, and rejection of a corrupt/foreign index file.

## Recruiter Notes

This project demonstrates practical software engineering skills across:

- Data structures: hash maps, postings lists, bounded min-heaps, metadata tables.
- Algorithms: tokenization, boolean retrieval, BM25/TF-IDF ranking, heap-based top-k selection, complexity analysis and measured optimization.
- Systems programming: filesystem traversal, binary serialization, CLI design.
- Concurrent programming: thread pool based document processing with deterministic merge order, concurrent read-only query execution.
- Performance engineering: benchmarking methodology (percentile latency, not just averages), algorithmic complexity reduction with a before/after measurement to back it up.
- Software architecture: modular boundaries, testable components, documented complexity and design decisions.
- Testing discipline: edge cases, regression tests, and concurrency correctness tests, not just happy-path coverage.

## Resume Bullets

<!-- RESUME_BULLETS -->
