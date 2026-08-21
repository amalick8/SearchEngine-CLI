# Architecture

```mermaid
flowchart LR
  CLI["CLI Commands"] --> Builder["IndexBuilder"]
  CLI --> Query["QueryEngine"]
  CLI --> Storage["IndexStorage"]
  Builder --> Parser["DocumentParser"]
  Parser --> Tokenizer["Tokenizer"]
  Builder --> Pool["ThreadPool"]
  Builder --> Index["InvertedIndex"]
  Query --> Bm25["Bm25Ranker (default)"]
  Query --> Tfidf["TfidfRanker"]
  Bm25 --> TopK["selectTopK (bounded heap)"]
  Tfidf --> TopK
  Bm25 --> Index
  Tfidf --> Index
  Storage <--> Index
```

## Components

- `DocumentParser` recursively discovers `.txt`, `.md`, `.csv`, and `.log` files, reads bytes, extracts metadata, and produces per-document term frequencies.
- `Tokenizer` lowercases, removes punctuation, removes stop words, and applies lightweight optional stemming.
- `ThreadPool` executes independent parse jobs concurrently. Parsed documents are merged into the index sequentially in original file order after parsing, which keeps index construction deterministic (same postings order regardless of thread count) while still parallelizing the expensive I/O and tokenization work.
- `InvertedIndex` maps `term -> vector<Posting{document_id, term_frequency}>` and stores document metadata by id.
- `QueryEngine` parses single-term, multi-term, `AND`, and `OR` queries, computes candidate document sets, and delegates scoring to whichever ranker was requested (BM25 by default, TF-IDF optionally).
- `Bm25Ranker` / `TfidfRanker` score candidate documents and hand the scored list to `selectTopK`.
- `selectTopK` is a small header-only utility that keeps a bounded min-heap of size `k` instead of sorting the full candidate list, so retrieving the top `k` results is `O(n log k)` rather than `O(n log n)`.
- `IndexStorage` persists the document table and postings lists into a compact binary file.

## Complexity

- Indexing: `O(total_tokens)` tokenization plus `O(unique_terms_per_document)` postings insertion.
- Term lookup: expected `O(1)` for the hash table lookup, followed by `O(document_frequency(term))` postings traversal.
- Boolean query: `O(sum(document_frequency(query_term)))`.
- Scoring: `O(sum(postings_for_query_terms))` for scoring `n` candidate documents.
- Top-k selection: `O(n log k)` using a bounded min-heap, versus `O(n log n)` for a full sort — the gap matters once `n` (matching documents) is much larger than `k` (results actually requested), which is the common case for broad queries against a large corpus.
- Storage load/save: `O(number_of_documents + number_of_postings)`.

## Ranking

TF-IDF (`TfidfRanker`) is kept for comparison and is selectable with `--rank tfidf`, but BM25 (`Bm25Ranker`) is the default because it fixes TF-IDF's two weakest points for this kind of corpus:

1. **Term-frequency saturation.** Raw TF-IDF rewards repeated terms almost linearly, so a document that stuffs a term 50 times can dominate scoring even if it isn't actually more relevant. BM25's `tf / (tf + k1 * ...)` term flattens that curve.
2. **Document-length normalization.** BM25 explicitly compares each document's length against the corpus average (`avgdl`), so short and long documents are scored on a level footing.

## Design Decisions

- The index uses `std::unordered_map<std::string, std::vector<Posting>>` because term lookups dominate query execution.
- The builder processes files in parallel but merges parsed results centrally, in original file order. This avoids high-contention concurrent writes to the inverted index, keeps postings lists deterministic across thread counts, and still parallelizes the expensive I/O and tokenization work.
- `selectTopK` is a free function rather than a method on either ranker so both rankers (and any future ranker) share the same tested selection logic instead of duplicating a sort-and-resize step.
- The CLI saves a default `.search_engine_index.bin` after `build`, making separate `search`, `stats`, and `save` commands practical in normal shell usage.
- Stemming is deliberately lightweight and dependency-free so the project builds cleanly in constrained interview/recruiter environments.
