#include "killer_sudoku.hpp"
#include <algorithm>
#include <functional>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>

namespace {
int checks = 0;

void require(bool condition, const char *message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
    ++checks;
}

template <class Action> void rejects(Action action) {
    bool rejected = false;
    try {
        action();
    } catch (const std::exception &) {
        rejected = true;
    }
    require(rejected, "Invalid input was not rejected.");
}

Grid reference() {
    Grid grid;
    for (int row = 0; row < 9; ++row) {
        for (int column = 0; column < 9; ++column) {
            grid[row * 9 + column] = (row * 3 + row / 3 + column) % 9 + 1;
        }
    }
    return grid;
}

std::vector<Cage> singles(const Grid &grid) {
    std::vector<Cage> cages;
    for (int cell = 0; cell < 81; ++cell) {
        cages.push_back({grid[cell], {cell}});
    }
    return cages;
}

std::vector<int> brute_support(const Cage &cage, const Domains &domains) {
    std::vector<int> result(cage.cells.size()), choices(cage.cells.size());
    const std::function<void(int, int, int)> enumerate = [&](int index, int used, int sum) {
        if (index == static_cast<int>(cage.cells.size())) {
            if (sum == cage.sum) {
                for (int i = 0; i < index; ++i) {
                    result[i] |= choices[i];
                }
            }
            return;
        }
        for (int digit = 1; digit <= 9; ++digit) {
            const int bit = 1 << (digit - 1);
            if ((domains[cage.cells[index]] & bit) && !(used & bit)) {
                choices[index] = bit;
                enumerate(index + 1, used | bit, sum + digit);
            }
        }
    };
    enumerate(0, 0, 0);
    return result;
}

void support_checks() {
    std::mt19937 random(2027);
    for (int trial = 0; trial < 600; ++trial) {
        Domains domains;
        domains.fill(511);
        Cage cage{static_cast<int>(random() % 45 + 1), {}};
        const int size = static_cast<int>(random() % 5 + 1);
        for (int i = 0; i < size; ++i) {
            cage.cells.push_back(i);
            domains[i] = static_cast<int>(random() % 511 + 1);
        }
        require(cage_support(cage, domains) == brute_support(cage, domains),
                "DP support differs from exhaustive enumeration.");
    }
    Domains domains;
    domains.fill(511);
    Cage unit{45, {0, 1, 2, 3, 4, 5, 6, 7, 8}};
    require(cage_support(unit, domains) == std::vector<int>(9, 511),
            "Unrestricted nine-cell unit filtered incorrectly.");
    domains[0] = domains[1] = 3;
    domains[2] = 15;
    domains[3] = 12;
    for (int i = 4; i < 9; ++i) {
        domains[i] = 1 << i;
    }
    auto supports = cage_support(unit, domains);
    require(supports[0] == 3 && supports[1] == 3 && supports[2] == 12 && supports[3] == 12,
            "AllDifferent failed to propagate a Hall pair.");
    domains[0] = domains[1] = 1;
    require(cage_support(unit, domains) == std::vector<int>(9, 0),
            "Duplicate fixed digits accepted.");
    domains.fill(511);
    for (int i = 0; i < 8; ++i) {
        domains[i] &= ~256;
    }
    require(cage_support(unit, domains)[8] == 256, "Hidden single not propagated.");
}

void puzzle_checks() {
    const auto grid = reference();
    auto cages = singles(grid);
    require(valid_solution(grid, cages), "Reference grid invalid.");
    auto result = solve(cages, {2, 100000, 5000});
    require(result.solved && result.grid == grid && result.solutions == 1 && result.exhaustive,
            "Unique puzzle not proved unique.");
    Grid contradictory = grid;
    std::swap(contradictory[0], contradictory[10]);
    auto impossible = singles(contradictory);
    result = solve(impossible, {2, 100000, 5000});
    require(result.status == Status::unsat && result.solutions == 0 && result.exhaustive,
            "Contradictory givens not proved UNSAT.");

    std::vector<Cage> rows;
    for (int row = 0; row < 9; ++row) {
        Cage cage{45, {}};
        for (int column = 0; column < 9; ++column) {
            cage.cells.push_back(row * 9 + column);
        }
        rows.push_back(std::move(cage));
    }
    const auto first = solve(rows);
    require(first.solved && valid_solution(first.grid, rows), "Unrestricted Sudoku not solved.");
    result = solve(rows, {2, 100000, 5000});
    require(result.solved && result.solutions == 2 && !result.exhaustive,
            "Multiple solutions not detected.");
    result = solve(rows, {2, 1, 5000});
    require(result.status == Status::limit && !result.exhaustive,
            "Node cutoff reported as UNSAT or unique.");
    result = solve(rows, {2, first.nodes, 5000});
    require(result.status == Status::limit && result.solved && result.solutions == 1 &&
                !result.exhaustive,
            "Partial uniqueness search misreported.");

    std::mt19937 random(29);
    for (int trial = 0; trial < 12; ++trial) {
        std::vector<Cage> partition;
        for (int row = 0; row < 9; ++row) {
            int column = 0;
            while (column < 9) {
                Cage cage{0, {}};
                const int width = std::min(9 - column, static_cast<int>(1 + random() % 4));
                for (int i = 0; i < width; ++i) {
                    const int cell = row * 9 + column++;
                    cage.cells.push_back(cell);
                    cage.sum += grid[cell];
                }
                partition.push_back(std::move(cage));
            }
        }
        result = solve(partition);
        require(result.solved && valid_solution(result.grid, partition),
                "Generated valid partition not solved correctly.");
    }

    auto broken = cages;
    broken.pop_back();
    rejects([&] { validate_cages(broken); });
    broken = cages;
    broken[1].cells[0] = 0;
    rejects([&] { solve(broken); });
    broken = cages;
    broken[0].cells[0] = 81;
    require(!valid_solution(grid, broken), "Validator accepted an out-of-range cage.");
    broken = cages;
    broken[0].sum = 2;
    rejects([&] { validate_cages(broken); });
    broken = cages;
    broken[0].sum = 10;
    rejects([&] { validate_cages(broken); });
    Grid wrong = grid;
    wrong[0] = 0;
    require(!valid_solution(wrong, cages), "Validator accepted digit zero.");
    rejects([&] { solve(cages, {0, 100, 5000}); });
    rejects([&] { solve(cages, {1, 0, 5000}); });

    std::ostringstream text;
    for (int cell = 0; cell < 81; ++cell) {
        text << grid[cell] << ' ' << cell / 9 + 1 << ',' << cell % 9 + 1 << " # fixed digit\n";
    }
    std::istringstream input(text.str());
    require(read_cages(input).size() == 81, "Valid cage text not parsed.");
    for (const std::string invalid : {"", "10 1,1", "3 0,1", "3 1,1 garbage", "3 1,1 1,1"}) {
        rejects([&] {
            std::istringstream bad(invalid);
            read_cages(bad);
        });
    }
}
} // namespace

int main() {
    try {
        support_checks();
        puzzle_checks();
        std::cout
            << "All " << checks << " C++ checks passed.\n"
            << "Includes 600 exact cage-support comparisons against brute force, SAT/UNSAT, uniqueness, limits, and input validation.\n";
    } catch (const std::exception &error) {
        std::cerr << "Test failure: " << error.what() << '\n';
        return 1;
    }
}
