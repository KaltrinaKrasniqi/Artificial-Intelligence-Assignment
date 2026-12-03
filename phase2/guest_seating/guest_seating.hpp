#pragma once
#include <iosfwd>
#include <string>
#include <utility>
#include <vector>

struct SeatingInstance {
    std::string categories;
    std::vector<std::pair<int, int>> together;
    std::vector<std::pair<int, int>> apart;
};

struct Formula {
    int variables = 1000;
    std::vector<std::vector<int>> clauses;
    std::string contradiction;
    void at_most(const std::vector<int>& inputs, int bound);
    void write(std::ostream &output) const;
};

SeatingInstance read_instance(std::istream &input);
Formula encode(const SeatingInstance &instance, bool symmetry = true, bool precheck = true);
