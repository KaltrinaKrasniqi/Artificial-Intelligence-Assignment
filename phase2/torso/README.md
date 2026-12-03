# Torso Decompositions with Metaheuristics

The program searches for vertex-elimination orderings of an undirected graph. Eliminating a vertex connects its remaining neighbors into a clique. A decision vector contains a complete permutation followed by a cut `t`. The last `n-t` vertices form the torso. We seek a large torso with a small maximum outgoing degree, so the two minimized objectives are `(width, t)`.

## Official instances and scoring

The files in `data/` are the three original [ESA SpOC3 instances](https://github.com/esa/SpOC3/tree/main/Challenge%201%20Torso%20Decompositions), not generated examples. Their download URLs and SHA-256 hashes are in `data/SOURCES.txt`. Kaggle is an optional execution platform; it is not the source of these graphs. All searches here run locally in C++.

| Instance | Official problem ID | Vertices | Edges |
| --- | --- | ---: | ---: |
| Easy | small-graph | 1,357 | 2,280 |
| Medium | medium-graph | 1,399 | 13,799 |
| Hard | large-graph | 2,426 | 253,895 |

The [official evaluator](https://api.optimize.esa.int/media/problems/spoc-3-torso-decompositions-small-graph-1711380312223.py) scores a submission as negative hypervolume with reference `(n,n)`: a more negative score is better. If any elimination degree in the **whole permutation** exceeds 500, the vector receives width 501, even if this happens before the cut. The C++ evaluator follows both rules. A score's magnitude alone does not establish validity.

Each output JSON contains at most **20 decision vectors for one problem**. Every vector is checked for permutation validity, cut bounds and matching problem size. The archive keeps nondominated points from all evaluated orderings, including rejected proposals. An exact dynamic program chooses the subset of at most 20 archived points with maximum hypervolume. This selection is optimal within the archive; the search has no global optimality guarantee.

## Search algorithms

All methods start from a minimum-degree elimination ordering. The randomized constructor changes tie priorities and provides additional starts.

| Method | Search behavior |
| --- | --- |
| `greedy` | Repeated randomized minimum-degree constructions; useful as a baseline. |
| `hill` | Accepts non-worsening moves. Adapts the frequency of adjacent swaps, arbitrary swaps, bottleneck swaps and bottleneck insertions; restarts after stagnation. |
| `anneal` | Uses the same neighborhoods with Metropolis acceptance. Estimates temperature from observed losses and uses cooling cycles to escape local optima. |
| `evolution` | Maintains up to 16 distinct orderings, selects parents by tournament, applies order crossover and swap mutation, and replaces weaker individuals with occasional immigrants. |
| `neuro` | Evolves a small 40-weight neural ordering policy using mirrored Gaussian mutations and elitist selection. A message-passing layer combines vertex features with their neighbors' mean features; sorting its residual scores produces a permutation. No gradients or external ML libraries are needed. |
| `portfolio` | Cycles through hill climbing, annealing, evolution and neuroevolution in 30-second phases, sharing the archive and population. |

Neural features are the starting ordering's rank, normalized degree, mean neighbor degree and core number. Neighbor aggregates use the original graph. This is a compact single-layer policy, not a pretrained model.

For search, an ordering is ranked by the hypervolume of its full cut profile. Infeasible orderings receive a separate surrogate penalty to guide moves toward the width limit. Final archived points and reported scores always use the official evaluator rules and 20-vector limit. Thus search quality and submitted score are distinct quantities.

Evaluation uses 64-bit bitsets and elimination-tree propagation instead of explicitly filling every neighbor pair for every trial. One ordering yields widths for all cuts through suffix maxima.

## Build and run

From the repository root, with C++17, CMake, Ninja and GCC/Clang:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target torso torso_checks
.\build\bin\torso_checks.exe
.\build\bin\torso.exe search phase2/torso/data/easy.gr anneal 60 42 phase2/torso/results/trial.json
.\build\bin\torso.exe validate phase2/torso/data/easy.gr phase2/torso/results/easy.json
```

The search arguments are graph, method, seconds, seed and output JSON. Optional `--evaluations N` also limits evaluated orderings. For equal-time comparisons, run each method separately with the same budget and several seeds. Runs with a time budget need not produce identical results on different machines.

```powershell
.\build\bin\torso.exe search phase2/torso/data/hard.gr portfolio 120 42 phase2/torso/results/trial-hard.json --resume phase2/torso/results/hard.json
.\build\bin\torso.exe merge phase2/torso/data/hard.gr phase2/torso/results/merged-hard.json phase2/torso/results/hard.json phase2/torso/results/trial-hard.json
```

`--resume` revalidates earlier vectors, restores their archive and starts from the best available ordering. It is a warm restart, not a restoration of the random generator or optimizer state. Checkpoints are written at the start, approximately every 30 seconds and at completion; progress goes to `<output>.progress.csv`. Replaced files have a `.previous` backup on Windows. The time limit is checked between evaluations, so completion can slightly exceed it.

`torso suite data_directory output_directory seconds_per_graph [seed]` runs the three official graphs concurrently using `portfolio`, resuming existing outputs. This uses three workers. Results are saved locally; nothing is uploaded automatically.

## Results and verification

| Instance | Initial score | Current merged score | Decision vectors |
| --- | ---: | ---: | ---: |
| Easy | -1,815,856 | -1,816,276 | 20 |
| Medium | -1,612,072 | -1,622,108 | 20 |
| Hard | -4,793,652 | -5,299,264 | 20 |

These are short-run results, not a multi-hour benchmark. The current archive combines earlier 1–5-second pilot runs with four 15-second runs per graph of the final algorithms. `results/short_runs.csv` records the latter standalone scores, seeds and budgets. Merging can outperform any individual run because different orderings contribute complementary trade-offs. The table does not prove that one algorithm is consistently best.

The 1,015 native C++ checks cover comparison with literal clique elimination on random and word-boundary graphs, the whole-permutation 501 penalty, hypervolume against grid area, subset selection against exhaustive enumeration, all search methods, resume, and submission validation.

The saved final JSON files were also evaluated independently using the unmodified ESA evaluator class instantiated on each official graph and its original `combine_scores` function. All 60 objective pairs and all three scores matched exactly. `results/official_validation.json` records the scores, submission hashes, reference-code hash and runtime versions. This external audit used the official Python dependencies in an isolated WSL environment; building and running this C++ project requires none of them. New results require a fresh audit before claiming independent verification. Long runs remain deferred.

## Files

| File | Responsibility |
| --- | --- |
| `torso.hpp` | Shared graph, solution and search interfaces |
| `graph.cpp` | Edge-list parsing, construction and width evaluation |
| `search.cpp` | Metaheuristics and Pareto archive |
| `score.cpp` | Hypervolume, 20-point selection and submission JSON |
| `main.cpp` | Search, validation, merging and concurrent suite commands |
| `checks.cpp` | Independent native correctness checks |

Input is an undirected edge list with consecutive vertex IDs from zero; repeated edges are merged. Disconnected graphs, self-loops and malformed entries are rejected. Export commands identify official problem IDs by vertex count and are intended for the supplied ESA graphs. `example.txt` is only a tiny parsing example; it is not an official benchmark or submission instance.
