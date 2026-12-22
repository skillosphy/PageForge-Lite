# PageForge Lite

A database buffer pool and index simulator written in C++.

## Authors

Mohammad Hassaan (2024302) , Muhammad Zaid (2024491) and Hamza Khan (2024208)

## Description

PageForge Lite simulates how a database decides which pages to keep in memory. It replays page-access traces through a fixed-size buffer pool and compares four page-replacement policies by hits, misses, evictions and dirty write-backs.

It also includes two page-based indexes, an extendible hash and a B+tree. Each bucket or node occupies one page, and every page an index touches goes through the same buffer pool, so policies can be compared on index workloads as well as raw traces.

Only page residency is simulated: there is no disk I/O, record storage or timing.

## Features

| Component | Details |
|---|---|
| **Replacement policies** | LRU, Clock, LRU-2 and ARC, interchangeable through a common `Policy` interface |
| **Extendible hash** | Insert, get and delete, with bucket splitting and directory doubling |
| **B+tree** | Insert, get, lazy delete and range scans over linked leaves |

## Getting Started

Requires CMake 3.16+ and a C++17 compiler. GoogleTest is downloaded automatically if it is not installed.

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure   # --test-dir needs CMake 3.20+
```

AddressSanitizer is enabled by default for GCC and Clang on Unix; disable it with `-DENABLE_ASAN=OFF`.

## Usage

### Buffer pool simulator

```bash
./build/sim <trace_file> <frames> <lru|clock|lru2|arc>
```

```console
$ ./build/sim "Project Guide/Project 15%_2/traces/tiny.trace" 3 arc
arc,3,6,18,15,4,0.2500
```

Output: `policy,frames,hits,misses,evictions,writebacks,hit_ratio`

### Index simulator

```bash
./build/index_sim <ops_file> <hash|btree> <frames> <policy> [--dump]
```

This prints a line describing the index structure, followed by the buffer pool line above. `--dump` first prints every page access.

- Hash: `hash,global_depth,buckets,splits,doublings,gets_found,accesses`
- B+tree: `btree,height,nodes,leaf_splits,internal_splits,gets_found,range_keys,accesses`

### Input formats

Lines starting with `#` are comments.

| File | Line format |
|---|---|
| Trace (`.trace`) | `<page_id> <R\|W>` |
| Operations (`.ops`) | `I <key>` insert, `G <key>` get, `D <key>` delete, `S <lo> <hi>` range scan (B+tree only) |

## Results

Hit ratios with 128 frames (best in bold):

| Workload | LRU | Clock | LRU-2 | ARC |
|---|---|---|---|---|
| `zipf_reads` | 0.7232 | 0.7130 | **0.7606** | 0.7410 |
| `scan_pollution` | 0.3400 | 0.3400 | **0.3880** | **0.3880** |
| `mixed` | 0.4500 | 0.4353 | **0.5222** | 0.5040 |
| `idx_point` (hash) | 0.7618 | 0.7595 | 0.7042 | **0.7721** |
| `idx_point` (B+tree) | 0.7420 | 0.7319 | 0.5360 | **0.7758** |
| `idx_range` (B+tree) | 0.6843 | 0.6726 | 0.5273 | **0.7291** |

LRU-2 leads on skewed page traces but falls behind on index workloads. ARC is best or close to best throughout, making it the strongest general-purpose choice.

## Project Structure

```text
include/         Public headers
src/             Policies, buffer pool, indexes, file readers and the two programs
tests/           GoogleTest suites, one per project part
Project Guide/   Project brief, sample traces and expected outputs
```



Developed for the Advanced DBMS course at the GIK Institute of Engineering Sciences and Technology.
