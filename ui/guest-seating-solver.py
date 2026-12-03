"""Run CaDiCaL on DIMACS and return a JSON result for the local UI."""

import json
import sys

from pysat.formula import CNF
from pysat.solvers import Solver


def solve(filename):
    formula = CNF(from_file=filename)
    with Solver(name="cd195", bootstrap_with=formula.clauses) as solver:
        if not solver.solve():
            return {"status": "UNSAT", "tables": []}
        tables = [[] for _ in range(10)]
        for literal in sorted(solver.get_model()):
            if 1 <= literal <= 1000:
                guest, table = divmod(literal - 1, 10)
                tables[table].append(guest + 1)
        return {"status": "SAT", "tables": tables}


if __name__ == "__main__":
    print(json.dumps(solve(sys.argv[1])))
