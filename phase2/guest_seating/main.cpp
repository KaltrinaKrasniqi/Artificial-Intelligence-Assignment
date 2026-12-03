#include "guest_seating.hpp"
#include <fstream>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string_view>

int main(int argc, char **argv) {
    try {
        if (argc < 3 || argc > 5) {
            throw std::runtime_error(
                "Usage: guest_seating input.json output.cnf [--no-symmetry] [--no-precheck]");
        }
        bool symmetry = true, precheck = true;
        for (int i = 3; i < argc; ++i) {
            const std::string_view flag = argv[i];
            if (flag == "--no-symmetry") {
                symmetry = false;
            } else if (flag == "--no-precheck") {
                precheck = false;
            } else {
                throw std::runtime_error("Unknown option.");
            }
        }
        if (std::filesystem::weakly_canonical(argv[1]) ==
            std::filesystem::weakly_canonical(argv[2])) {
            throw std::runtime_error("Input and output paths must differ.");
        }
        std::ifstream input(argv[1], std::ios::binary);
        if (!input) {
            throw std::runtime_error("Could not open the instance file.");
        }
        const auto formula = encode(read_instance(input), symmetry, precheck);
        input.close();
        std::ofstream output(argv[2], std::ios::binary);
        if (!output) {
            throw std::runtime_error("Could not open the DIMACS output file.");
        }
        formula.write(output);
        output.close();
        if (!output) {
            throw std::runtime_error("Could not finish writing the DIMACS file.");
        }
        std::cout << "Wrote " << formula.variables << " variables and " << formula.clauses.size()
                  << " clauses to " << argv[2] << '\n';
        if (!formula.contradiction.empty()) {
            std::cout << "Proven UNSAT: " << formula.contradiction << '\n';
        }
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
