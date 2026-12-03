#include "killer_sudoku.hpp"
#include <algorithm>
#include <chrono>
#include <deque>
#include <functional>
#include <numeric>
#include <stdexcept>

namespace {
constexpr int all = 511;

struct MaskInfo {
    std::array<int, 512> count{}, sum{};
    MaskInfo() {
        for (int mask = 1; mask <= all; ++mask) {
            for (int digit = 1; digit <= 9; ++digit) {
                if (mask & (1 << (digit - 1))) {
                    ++count[mask];
                    sum[mask] += digit;
                }
            }
        }
    }
};
const MaskInfo info;
} // namespace

std::vector<int> cage_support(const Cage &cage, const Domains &domains) {
    const int size = static_cast<int>(cage.cells.size());
    if (size < 1 || size > 9) {
        throw std::invalid_argument("Constraint scope must contain 1..9 cells.");
    }
    std::array<bool, 81> seen{};
    for (int cell : cage.cells) {
        if (cell < 0 || cell >= 81 || seen[cell] || domains[cell] < 0 || domains[cell] > all) {
            throw std::invalid_argument("Invalid constraint cell or domain.");
        }
        seen[cell] = true;
    }
    std::vector<int> order(size), support(size, 0);
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        return info.count[domains[cage.cells[a]]] < info.count[domains[cage.cells[b]]];
    });
    std::array<int, 512> memo;
    memo.fill(-1);
    const std::function<bool(int)> feasible = [&](int used) {
        int &answer = memo[used];
        if (answer != -1) {
            return answer != 0;
        }
        const int depth = info.count[used];
        if (depth == size) {
            answer = info.sum[used] == cage.sum;
            return answer != 0;
        }
        if (info.sum[used] >= cage.sum) {
            answer = 0;
            return false;
        }
        const int available = domains[cage.cells[order[depth]]] & (all ^ used);
        for (int digit = 1; digit <= 9; ++digit) {
            const int bit = 1 << (digit - 1);
            if ((available & bit) && feasible(used | bit)) {
                answer = 1;
                return true;
            }
        }
        answer = 0;
        return false;
    };
    if (!feasible(0)) {
        return support;
    }
    std::array<bool, 512> visited{};
    const std::function<void(int)> collect = [&](int used) {
        const int depth = info.count[used];
        if (depth == size || visited[used]) {
            return;
        }
        visited[used] = true;
        const int available = domains[cage.cells[order[depth]]] & (all ^ used);
        for (int digit = 1; digit <= 9; ++digit) {
            const int bit = 1 << (digit - 1);
            if ((available & bit) && feasible(used | bit)) {
                support[order[depth]] |= bit;
                collect(used | bit);
            }
        }
    };
    collect(0);
    return support;
}

namespace {
struct Search {
    std::vector<Cage> constraints;
    std::array<std::vector<int>, 81> watchers;
    SearchOptions options;
    Result result;
    std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();
    bool resource_limit = false;
    bool solution_limit = false;

    explicit Search(const std::vector<Cage> &cages, SearchOptions settings) : options(settings) {
        for (int unit = 0; unit < 9; ++unit) {
            Cage row{45, {}}, column{45, {}}, box{45, {}};
            for (int i = 0; i < 9; ++i) {
                row.cells.push_back(unit * 9 + i);
                column.cells.push_back(i * 9 + unit);
                box.cells.push_back((unit / 3 * 3 + i / 3) * 9 + unit % 3 * 3 + i % 3);
            }
            constraints.push_back(std::move(row));
            constraints.push_back(std::move(column));
            constraints.push_back(std::move(box));
        }
        constraints.insert(constraints.end(), cages.begin(), cages.end());
        for (int index = 0; index < static_cast<int>(constraints.size()); ++index) {
            for (int cell : constraints[index].cells) {
                watchers[cell].push_back(index);
            }
        }
    }

    bool expired() {
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                                 std::chrono::steady_clock::now() - started)
                                 .count();
        if (static_cast<std::uint64_t>(elapsed) >= options.milliseconds) {
            resource_limit = true;
        }
        return resource_limit;
    }

    bool propagate(Domains &domains, int changed_cell) {
        std::deque<int> pending;
        std::vector<bool> queued(constraints.size());
        const auto enqueue = [&](int index) {
            if (!queued[index]) {
                queued[index] = true;
                pending.push_back(index);
            }
        };
        if (changed_cell == -1) {
            for (int i = 0; i < static_cast<int>(constraints.size()); ++i) {
                enqueue(i);
            }
        } else {
            for (int index : watchers[changed_cell]) {
                enqueue(index);
            }
        }
        while (!pending.empty()) {
            if (expired()) {
                return false;
            }
            const int index = pending.front();
            pending.pop_front();
            queued[index] = false;
            ++result.propagations;
            const auto &constraint = constraints[index];
            const auto support = cage_support(constraint, domains);
            for (int i = 0; i < static_cast<int>(support.size()); ++i) {
                const int cell = constraint.cells[i];
                if (!support[i]) {
                    return false;
                }
                if (domains[cell] != support[i]) {
                    domains[cell] = support[i];
                    for (int neighbor : watchers[cell]) {
                        if (neighbor != index) {
                            enqueue(neighbor);
                        }
                    }
                }
            }
        }
        return true;
    }

    void visit(Domains domains, int changed_cell = -1) {
        if (expired() || solution_limit) {
            return;
        }
        if (result.nodes >= options.max_nodes) {
            resource_limit = true;
            return;
        }
        ++result.nodes;
        if (!propagate(domains, changed_cell)) {
            if (!resource_limit) {
                ++result.backtracks;
            }
            return;
        }
        int next = -1;
        for (int cell = 0; cell < 81; ++cell) {
            if (info.count[domains[cell]] > 1 &&
                (next == -1 || info.count[domains[cell]] < info.count[domains[next]])) {
                next = cell;
            }
        }
        if (next == -1) {
            if (!result.solved) {
                for (int cell = 0; cell < 81; ++cell) {
                    result.grid[cell] = info.sum[domains[cell]];
                }
                result.solved = true;
            }
            ++result.solutions;
            solution_limit = result.solutions >= options.solution_limit;
            return;
        }
        for (int digit = 1; digit <= 9; ++digit) {
            const int bit = 1 << (digit - 1);
            if (domains[next] & bit) {
                auto child = domains;
                child[next] = bit;
                visit(child, next);
                if (resource_limit || solution_limit) {
                    return;
                }
            }
        }
    }
};
} // namespace

Result solve(const std::vector<Cage> &cages, SearchOptions options) {
    validate_cages(cages);
    if (options.solution_limit < 1 || options.solution_limit > 2 || !options.max_nodes ||
        !options.milliseconds) {
        throw std::invalid_argument("Use solution limit 1 or 2 and positive search budgets.");
    }
    Search search(cages, options);
    Domains domains;
    domains.fill(all);
    search.visit(domains);
    search.result.exhaustive = !search.resource_limit && !search.solution_limit;
    search.result.status = search.resource_limit  ? Status::limit
                           : search.result.solved ? Status::solved
                                                  : Status::unsat;
    return search.result;
}
