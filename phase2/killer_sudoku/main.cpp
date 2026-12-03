#include "killer_sudoku.hpp"
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
std::uint64_t positive(const std::string &text) {
    if (text.empty() || text.find_first_not_of("0123456789") != std::string::npos) {
        throw std::runtime_error("Search budgets must be positive integers.");
    }
    const auto value = std::stoull(text);
    if (!value) {
        throw std::runtime_error("Search budgets must be positive integers.");
    }
    return value;
}
} // namespace

int main(int argc, char **argv) {
    try {
        if (argc < 2) {
            throw std::runtime_error(
                "Usage: killer_sudoku input.txt [--unique] [--max-nodes N] [--time-ms N]");
        }
        SearchOptions options;
        for (int i = 2; i < argc; ++i) {
            const std::string flag = argv[i];
            if (flag == "--unique") {
                options.solution_limit = 2;
            } else if ((flag == "--max-nodes" || flag == "--time-ms") && i + 1 < argc) {
                const auto value = positive(argv[++i]);
                if (flag == "--max-nodes") {
                    options.max_nodes = value;
                } else {
                    options.milliseconds = value;
                }
            } else {
                throw std::runtime_error("Unknown option or missing budget value: " + flag);
            }
        }
        std::ifstream input(argv[1]);
        if (!input) {
            throw std::runtime_error("Could not open the instance file.");
        }
        const auto cages = read_cages(input);
        const auto started = std::chrono::steady_clock::now();
        const auto result = solve(cages, options);
        const std::chrono::duration<double, std::milli> elapsed =
            std::chrono::steady_clock::now() - started;
        const char *status = result.status == Status::limit    ? "LIMIT"
                             : result.status == Status::solved ? "SOLVED"
                                                               : "UNSAT";
        std::cout << "Status: " << status << '\n';
        if (result.solved) {
            if (!valid_solution(result.grid, cages)) {
                throw std::runtime_error("Solver returned an invalid grid.");
            }
            for (int cell = 0; cell < 81; ++cell) {
                std::cout << result.grid[cell] << (cell % 9 == 8 ? '\n' : ' ');
            }
            std::cout << "Validation: PASS\n";
            const char *uniqueness = result.solutions >= 2         ? "MULTIPLE"
                                     : result.exhaustive           ? "UNIQUE"
                                     : options.solution_limit == 2 ? "UNKNOWN"
                                                                   : "NOT CHECKED";
            std::cout << "Uniqueness: " << uniqueness << '\n';
        }
        std::cout << "Solutions found: " << result.solutions << '\n'
                  << "Nodes: " << result.nodes << '\n'
                  << "Backtracks: " << result.backtracks << '\n'
                  << "Propagations: " << result.propagations << '\n'
                  << "Solve time (ms): " << std::fixed << std::setprecision(3) << elapsed.count()
                  << '\n';
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
