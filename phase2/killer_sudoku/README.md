# Killer Sudoku with Constraint Programming

Solve a 9 x 9 Killer Sudoku using a native C++17 finite-domain CSP solver. The [rules](https://sudoku.com/killer) require digits 1-9 without repetition in any row, column, 3 x 3 box, or cage; each cage must also reach its target sum.

## Build and run

From the `PROJEKT_AI` repository root, with a C++17 compiler, CMake, and Ninja:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target killer_sudoku killer_sudoku_checks
.\build\bin\killer_sudoku.exe phase2/killer_sudoku/example.txt
.\build\bin\killer_sudoku.exe phase2/killer_sudoku/example.txt --unique
.\build\bin\killer_sudoku_checks.exe
```

No external solver, scripting runtime, or third-party library is required.

## Input and files

Each line is a cage sum followed by one-based `row,column` cells. For example, `4 1,1 1,2` requires two different digits summing to four. A one-cell cage fixes a digit. Text after `#` is a comment.

Cages must cover all 81 cells exactly once, contain 1-9 cells, have feasible distinct-digit sums, and total 405. Malformed partitions are rejected before search. Cage connectivity is not checked. The included example is a local input, not a claimed download of a live sudoku.com puzzle.

| File | Responsibility |
| --- | --- |
| `killer_sudoku.hpp` | Shared types, options, and solver declarations |
| `instance.cpp` | Reading and validating cages |
| `solver.cpp` | Constraint propagation and backtracking |
| `validator.cpp` | Independent completed-grid checks |
| `main.cpp` | CLI, results, and statistics |
| `checks.cpp` | Native correctness tests with no stored instance collection |

## CSP model

- **Variables:** 81 cells X(r,c).
- **Domains:** digits 1-9, represented by nine-bit masks.
- **Row/column/box constraints:** 27 AllDifferent constraints.
- **Cage constraints:** distinct digits with exactly the given sum.

A nine-cell AllDifferent constraint over 1-9 is equivalent to a distinct-digit sum of 45. The same exact-support propagator can therefore handle both Sudoku units and cages.

## Solving process

1. Start with all nine digits in every domain and enqueue every constraint.
2. Compute supported digits: a value remains only if a complete local assignment uses it, respects the current domains, has no repeated digit, and reaches the target sum.
3. When a domain shrinks, enqueue only other constraints containing that cell. Continue to a fixed point; an empty support rejects the branch.
4. If unresolved, MRV chooses the cell with the fewest candidates, breaking ties by cell index. Try its digits in ascending order and propagate each branch.
5. Validate a completed grid independently against the original Sudoku and cage rules.

Support computation uses memoization over the used-digit mask: at most 512 states per constraint. The number of used digits determines the next position in a fixed, locally domain-sorted cell order. A second traversal collects values on feasible transitions. This avoids enumerating all cage permutations. Every propagated constraint receives exact local support filtering (generalized arc consistency); this does not mean the entire puzzle is solved without search.

Compared with the previous version, the solver replaces repeated full-board sweeps with a watcher queue and replaces cage enumeration with digit-set DP. It also filters complete row/column/box constraints rather than only removing assigned digits from peers. The design is specific to this C++ project, without a generic framework or generated-instance directory.

## Results and tests

| Included example | Previous version | Current version |
| --- | ---: | ---: |
| First-solution search nodes | 11 | 6 |
| Rejected search states | 2 | 0 |
| Completed-grid validation | PASS | PASS |

`--unique` finds two distinct solutions in 9 nodes, so **the included example has multiple solutions**. It is useful for testing the solver but is not presented as a uniquely solvable published puzzle. Node counts demonstrate this example only, not universal runtime superiority.

**637 C++ checks passed**, including 600 comparisons of cage support against independent brute-force enumeration, Hall-set/hidden-single propagation, a known unique grid, a structurally valid UNSAT puzzle, a multiple-solution puzzle, 12 generated cage partitions, invalid input, independent validation, and search cutoffs. Inputs are built in memory; no extra benchmark folders are kept.

## Uniqueness and search limits

By default, search stops after the first solution and prints `Uniqueness: NOT CHECKED`. With `--unique`, it searches for a second: two prove `MULTIPLE`; one with exhausted search proves `UNIQUE`. A resource cutoff cannot prove uniqueness or UNSAT. A valid grid found before a cutoff may still be printed, with `Status: LIMIT` and unknown uniqueness.

Defaults are 100,000 search nodes and 5,000 ms. They can be changed:

```powershell
.\build\bin\killer_sudoku.exe phase2/killer_sudoku/example.txt --unique --max-nodes 200000 --time-ms 10000
```

Time checks are cooperative between propagation steps. `Nodes` includes the root and rejected states; `Backtracks` counts propagation failures, not every return from recursion. `Propagations` counts constraint evaluations. Solve time excludes file parsing and final validation/printing. `UNSAT` is reported only after a complete unsuccessful search.
