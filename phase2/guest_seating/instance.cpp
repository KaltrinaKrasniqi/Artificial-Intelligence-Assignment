#include "guest_seating.hpp"

#include <algorithm>
#include <iomanip>
#include <istream>
#include <set>
#include <stdexcept>

namespace {
bool take(std::istream &input, char token) {
    input >> std::ws;
    if (input.peek() != token) {
        return false;
    }
    input.get();
    return true;
}

void expect(std::istream &input, char token) {
    if (!take(input, token)) {
        throw std::runtime_error(std::string("Expected '") + token + "'.");
    }
}

std::string read_string(std::istream &input) {
    input >> std::ws;
    std::string value;
    if (input.peek() != '"' || !(input >> std::quoted(value))) {
        throw std::runtime_error("Expected a quoted string.");
    }
    return value;
}

int guest_id(std::istream &input) {
    input >> std::ws;
    if (input.peek() < '1' || input.peek() > '9') {
        throw std::runtime_error("Guest IDs must be integers from 1 to 100.");
    }
    int id = 0;
    if (!(input >> id) || id > 100) {
        throw std::runtime_error("Guest IDs must be integers from 1 to 100.");
    }
    return id;
}

std::vector<std::pair<int, int>> read_pairs(std::istream &input) {
    std::set<std::pair<int, int>> pairs;
    expect(input, '[');
    if (!take(input, ']')) {
        do {
            expect(input, '[');
            auto first = guest_id(input);
            expect(input, ',');
            auto second = guest_id(input);
            expect(input, ']');
            if (first > second) {
                std::swap(first, second);
            }
            pairs.emplace(first, second);
        } while (take(input, ','));
        expect(input, ']');
    }
    return {pairs.begin(), pairs.end()};
}
} // namespace

SeatingInstance read_instance(std::istream &input) {
    if (input.peek() == 0xEF) {
        if (input.get() != 0xEF || input.get() != 0xBB || input.get() != 0xBF) {
            throw std::runtime_error("Invalid UTF-8 marker.");
        }
    }
    SeatingInstance instance;
    std::set<std::string> keys;
    expect(input, '{');
    do {
        const auto key = read_string(input);
        expect(input, ':');
        if (!keys.insert(key).second) {
            throw std::runtime_error("Duplicate field: " + key);
        }
        if (key == "categories") {
            instance.categories = read_string(input);
        } else if (key == "together") {
            instance.together = read_pairs(input);
        } else if (key == "apart") {
            instance.apart = read_pairs(input);
        } else {
            throw std::runtime_error("Unknown field: " + key);
        }
    } while (take(input, ','));
    expect(input, '}');
    input >> std::ws;
    if (input.peek() != std::char_traits<char>::eof() || keys.size() != 3) {
        throw std::runtime_error("Expected categories, together and apart.");
    }
    if (instance.categories.size() != 100 ||
        instance.categories.find_first_not_of("FM") != std::string::npos) {
        throw std::runtime_error("categories must contain exactly 100 F or M characters.");
    }
    return instance;
}
