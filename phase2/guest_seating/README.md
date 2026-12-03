# Guest Seating: SAT Formula in C++

## Problem and goal

There are 100 guests, 10 tables, and 10 chairs per table. Some pairs must sit together, others must sit apart. At each table, the difference between the numbers of F and M guests must be at most three.

**Assignment requirement: define a SAT formula for this problem.** The implementation constructs that formula and exports it as DIMACS CNF. The application and tests are C++17 and require no scripting runtime or third-party libraries. An external SAT solver may consume the exported formula; implementing a general-purpose SAT solver is not part of this assignment.

## Build and run

Run from the `PROJEKT_AI` repository root with a C++17 compiler, CMake, and Ninja:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target guest_seating guest_seating_checks
.\build\bin\guest_seating.exe phase2/guest_seating/example.json build/seating.cnf
.\build\bin\guest_seating_checks.exe
```

Alternatively, from `phase2/guest_seating`:

```powershell
g++ -std=c++17 -O2 -Wall -Wextra -pedantic main.cpp instance.cpp model.cpp -o guest_seating.exe
.\guest_seating.exe example.json seating.cnf
g++ -std=c++17 -O2 -Wall -Wextra -pedantic checks.cpp instance.cpp model.cpp -o guest_seating_checks.exe
.\guest_seating_checks.exe
```

The main program reports the formula's variable and clause counts. Successful export does not mean the formula is satisfiable. A DIMACS-compatible SAT solver can determine SAT/UNSAT separately.

## Input and structure

The JSON input has exactly three fields:

- `categories`: 100 characters, each F or M, in guest-ID order.
- `together`: pairs of guests required to share a table.
- `apart`: pairs required to use different tables.

Guest IDs are integers 1 through 100; IDs do not encode gender. Pair lists may be empty. Duplicate/reversed pairs are normalized. Contradictory relationships are logical UNSAT cases, rather than malformed input. Invalid IDs, invalid categories, duplicate/unknown fields, and malformed structure are rejected. The parser handles this small schema, not arbitrary JSON.

| File | Responsibility |
| --- | --- |
| `guest_seating.hpp` | Instance and formula types, declarations |
| `instance.cpp` | Input parsing and validation |
| `model.cpp` | SAT encoding, counters, and optional optimizations |
| `main.cpp` | CLI and DIMACS export |
| `checks.cpp` | Native C++ correctness checks |
| `example.json` | Small, fixed example of the input schema |

## 1. Variables and complete formula

Let G = {1,...,100}, T = {1,...,10}; F and M partition G by gender. Let A be the apart pairs and B the together pairs.

```text
x(g,t) = true if and only if guest g sits at table t
id(g,t) = (g - 1) * 10 + t

Phi = C1 AND C2 AND C3 AND C4 AND C5
```

There are 1,000 primary variables. Counter and symmetry variables are auxiliary; they do not represent additional guests or seats.

### C1: each guest sits at exactly one table

For every g, include an at-least-one clause:

```text
x(g,1) OR x(g,2) OR ... OR x(g,10)
```

For every g and every t < u, include:

```text
NOT x(g,t) OR NOT x(g,u)
```

The first clause requires a table. The pairwise clauses prevent choosing two tables.

### C2: table capacity

For every table t:

```text
sum over g in G of x(g,t) <= 10
```

Since C1 seats all 100 guests and the ten tables have total capacity 100, every table necessarily has exactly ten guests. A separate lower-bound encoding is redundant.

### C3: guests who must sit apart

For every (a,b) in A and every t:

```text
NOT x(a,t) OR NOT x(b,t)
```

Both guests cannot occupy the same table.

### C4: guests who must sit together

For every (a,b) in B and every t:

```text
(NOT x(a,t) OR x(b,t)) AND (NOT x(b,t) OR x(a,t))
```

This encodes `x(a,t) <=> x(b,t)`. Transitivity follows automatically: if a sits with b and b with c, all three must share a table.

### C5: gender balance at each table

The condition is interpreted per table:

```text
F_t + M_t = 10
abs(F_t - M_t) <= 3
```

Only splits 4/6, 5/5, and 6/4 are allowed. A split 3/7 or 7/3 has difference four. With an even total, the difference cannot equal three.

Consequently, for every t we encode:

```text
sum over g in F of x(g,t) <= 6
sum over g in M of x(g,t) <= 6
```

Because tables are full, these also imply at least four guests of each gender. A global count alone would not enforce balance at individual tables.

## 2. Converting cardinality bounds to CNF

C2 and C5 use `Formula::at_most(inputs, K)`. It implements a compact sequential counter, using O(n*K) clauses and auxiliary variables rather than enumerating every forbidden subset.

For inputs y1,...,yn, thresholds s(i,j) propagate when at least j among the first i inputs are true:

```text
NOT s(i-1,j) OR s(i,j)
NOT yi OR NOT s(i-1,j-1) OR s(i,j)
NOT yi OR NOT s(i-1,K)
```

The last clause forbids overflow. Boundary thresholds use conceptual constants `s(i,0) = true` and `s(i,j) = false` when j > i. Only reachable thresholds are allocated, and the last input needs no new counter row. Trivial bounds are handled directly.

The encoding uses only the implications needed for an upper bound. Auxiliary variables are not decoded as exact counts. Their required property is that a satisfying extension exists exactly when the input sum is at most K.

## 3. Optional optimizations

**Table precedence:** tables are interchangeable. We order them by their smallest guest ID, requiring each occupant of table t > 1 to have an earlier guest at table t-1:

```text
x(g,t) => OR over h < g of x(h,t-1)
```

Prefix-OR variables avoid repeating long disjunctions. Their equivalence is encoded with three clauses. Every valid seating can be relabelled into this order, so satisfiability is preserved. The default formula retains canonical table labels, rather than every equivalent labelling. This is valid because the assignment has no table-specific restrictions.

**Contradiction checks:** a disjoint-set structure identifies together components. It detects a component larger than ten, a component containing more than six guests of either gender, or an apart pair inside a together component. Gender totals outside 40 through 60 are also impossible.

When such a necessary condition fails, the encoder retains C1-C5 and adds an empty clause with an explanatory comment. This is a sound UNSAT certificate for that counting/relationship contradiction, not a heuristic guess. Passing the prechecks does not establish SAT.

Both optimizations can be disabled:

```powershell
.\build\bin\guest_seating.exe phase2/guest_seating/example.json build/raw.cnf --no-symmetry --no-precheck
```

## 4. Why the formula solves the assignment

Every valid seating satisfies C1-C5 and admits auxiliary counter values satisfying the encoding. Conversely, any model of C1-C5 assigns every guest once, fills the tables, respects every pair, and enforces the gender difference. Thus, after existentially quantifying auxiliaries, the base CNF represents exactly the valid seatings.

Precedence preserves at least one relabelled representative of every valid seating. Prechecks add a contradiction only when the original requirements are impossible. The optimized and base formulas therefore agree on whether a seating exists.

A SAT model is decoded by taking positive variables with IDs 1 through 1,000. For such an ID v, `guest = (v-1)/10 + 1` and `table = (v-1)%10 + 1`, using integer division. Higher IDs are auxiliaries.

## 5. Tests and results

The native `guest_seating_checks` executable passed **2,428 checks**, including:

- 2,303 exhaustive counter assignments: n = 0,...,7 and bounds -1,...,n+1;
- a known valid seating and 100 modified seatings checked against independent direct constraint evaluation;
- allowed 4/6, 5/5, 6/4 splits and forbidden 3/7, 7/3 splits, with prechecks disabled;
- over-capacity tables, direct/transitive pair contradictions, oversized together components, and gender contradictions;
- accepted canonical labels and rejected noncanonical labels with symmetry enabled;
- malformed input and the DIMACS header.

For four local contradiction cases, unit propagation proves the raw CNF inconsistent after fixing guest 1 to table 1, without using prechecks. This is sound for the unrestricted formula because table names are interchangeable. The impossible global 61F case is checked through its counting precheck; the tests do not claim a general raw SAT search for this case.

The test helper performs unit propagation and clause evaluation. It is not a general SAT solver. Full seating tests fix the primary variables and check the counter/symmetry extension; exhaustive small-counter tests cover every primary assignment for those counters. This provides concrete validation without adding a scripting-language dependency.

Formula size for the included `example.json`:

| Version | Variables | Clauses |
| --- | ---: | ---: |
| Previous encoder | 14,740 | 58,000 |
| Current base, symmetry disabled | 16,030 | 36,310 |
| Current default, full table precedence | 16,921 | 39,883 |

The default has about 31% fewer clauses than the previous encoder while adding canonical table ordering. Formula size alone does not prove faster SAT solving, and no universal runtime advantage is claimed.

The assignment's required SAT formula is fully defined above and implemented in C++. Solving arbitrary exported formulas is delegated to an external SAT solver; that optional step does not change the formulation requirement.
