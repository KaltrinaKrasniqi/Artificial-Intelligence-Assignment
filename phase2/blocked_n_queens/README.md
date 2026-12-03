# Blocked N-Queens with A*

Place N queens on an N x N board without sharing a row, column, or diagonal. Blocked squares cannot hold queens; they do not interrupt attacks. The problem follows the [assignment definition](https://dtai.cs.kuleuven.be/events/ASP-competition/Benchmarks/BlockedQueens.shtml).

## Build and run

From the `PROJEKT_AI` repository root:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target blocked_n_queens
.\build\bin\blocked_n_queens.exe --preset easy h1
.\build\bin\blocked_n_queens.exe --preset medium h2
.\build\bin\blocked_n_queens.exe --preset hard ha
```

A C++17 compiler, CMake, and Ninja are needed for this build configuration. Without arguments, the program uses `easy` and `ha`.

```powershell
.\build\bin\blocked_n_queens.exe --interactive ha
.\build\bin\blocked_n_queens.exe phase2/blocked_n_queens/example.lp h3
.\build\bin\blocked_n_queens.exe --help
```

Interactive mode asks for N and one-based blocked-square coordinates. Optional file input uses `num(1). ... num(N).` and `block(row,column).` facts. Solutions use `queen(row,column).` facts.

## Files and built-in boards

| File | Responsibility |
| --- | --- |
| `blocked_n_queens.hpp` | Shared types, limits, and declarations |
| `instance.cpp` | Input validation, file/terminal input, and the three fixed boards |
| `solver.cpp` | A*, MRV, forward checking, and heuristic checks |
| `main.cpp` | Command-line options and printed results |
| `example.lp` | Small example of the assignment's input format |

The presets are stored directly in `instance.cpp`: `.` means a free square and `#` a blocked square. Each string is one row. They are input boards, not stored solutions. `easy` is 28 x 28; `medium` and `hard` are different 40 x 40 boards. Their names describe measured search effort in this implementation, not a universal difficulty scale. No separate instance collection or experiment script is needed to run them.

## Search formulation

A state stores the assigned queen column for every row and the legal columns remaining in every unassigned row. Each action places one queen and costs 1. A goal assigns all N rows.

MRV chooses the unassigned row with the smallest domain, breaking ties by row number. Forward checking removes each newly placed queen's column and diagonal attacks from the other domains. Candidate domains are vectors and are updated incrementally.

A* selects states by `f = g + h`, then prefers larger g and earlier insertion. MRV chooses a row inside a state; it does not replace A*. With `R = N - g`, every retained state has `f = N`; the heuristics differ in detecting dead ends, not in their finite priority values.

## Three heuristics

| Option | Necessary conditions checked |
| --- | --- |
| H1 (`h1`) | Every unassigned row has at least one legal square. |
| H2 (`h2`) | H1 plus a matching assigning different columns to all unassigned rows. |
| H3 (`h3`) | H2 plus separate matchings for different sum-diagonals and difference-diagonals. |

A passing state receives `h = R`. A failed check means infinity, implemented by pruning the state. Separate successful matchings need not describe the same placement, so passing H3 does not guarantee a completion.

## Results

The presets were selected after measuring their search effort. Each board was run three times with every variant, using a 200,000-expansion budget, 100,000 frontier nodes, and 5,000 ms. No external input collection is needed: all three boards are stored in code.

| Variant | Easy: expanded | Medium: expanded | Hard: expanded |
| --- | ---: | ---: | ---: |
| H1 | 24,217 | 119,795 | LIMIT at 200,000 |
| H2 | 7,032 | 29,654 | 106,882 |
| H3 | 6,539 | 27,962 | 100,965 |
| HA | 7,055 | 29,673 | 107,126 |

Median search times in milliseconds over three runs:

| Variant | Easy | Medium | Hard |
| --- | ---: | ---: | ---: |
| H1 | 42.6 | 281.4 | 482.5 (LIMIT) |
| H2 | 38.9 | 229.6 | 773.9 |
| H3 | 62.0 | 354.4 | 1220.7 |
| HA | 37.9 | 225.0 | 767.3 |

H2, H3, and HA solved all three boards; H1 reached the expansion budget on hard. H3 expanded fewer states but its additional matching checks took more time. A limited run is not a solved instance and its runtime is not directly comparable as a time-to-solution. Times depend on the machine and include heuristic evaluation, but exclude input parsing and printing.

The presets are progressively harder for HA despite medium and hard having the same dimensions. Increasing N alone does not establish difficulty. This is a measured three-board demonstration, not a representative benchmark proving one variant always wins.

Correctness was also checked previously on 105 small boards against independent exhaustive enumeration: all four variants passed, for 420 comparisons. Every solution in the new preset measurements was independently checked for blocked squares and row, column, and diagonal conflicts.

## Proposed admissible heuristic: HA

The H1/H2/H3 comparison suggests a compromise: keep the inexpensive empty-domain check, use column matching selectively, and avoid the more expensive diagonal matching. HA is a fourth option, separate from the three compared heuristics.

Let m be the smallest remaining domain and T the total number of remaining candidates. HA always rejects empty domains. It runs the column matching only when `m <= 2` or `T <= 3R`. A failed matching means infinity; otherwise the heuristic returns R. These cutoffs are a simple design choice, not optimally tuned constants.

**Proof of admissibility:** every completable state needs exactly R more unit-cost placements. It cannot have an empty domain, and its completion supplies a matching of rows to distinct columns. Therefore HA never rejects a completable state and returns exactly R for it. A rejected state has no completion. Skipping a check can miss a dead end, but cannot overestimate the remaining cost of a solvable state. H1/H2/H3 are also admissible by the same necessary-condition argument.

The measured results support HA as a compromise between checking overhead and pruning. H2 can still be faster on some boards; no global superiority is claimed.

## Output and limits

- `SOLVED`: a placement was found.
- `UNSAT`: search proved no placement exists.
- `LIMIT`: a budget was reached; satisfiability remains undecided.

Default budgets are 200,000 expansions, 100,000 frontier nodes, and 5,000 ms. Time checks are cooperative. Limits can be changed with `--max-expanded`, `--max-frontier`, and `--time-ms`. `--board-only` prints the chosen board without solving it.

`Generated` includes the initial state and pruned states. `Expanded` excludes goal nodes. `Max frontier` counts queue nodes, not memory bytes. The implementation covers A*, three compared heuristics, and an admissible proposal with its justification; it does not claim globally optimal runtime.
