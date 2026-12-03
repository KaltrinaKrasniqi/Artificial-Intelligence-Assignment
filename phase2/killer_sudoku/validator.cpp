#include "killer_sudoku.hpp"
#include <exception>

namespace {
bool add_digit(int &mask, int value) {
    if (value < 1 || value > 9)
        return false;
    const int bit = 1 << (value - 1);
    if (mask & bit)
        return false;
    mask |= bit;
    return true;
}
} // namespace

bool valid_solution(const Grid &grid, const std::vector<Cage> &cages) {
    try {
        validate_cages(cages);
    } catch (const std::exception &) {
        return false;
    }
    std::array<int, 9> rows{}, columns{}, boxes{};
    for (int cell = 0; cell < 81; ++cell) {
        const int row = cell / 9;
        const int column = cell % 9;
        if (!add_digit(rows[row], grid[cell]) || !add_digit(columns[column], grid[cell]) ||
            !add_digit(boxes[3 * (row / 3) + column / 3], grid[cell]))
            return false;
    }
    for (const auto &cage : cages) {
        int sum = 0, digits = 0;
        for (const int cell : cage.cells) {
            if (!add_digit(digits, grid[cell]))
                return false;
            sum += grid[cell];
        }
        if (sum != cage.sum)
            return false;
    }
    return true;
}
