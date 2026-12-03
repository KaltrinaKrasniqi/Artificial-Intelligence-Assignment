#pragma once
#include <array>
#include <cstdint>
#include <iosfwd>
#include <vector>

using Grid = std::array<int, 81>;
using Domains = std::array<int, 81>;

struct Cage {
    int sum;
    std::vector<int> cells;
};

enum class Status {
    solved,
    unsat,
    limit
};

struct SearchOptions {
    int solution_limit = 1;
    std::uint64_t max_nodes = 100000;
    std::uint64_t milliseconds = 5000;
};

struct Result {
    Grid grid{};
    bool solved = false;
    Status status = Status::unsat;
    int solutions = 0;
    bool exhaustive = false;
    std::uint64_t nodes = 0;
    std::uint64_t backtracks = 0;
    std::uint64_t propagations = 0;
};

void validate_cages(const std::vector<Cage> &cages);
std::vector<Cage> read_cages(std::istream &input);
std::vector<int> cage_support(const Cage &cage, const Domains &domains);
bool valid_solution(const Grid &grid, const std::vector<Cage> &cages);
Result solve(const std::vector<Cage> &cages, SearchOptions options = {});
