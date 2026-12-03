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

Search begins with up to 16 constructions within 8% of the time budget: minimum degree and a minimum-fill variant that checks up to eight low-degree candidates before eliminating a vertex. Randomized tie priorities diversify the starts. This is a restricted minimum-fill heuristic, not an exhaustive minimum-fill scan.

| Method | Search behavior |
| --- | --- |
| `greedy` | Repeated minimum-degree and restricted minimum-fill constructions; useful as a baseline. |
| `hill` | Accepts non-worsening moves. Adapts the frequency of adjacent swaps, arbitrary swaps, bottleneck swaps and bottleneck insertions; restarts after stagnation. |
| `anneal` | Uses Metropolis acceptance and calibrated cooling. Alternates full-profile search with focused blocks that maximize torso size for a selected width limit, starting from an archived witness. |
| `evolution` | Maintains up to 16 distinct orderings, selects parents by tournament, applies order crossover and swap mutation, and replaces weaker individuals with occasional immigrants. |
| `neuro` | Evolves a 194-weight policy with two message-passing layers. Each generation evaluates eight paired Gaussian directions and updates its center using centered ranks, including tied ranks. Uses the first 55% of the budget for neural search, then starts annealing from a useful neural candidate. |
| `portfolio` | Cycles through neuroevolution, annealing, evolution and hill climbing, sharing the archive. A cycle lasts at most 120 seconds, divided into four equal phases; shorter budgets shrink the cycle. |

Neural features are log degree, core number, mean neighbor log degree, starting rank, clustering coefficient, the fraction of neighbors occurring later in the starting ordering, and BFS distances from two far-apart landmarks. The landmark features describe global position that local degree features miss. Features are standardized. Two six-unit layers pass information along the original graph's edges. A residual rank and direct feature term preserve a useful starting structure. The policy and evolution strategy are implemented in C++ without gradients or external ML libraries, inspired by [rank-based evolution strategies](https://arxiv.org/abs/1703.03864).

Local full-profile search ranks an ordering by the hypervolume of all its cuts. Focused annealing instead prioritizes the earliest cut meeting a selected width limit, using full-profile quality to break ties. Infeasible permutations receive a separate search penalty.

Neural search rewards the additional area an ordering contributes to the shared Pareto archive, with a small full-profile tie-breaker. The archive used for this comparison is frozen for all 16 members of a generation, so later members are not penalized for discoveries by earlier members. This encourages complementary trade-offs instead of repeatedly optimizing the same ordering. Final scores always apply the official whole-permutation penalty and exact 20-vector selection. Search fitness is therefore distinct from submitted score.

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

The saved solutions for the easy, medium and hard instances are available in `results/`. Each file contains a set of trade-offs between torso size and width. Merging results from different searches can improve the final front because different orderings contribute complementary solutions.

Native C++ checks compare the fast evaluator with literal clique elimination and verify hypervolume, bounded subset selection, search methods, resume behavior and submission validity.

The saved submissions were also checked independently with the original ESA evaluator. Their objective values and combined scores matched the C++ implementation. The verification record is stored in `results/official_validation.json`. Newly generated submissions should be revalidated. These checks establish correctness of evaluation, not global optimality.

## Files

| File | Responsibility |
| --- | --- |
| `torso.hpp` | Shared graph, solution and search interfaces |
| `graph.cpp` | Edge-list parsing, construction and width evaluation |
| `search.cpp` | Metaheuristics, focused search and Pareto archive |
| `neural.hpp`, `neural.cpp` | Neural ordering policy and rank-based evolution strategy |
| `score.cpp` | Hypervolume, 20-point selection and submission JSON |
| `main.cpp` | Search, validation, merging and concurrent suite commands |
| `checks.cpp` | Independent native correctness checks |

Input is an undirected edge list with consecutive vertex IDs from zero; repeated edges are merged. Disconnected graphs, self-loops and malformed entries are rejected. Export commands identify official problem IDs by vertex count and are intended for the supplied ESA graphs.
