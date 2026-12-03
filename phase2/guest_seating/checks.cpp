#include "guest_seating.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <numeric>
#include <random>
#include <sstream>
#include <stdexcept>

namespace {
int checks = 0;

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
    ++checks;
}

bool propagate(const Formula& formula, std::vector<int>& values) {
    bool changed;
    do {
        changed = false;
        for (const auto& clause : formula.clauses) {
            bool satisfied = false;
            int unassigned = 0, last = 0;
            for (int literal : clause) {
                const int value = values.at(std::abs(literal));
                if (value == -1) {
                    ++unassigned;
                    last = literal;
                } else if (value == (literal > 0 ? 1 : 0)) {
                    satisfied = true;
                    break;
                }
            }
            if (satisfied) {
                continue;
            }
            if (unassigned == 0) {
                return false;
            }
            if (unassigned == 1) {
                values[std::abs(last)] = last > 0 ? 1 : 0;
                changed = true;
            }
        }
    } while (changed);
    return true;
}

bool satisfies(const Formula& formula, const std::vector<int>& values) {
    for (const auto& clause : formula.clauses) {
        bool satisfied = false;
        for (int literal : clause) {
            if ((values[std::abs(literal)] == 1) == (literal > 0)) {
                satisfied = true;
                break;
            }
        }
        if (!satisfied) {
            return false;
        }
    }
    return true;
}

bool accepts(const Formula& formula, const std::array<int, 100>& seating) {
    std::vector<int> values(formula.variables + 1, -1);
    for (int guest = 0; guest < 100; ++guest) {
        for (int table = 1; table <= 10; ++table) {
            values[guest * 10 + table] = seating[guest] == table ? 1 : 0;
        }
    }
    if (!propagate(formula, values)) {
        return false;
    }
    for (int& value : values) {
        if (value == -1) {
            value = 0;
        }
    }
    return satisfies(formula, values);
}

bool valid(const SeatingInstance& instance, const std::array<int, 100>& seating) {
    std::array<int, 10> size{}, female{};
    for (int guest = 0; guest < 100; ++guest) {
        const int table = seating[guest] - 1;
        if (table < 0 || table >= 10) {
            return false;
        }
        ++size[table];
        female[table] += instance.categories[guest] == 'F';
    }
    for (int table = 0; table < 10; ++table) {
        if (size[table] != 10 || std::abs(2 * female[table] - size[table]) > 3) {
            return false;
        }
    }
    for (auto [a, b] : instance.together) {
        if (seating[a - 1] != seating[b - 1]) {
            return false;
        }
    }
    for (auto [a, b] : instance.apart) {
        if (seating[a - 1] == seating[b - 1]) {
            return false;
        }
    }
    return true;
}

void check_counters() {
    const int before = checks;
    for (int n = 0; n <= 7; ++n) {
        for (int bound = -1; bound <= n + 1; ++bound) {
            Formula formula;
            formula.variables = n;
            std::vector<int> inputs(n);
            std::iota(inputs.begin(), inputs.end(), 1);
            formula.at_most(inputs, bound);
            for (int mask = 0; mask < (1 << n); ++mask) {
                std::vector<int> values(formula.variables + 1, -1);
                int count = 0;
                for (int i = 0; i < n; ++i) {
                    values[i + 1] = (mask >> i) & 1;
                    count += values[i + 1];
                }
                bool possible = propagate(formula, values);
                if (possible) {
                    for (int& value : values) {
                        if (value == -1) {
                            value = 0;
                        }
                    }
                    possible = satisfies(formula, values);
                }
                require(possible == (count <= bound), "Incorrect counter encoding.");
            }
        }
    }
    std::cout << "Exhaustive counter assignments: " << checks - before << " PASS\n";
}

void check_seatings() {
    SeatingInstance instance;
    for (int i = 0; i < 100; ++i) {
        instance.categories += i % 2 == 0 ? 'F' : 'M';
    }
    instance.together = {{1, 2}, {2, 3}, {21, 22}};
    instance.apart = {{1, 11}, {2, 12}, {21, 31}};
    std::array<int, 100> seating;
    for (int i = 0; i < 100; ++i) {
        seating[i] = i / 10 + 1;
    }
    const auto raw = encode(instance, false, false);
    require(raw.variables == 16030 && raw.clauses.size() == 36310, "Unexpected base formula size.");
    require(valid(instance, seating) && accepts(raw, seating), "Known seating rejected.");
    const auto canonical = encode(instance, true, true);
    require(canonical.variables == 16921 && canonical.clauses.size() == 39883, "Unexpected default formula size.");
    require(accepts(canonical, seating), "Canonical seating rejected.");
    auto renamed = seating;
    for (int& table : renamed) {
        if (table == 1) {
            table = 2;
        } else if (table == 2) {
            table = 1;
        }
    }
    require(accepts(raw, renamed), "Relabelled seating rejected without symmetry.");
    require(!accepts(canonical, renamed), "Noncanonical seating accepted with symmetry.");
    std::mt19937 random(1741);
    for (int trial = 0; trial < 100; ++trial) {
        auto candidate = seating;
        for (int swap = 0; swap < 1 + trial % 12; ++swap) {
            std::swap(candidate[random() % 100], candidate[random() % 100]);
        }
        require(accepts(raw, candidate) == valid(instance, candidate), "CNF disagrees with independent seating check.");
    }
    for (int females : {3, 4, 5, 6, 7}) {
        SeatingInstance boundary;
        for (int table = 0; table < 10; ++table) {
            boundary.categories += std::string(females, 'F') + std::string(10 - females, 'M');
        }
        require(accepts(encode(boundary, false, false), seating) == (females >= 4 && females <= 6), "Gender boundary encoded incorrectly.");
    }
    auto overfull = seating;
    overfull[10] = 1;
    require(!accepts(raw, overfull), "Eleven occupants accepted.");
    for (int kind = 0; kind < 5; ++kind) {
        auto impossible = instance;
        impossible.together.clear();
        impossible.apart.clear();
        if (kind == 0) {
            impossible.together = {{1, 2}};
            impossible.apart = {{1, 2}};
        } else if (kind == 1) {
            impossible.together = {{1, 2}, {2, 3}};
            impossible.apart = {{1, 3}};
        } else if (kind == 2) {
            for (int i = 1; i <= 10; ++i) {
                impossible.together.emplace_back(i, i + 1);
            }
        } else if (kind == 3) {
            for (int guest : {3, 5, 7, 9, 11, 13}) {
                impossible.together.emplace_back(1, guest);
            }
        } else {
            impossible.categories = std::string(61, 'F') + std::string(39, 'M');
        }
        auto formula = encode(impossible);
        require(!formula.contradiction.empty() &&
                std::find(formula.clauses.begin(), formula.clauses.end(), std::vector<int>{}) != formula.clauses.end(), "Expected proven contradiction.");
        if (kind < 4) {
            formula = encode(impossible, false, false);
            std::vector<int> values(formula.variables + 1, -1);
            values[1] = 1;
            require(!propagate(formula, values), "Raw contradictory CNF not detected by propagation.");
        }
    }
    std::ostringstream dimacs;
    raw.write(dimacs);
    require(dimacs.str().find("p cnf 16030 36310\n") == 0, "Invalid DIMACS header.");
}
}

int main() {
    try {
        check_counters();
        check_seatings();
        for (const std::string text : {
                 "{}", "{\"categories\":\"FM\",\"together\":[],\"apart\":[]}",
                 "{\"categories\":\"FM\",\"together\":[],\"apart\":[[0,2]]}"}) {
            bool rejected = false;
            try {
                std::istringstream input(text);
                read_instance(input);
            } catch (const std::exception&) {
                rejected = true;
            }
            require(rejected, "Invalid input accepted.");
        }
        std::cout << "All " << checks << " C++ checks passed.\n";
        std::cout << "Fixed seatings and counter assignments are checked directly; this test helper is not a general SAT solver.\n";
    } catch (const std::exception& error) {
        std::cerr << "Test failure: " << error.what() << '\n';
        return 1;
    }
}
