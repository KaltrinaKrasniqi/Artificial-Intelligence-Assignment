#pragma once

#include <cstdint>
#include <iosfwd>
#include <string>
#include <string_view>
#include <vector>

struct Board {
    int size;
    std::vector<std::vector<bool>> blocked;
};

enum class Heuristic {
    empty_domain,
    column_matching,
    diagonal_matching,
    adaptive
};
enum class Status {
    solved,
    unsat,
    limit
};

struct SearchLimits {
    std::uint64_t expansions = 200000;
    std::size_t frontier = 100000;
    std::uint64_t milliseconds = 5000;
};

struct Result {
    Status status = Status::unsat;
    std::string limit_reason;
    std::vector<int> queens;
    std::uint64_t generated = 0;
    std::uint64_t expanded = 0;
    std::uint64_t pruned = 0;
    std::size_t max_frontier = 0;
};

Board read_board(std::istream &input);
Board read_preset(std::string_view name);
Board read_interactive(std::istream &input, std::ostream &output);
Result solve(const Board &board, Heuristic heuristic, SearchLimits limits = {});
