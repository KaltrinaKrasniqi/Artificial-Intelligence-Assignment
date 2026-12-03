#include "killer_sudoku.hpp"
#include <istream>
#include <sstream>
#include <stdexcept>
#include <string>

void validate_cages(const std::vector<Cage> &cages) {
    std::array<bool, 81> covered{};
    int total = 0;
    for (const auto &cage : cages) {
        const int count = static_cast<int>(cage.cells.size());
        if (count < 1 || count > 9 || cage.sum < count * (count + 1) / 2 ||
            cage.sum > count * (19 - count) / 2) {
            throw std::invalid_argument("Invalid cage size or distinct-digit sum.");
        }
        total += cage.sum;
        for (int cell : cage.cells) {
            if (cell < 0 || cell >= 81 || covered[cell]) {
                throw std::invalid_argument("Invalid or repeated cage cell.");
            }
            covered[cell] = true;
        }
    }
    for (bool present : covered) {
        if (!present) {
            throw std::invalid_argument("Every cell must belong to exactly one cage.");
        }
    }
    if (total != 405) {
        throw std::invalid_argument("Cage sums must total 405 on a fully covered board.");
    }
}

std::vector<Cage> read_cages(std::istream &input) {
    std::vector<Cage> cages;
    std::string line;
    int number = 0;
    while (std::getline(input, line)) {
        ++number;
        std::istringstream fields(line.substr(0, line.find('#')));
        fields >> std::ws;
        if (fields.eof()) {
            continue;
        }
        Cage cage{};
        if (!(fields >> cage.sum)) {
            throw std::runtime_error("Expected cage sum at line " + std::to_string(number));
        }
        while (fields >> std::ws && !fields.eof()) {
            int row, column;
            char comma;
            if (!(fields >> row >> comma >> column) || comma != ',' || row < 1 || row > 9 ||
                column < 1 || column > 9) {
                throw std::runtime_error("Expected row,column in 1..9 at line " +
                                         std::to_string(number));
            }
            cage.cells.push_back((row - 1) * 9 + column - 1);
        }
        cages.push_back(std::move(cage));
    }
    if (input.bad()) {
        throw std::runtime_error("Error reading cage input.");
    }
    validate_cages(cages);
    return cages;
}
