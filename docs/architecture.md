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
  Query --> Ranker["TF-IDF Ranker"]
  Ranker --> Index
  Storage <--> Index
```

## Components

- `DocumentParser` recursively discovers `.txt`, `.md`, `.csv`, and `.log` files, reads bytes, extracts metadata, and produces per-document term frequencies.
- `Tokenizer` lowercases, removes punctuation, removes stop words, and applies lightweight optional stemming.
- `ThreadPool` executes independent parse jobs concurrently. Parsed documents are merged into the index after parsing, keeping index construction deterministic and simple.
- `InvertedIndex` maps `term -> vector<Posting{document_id, term_frequency}>` and stores document metadata by id.
- `QueryEngine` parses single-term, multi-term, `AND`, and `OR` queries, computes candidate document sets, and delegates scoring.
- `TfidfRanker` ranks candidate documents with normalized TF-IDF.
- `IndexStorage` persists the document table and postings lists into a compact binary file.

## Complexity

- Indexing: `O(total_tokens)` tokenization plus `O(unique_terms_per_document)` postings insertion.
- Term lookup: expected `O(1)` for the hash table lookup, followed by `O(document_frequency(term))` postings traversal.
- Boolean query: `O(sum(document_frequency(query_term)))`.
- Ranking: `O(sum(postings_for_query_terms))` for scoring candidates, plus `O(r log r)` to sort `r` scored results.
- Storage load/save: `O(number_of_documents + number_of_postings)`.

## Design Decisions

- The index uses `std::unordered_map<std::string, std::vector<Posting>>` because term lookups dominate query execution.
- The builder processes files in parallel but merges parsed results centrally. This avoids high-contention concurrent writes to the inverted index while still parallelizing the expensive I/O and tokenization work.
- The CLI saves a default `.search_engine_index.bin` after `build`, making separate `search`, `stats`, and `save` commands practical in normal shell usage.
- Stemming is deliberately lightweight and dependency-free so the project builds cleanly in constrained interview/recruiter environments.
