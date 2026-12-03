#include "blocked_n_queens.hpp"

#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
void print_board(const Board &board) {
    for (const auto &row : board.blocked) {
        std::cout << "Board: ";
        for (bool blocked : row) {
            std::cout << (blocked ? '#' : '.');
        }
        std::cout << '\n';
    }
}

std::uint64_t positive(const std::string &text) {
    if (text.empty() || text.find_first_not_of("0123456789") != std::string::npos) {
        throw std::runtime_error("Search limits must be positive integers.");
    }
    const auto value = std::stoull(text);
    if (!value) {
        throw std::runtime_error("Search limits must be positive integers.");
    }
    return value;
}
} // namespace

int main(int argc, char **argv) {
    try {
        if (argc == 2 && std::string_view(argv[1]) == "--help") {
            std::cout
                << "Usage: blocked_n_queens [--interactive | --preset easy|medium|hard | file.lp] [h1|h2|h3|ha]\n"
                   "Options: --max-expanded N --max-frontier N --time-ms N --board-only\n"
                   "Defaults: preset easy, heuristic ha, 200000 expansions, 100000 frontier nodes, 5000 ms.\n"
                   "H1: empty domains; H2: column matching; H3: column and diagonal matching; HA: selective column matching.\n"
                   "LIMIT means the search stopped without deciding SAT or UNSAT.\n";
            return 0;
        }
        std::string mode = "preset", source = "easy", heuristic_name = "ha";
        SearchLimits limits;
        bool board_only = false;
        int argument = 1;
        if (argument < argc && std::string_view(argv[argument]) == "--interactive") {
            mode = "interactive";
            ++argument;
        } else if (argument < argc && std::string_view(argv[argument]) == "--preset") {
            if (++argument == argc) {
                throw std::runtime_error("Expected preset easy, medium or hard.");
            }
            source = argv[argument++];
        } else if (argument < argc && std::string_view(argv[argument]).substr(0, 2) != "--") {
            mode = "file";
            source = argv[argument++];
        }
        if (argument < argc && std::string_view(argv[argument]).substr(0, 2) != "--") {
            heuristic_name = argv[argument++];
        }
        while (argument < argc) {
            const std::string flag = argv[argument++];
            if (flag == "--board-only") {
                board_only = true;
                continue;
            }
            if (flag != "--max-expanded" && flag != "--max-frontier" && flag != "--time-ms") {
                throw std::runtime_error("Unknown option: " + flag);
            }
            if (argument == argc) {
                throw std::runtime_error("Missing value for " + flag);
            }
            const auto value = positive(argv[argument++]);
            if (flag == "--max-expanded") {
                limits.expansions = value;
            } else if (flag == "--max-frontier") {
                limits.frontier = static_cast<std::size_t>(value);
            } else {
                limits.milliseconds = value;
            }
        }
        Heuristic heuristic;
        if (heuristic_name == "h1") {
            heuristic = Heuristic::empty_domain;
        } else if (heuristic_name == "h2") {
            heuristic = Heuristic::column_matching;
        } else if (heuristic_name == "h3") {
            heuristic = Heuristic::diagonal_matching;
        } else if (heuristic_name == "ha" || heuristic_name == "hA") {
            heuristic = Heuristic::adaptive;
        } else {
            throw std::runtime_error("Choose h1, h2, h3 or ha.");
        }
        const Board board = [&] {
            if (mode == "interactive") {
                return read_interactive(std::cin, std::cout);
            }
            if (mode == "preset") {
                return read_preset(source);
            }
            std::ifstream input(source);
            if (!input) {
                throw std::runtime_error("Could not open the instance file.");
            }
            return read_board(input);
        }();
        if (board_only) {
            print_board(board);
            return 0;
        }
        const auto started = std::chrono::steady_clock::now();
        const Result result = solve(board, heuristic, limits);
        const std::chrono::duration<double, std::milli> elapsed =
            std::chrono::steady_clock::now() - started;
        const char *status = result.status == Status::solved  ? "SOLVED"
                             : result.status == Status::unsat ? "UNSAT"
                                                              : "LIMIT";
        std::cout << "Status: " << status << '\n';
        if (result.status == Status::limit) {
            std::cout << "Limit reason: " << result.limit_reason << '\n';
        }
        print_board(board);
        for (std::size_t row = 0; row < result.queens.size(); ++row) {
            std::cout << "queen(" << row + 1 << ',' << result.queens[row] + 1 << ").\n";
        }
        std::cout << "Generated: " << result.generated << '\n'
                  << "Expanded: " << result.expanded << '\n'
                  << "Pruned: " << result.pruned << '\n'
                  << "Max frontier: " << result.max_frontier << '\n'
                  << "Solve time (ms): " << std::fixed << std::setprecision(3) << elapsed.count()
                  << '\n';
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
