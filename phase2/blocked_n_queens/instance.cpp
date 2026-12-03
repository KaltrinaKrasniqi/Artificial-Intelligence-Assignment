#include "blocked_n_queens.hpp"

#include <algorithm>
#include <initializer_list>
#include <istream>
#include <ostream>
#include <limits>
#include <sstream>
#include <regex>
#include <stdexcept>
#include <string>
#include <utility>

Board read_board(std::istream &input) {
    const std::regex fact(R"(\s*(num|block)\s*\(\s*([0-9]+)\s*(?:,\s*([0-9]+)\s*)?\)\s*)");
    std::vector<int> numbers;
    std::vector<std::pair<int, int>> blocks;
    std::string line;
    while (std::getline(input, line)) {
        line = line.substr(0, line.find('%'));
        while (line.find_first_not_of(" \r\t") != std::string::npos) {
            const auto end = line.find('.');
            std::smatch match;
            const std::string token = line.substr(0, end);
            if (end == std::string::npos || !std::regex_match(token, match, fact) ||
                (match[1] == "block") != match[3].matched) {
                throw std::runtime_error("Expected num(i). or block(i,j).");
            }
            const int first = std::stoi(match[2]);
            if (match[1] == "num") {
                numbers.push_back(first);
            } else {
                blocks.emplace_back(first, std::stoi(match[3]));
            }
            line.erase(0, end + 1);
        }
    }
    if (input.bad()) {
        throw std::runtime_error("Error reading instance.");
    }
    std::sort(numbers.begin(), numbers.end());
    numbers.erase(std::unique(numbers.begin(), numbers.end()), numbers.end());
    if (numbers.empty()) {
        throw std::runtime_error("Missing num facts.");
    }
    const int size = numbers.back();
    if (size < 1 || numbers.front() != 1 || numbers.size() != static_cast<std::size_t>(size)) {
        throw std::runtime_error("num facts must cover 1 through N.");
    }
    Board board{size, std::vector<std::vector<bool>>(size, std::vector<bool>(size))};
    for (const auto &[row, column] : blocks) {
        if (row < 1 || row > size || column < 1 || column > size) {
            throw std::runtime_error("Blocked square is outside the board.");
        }
        board.blocked[row - 1][column - 1] = true;
    }
    return board;
}

namespace {
Board board_from_rows(std::initializer_list<std::string_view> rows) {
    Board board{static_cast<int>(rows.size()), {}};
    for (const auto row : rows) {
        auto &blocked = board.blocked.emplace_back();
        for (const char cell : row) {
            blocked.push_back(cell == '#');
        }
    }
    return board;
}
} // namespace

int read_integer(std::istream &input_stream, std::ostream &output, const std::string &prompt) {
    output << prompt << std::flush;
    std::string line;
    int value;
    if (!std::getline(input_stream, line)) {
        throw std::runtime_error("Input ended before the board was complete.");
    }
    std::istringstream input(line);
    if (!(input >> value) || !(input >> std::ws).eof()) {
        throw std::runtime_error("Expected one integer per line.");
    }
    return value;
}

Board read_interactive(std::istream &input_stream, std::ostream &output) {
    const int size = read_integer(input_stream, output, "Board size N: ");
    if (size < 1 || size > std::numeric_limits<int>::max() / 2) {
        throw std::runtime_error("Board size must be positive and within supported limits.");
    }
    const int count = read_integer(input_stream, output, "Number of blocked squares: ");
    if (count < 0 || count > 1LL * size * size) {
        throw std::runtime_error("Blocked square count must be between 0 and N * N.");
    }
    Board board{size, std::vector<std::vector<bool>>(size, std::vector<bool>(size))};
    for (int i = 0; i < count; ++i) {
        output << "Blocked square " << i + 1 << " (row column, 1-based): " << std::flush;
        std::string line;
        int row, column;
        if (!std::getline(input_stream, line)) {
            throw std::runtime_error("Input ended before the board was complete.");
        }
        std::istringstream input(line);
        if (!(input >> row >> column) || !(input >> std::ws).eof()) {
            throw std::runtime_error("Expected two integers: row column.");
        }
        if (row < 1 || row > size || column < 1 || column > size) {
            throw std::runtime_error("Blocked square is outside the board.");
        }
        if (board.blocked[row - 1][column - 1]) {
            throw std::runtime_error("This square is already blocked.");
        }
        board.blocked[row - 1][column - 1] = true;
    }
    return board;
}

Board read_preset(std::string_view name) {
    if (name == "easy") {
        return board_from_rows({
            "#..##.###.##.#.##..##..#.#.#",
            "....#.#..#######.###.#######",
            "#.##.###.######..#####.#####",
            "#.##.####.##.#####.#.#####..",
            ".###.###.##.####.###.####.##",
            "#########.#############..##.",
            "###..#.##.###.###.###..#.#.#",
            "########.#####.###.##.###.##",
            "..#..#.#.#.....#########.###",
            "###.###.#.##.#######.##.###.",
            "#######.##.#####..###.#.#.##",
            "##.##.#.###.#####.##..######",
            "###..##########....######.##",
            "#.#######.#.###.###.####.#.#",
            ".##.###.##...#.######..#####",
            "###..#.####..###.#####..####",
            "..######.###..#.#.###..#####",
            "####.##.#.#####..###.##.#.##",
            "###..##..#.#.....#.#.#.#.##.",
            "#.##.###.##########....##.##",
            "#.#..#..#.####.####.##..####",
            "###..#####.##.#.#.#.######.#",
            "######..#.#.#.########..####",
            ".####.######..####.##...##.#",
            "##.#.##..#####.###.##.######",
            "##..##..####..##############",
            "#######.##.####.#.##.#######",
            "..######.#####.##.####.#.###",
        });
    }
    if (name == "medium") {
        return board_from_rows({
            "###..######.#####..######.###.####....##",
            "##.#..##.###.####....#.###.###.#.###..##",
            "##.######.#######.################.#####",
            ".########.###.########.#.###########.###",
            "##########.##.###.#########.####.####.##",
            "##.#.####.###.#######..#.########.######",
            "#.#####.#########.######.##.####.##..###",
            "###################.#.####.########.####",
            "#.##.#.#.######.#####..#..#..##.##.#####",
            "##.#######.#######.#.####.##.########.##",
            "########....########..######..####.#.###",
            "###.#.##.##.##.##.###.##.###.#.#.##.#.##",
            ".################.#############.####.##.",
            "##.######.###############.##.#..######.#",
            "###############..####.###########..#####",
            "###.##..##..#########.#####.###.###.##.#",
            "##########.######.#.######.####.######.#",
            "..###########..#.######...#..#.#########",
            "###.######.###############.####.#.####.#",
            "#######.######.#..##.####.#####.######.#",
            "#####..#.####.#########.###..###########",
            "######.#.###.#########.#.#######..#####.",
            "####.#.#########.#.#############.#######",
            ".##.###.###.######.#..#.################",
            "#.#####.##.############.#.######..#####.",
            "##.#####.#####...#####..#.##.###...#.##.",
            "#..#.####.##.####.####.###.#####.#######",
            ".#########.###.#######.##..#.######.####",
            "#...###..###.##.###.########..###.##.###",
            "#####.#.######.####.###..###########.###",
            "###.##.##...##.#############..##########",
            ".###.##.#####..####.###############..##.",
            "########.##..########.######.######.####",
            "#####.#..#.###.#########.#####..#######.",
            "#.##########.#####..#.####.#############",
            "#####.######.############.##..#.#######.",
            ".######.########..##################..##",
            ".#.###.############################.####",
            "#.#############.########.############..#",
            "..##.####.#.##...#####..###########.####",
        });
    }
    if (name == "hard") {
        return board_from_rows({
            "###.####...######.##############.###.##.",
            ".##.####....####.######...##.###...#####",
            "###.####.####.######.###.##########..###",
            ".#..##############.###########..##.#.###",
            "####.####.###.#####.#######.###..###.###",
            "####.##..######.#.#########.###.###.#.##",
            "##.######.###########.#.#####.#########.",
            "######..######.##############..###.#####",
            "#.##.###.#.#####.###.#####.##.##.##.####",
            "#.#.#######..###.##############.#.######",
            "######.##################..###..##..####",
            "#####.##.#####.######.##.##.####.#.#.###",
            "###.#########.#######.###.#.##..#.#.##.#",
            ".##.#.####.#####.###.###.####.#########.",
            "##########..##########.##.#######.######",
            "#####################.####.####.#..###.#",
            "#######.####.###########..#####.########",
            "##########.#######..####.#.###########.#",
            "####.###########..#.#..##.###..#########",
            "#....#############.########.#.##########",
            "##.#..###.########.###.#########.####.##",
            "#.##.####.######.##.######..###.########",
            "##.#####.#####################...####..#",
            "####.###..#.###.########.###.##..#######",
            "########.#############.############...##",
            "..#..###############.####.##.###.######.",
            ".#.#.##..###.#..####..#.##.##.#.###...##",
            "######.#########.#################.#.###",
            "#########.###########..###..###.########",
            "##.#######.#####.#############.######.##",
            "####..#.##..###.#######################.",
            "...#######.#####.###...##########.##...#",
            "#####.##############.##.#...######.#####",
            "######.#######.#..###.##.####.##..#.####",
            "###########.#.###.###.###.#########.#.##",
            "#.#####.######...#############.#.#######",
            "######.####.#..#########.#.#.#########.#",
            "...#.#.#####..##########.##..###.#######",
            ".##############.###.##.##.##..###.#..###",
            ".#######.##.##.###########..####.#######",
        });
    }
    throw std::runtime_error("Choose preset easy, medium or hard.");
}
