#include "guest_seating.hpp"
#include <algorithm>
#include <array>
#include <limits>
#include <numeric>
#include <ostream>
#include <stdexcept>

namespace {
constexpr int truth = std::numeric_limits<int>::max();
constexpr int falsity = -truth;

int seat(int guest, int table) {
    return (guest - 1) * 10 + table;
}

void add(Formula &formula, std::initializer_list<int> literals) {
    std::vector<int> clause;
    for (int literal : literals) {
        if (literal == truth) {
            return;
        }
        if (literal != falsity) {
            clause.push_back(literal);
        }
    }
    formula.clauses.push_back(std::move(clause));
}


std::string contradiction(const SeatingInstance &instance) {
    std::array<int, 100> parent;
    std::iota(parent.begin(), parent.end(), 0);
    const auto find = [&](int vertex) {
        while (parent[vertex] != vertex) {
            vertex = parent[vertex];
        }
        return vertex;
    };
    for (auto [a, b] : instance.together) {
        parent[find(a - 1)] = find(b - 1);
    }
    std::array<int, 100> size{}, females{};
    const auto total_f = std::count(instance.categories.begin(), instance.categories.end(), 'F');
    if (total_f < 40 || total_f > 60) {
        return "Gender totals cannot satisfy all ten tables.";
    }
    for (int guest = 0; guest < 100; ++guest) {
        const int root = find(guest);
        ++size[root];
        females[root] += instance.categories[guest] == 'F';
    }
    for (int root = 0; root < 100; ++root) {
        if (size[root] > 10) {
            return "A together component exceeds ten chairs.";
        }
        if (females[root] > 6 || size[root] - females[root] > 6) {
            return "A together component exceeds a table's gender allowance.";
        }
    }
    for (auto [a, b] : instance.apart) {
        if (find(a - 1) == find(b - 1)) {
            return "An apart pair belongs to the same together component.";
        }
    }
    return {};
}

void table_precedence(Formula &formula) {
    std::array<int, 10> previous;
    previous.fill(falsity);
    for (int guest = 1; guest <= 100; ++guest) {
        for (int table = 2; table <= 10; ++table) {
            add(formula, {-seat(guest, table), previous[table - 1]});
        }
        auto current = previous;
        for (int table = 1; table < 10; ++table) {
            const int x = seat(guest, table);
            if (previous[table] == falsity) {
                current[table] = x;
            } else {
                const int seen = ++formula.variables;
                add(formula, {-previous[table], seen});
                add(formula, {-x, seen});
                add(formula, {-seen, previous[table], x});
                current[table] = seen;
            }
        }
        previous = current;
    }
}
} // namespace

void Formula::at_most(const std::vector<int> &inputs, int bound) {
    auto& formula = *this;
    if (bound < 0) {
        add(formula, {});
        return;
    }
    if (bound >= static_cast<int>(inputs.size())) {
        return;
    }
    if (bound == 0) {
        for (int literal : inputs) {
            add(formula, {-literal});
        }
        return;
    }
    std::vector<int> previous(bound + 1, falsity);
    previous[0] = truth;
    for (int i = 0; i < static_cast<int>(inputs.size()); ++i) {
        const int x = inputs[i];
        add(formula, {-x, -previous[bound]});
        if (i + 1 == static_cast<int>(inputs.size())) {
            break;
        }
        std::vector<int> current(bound + 1, falsity);
        current[0] = truth;
        for (int j = 1; j <= std::min(bound, i + 1); ++j) {
            current[j] = ++formula.variables;
            add(formula, {-previous[j], current[j]});
            add(formula, {-x, -previous[j - 1], current[j]});
        }
        previous = std::move(current);
    }
}

void Formula::write(std::ostream &output) const {
    if (!contradiction.empty()) {
        output << "c " << contradiction << '\n';
    }
    output << "p cnf " << variables << ' ' << clauses.size() << '\n';
    for (const auto &clause : clauses) {
        for (int literal : clause) {
            output << literal << ' ';
        }
        output << "0\n";
    }
}

Formula encode(const SeatingInstance &instance, bool symmetry, bool precheck) {
    if (instance.categories.size() != 100 ||
        instance.categories.find_first_not_of("FM") != std::string::npos) {
        throw std::invalid_argument("Expected exactly 100 F/M categories.");
    }
    for (const auto *pairs : {&instance.together, &instance.apart}) {
        for (auto [a, b] : *pairs) {
            if (a < 1 || a > 100 || b < 1 || b > 100) {
                throw std::invalid_argument("Guest IDs must be 1 through 100.");
            }
        }
    }
    Formula formula;
    for (int guest = 1; guest <= 100; ++guest) {
        std::vector<int> choices;
        for (int table = 1; table <= 10; ++table) {
            choices.push_back(seat(guest, table));
        }
        formula.clauses.push_back(choices);
        for (int a = 1; a <= 10; ++a) {
            for (int b = a + 1; b <= 10; ++b) {
                add(formula, {-seat(guest, a), -seat(guest, b)});
            }
        }
    }
    for (int table = 1; table <= 10; ++table) {
        std::vector<int> occupants, females, males;
        for (int guest = 1; guest <= 100; ++guest) {
            const int x = seat(guest, table);
            occupants.push_back(x);
            (instance.categories[guest - 1] == 'F' ? females : males).push_back(x);
        }
        formula.at_most(occupants, 10);
        formula.at_most(females, 6);
        formula.at_most(males, 6);
        for (auto [a, b] : instance.apart) {
            add(formula, {-seat(a, table), -seat(b, table)});
        }
        for (auto [a, b] : instance.together) {
            add(formula, {-seat(a, table), seat(b, table)});
            add(formula, {-seat(b, table), seat(a, table)});
        }
    }
    if (symmetry) {
        table_precedence(formula);
    }
    if (precheck) {
        formula.contradiction = contradiction(instance);
        if (!formula.contradiction.empty()) {
            add(formula, {});
        }
    }
    return formula;
}
