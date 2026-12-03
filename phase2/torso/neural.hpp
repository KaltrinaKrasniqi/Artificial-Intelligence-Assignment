#pragma once
#include "torso.hpp"
#include <array>

class NeuralSearch {
  public:
    static constexpr int hidden = 6;
    static constexpr int feature_count = 8;
    static constexpr int first_count = hidden * (2 * feature_count + 1);
    static constexpr int output_offset = first_count + hidden * (2 * hidden + 1);
    static constexpr int direct_offset = output_offset + hidden;
    static constexpr int dimensions = direct_offset + feature_count;
    using Weights = std::array<double, dimensions>;
    NeuralSearch(const Graph &graph, const Ordering &base, std::mt19937 &random);
    Ordering propose(std::mt19937 &random);
    void observe(double fitness);
    Ordering ordering(const Weights &weights) const;
    std::uint64_t generations() const {
        return generation;
    }

  private:
    const Graph &graph;
    std::vector<std::array<double, feature_count>> features, neighbors;
    std::vector<double> ranks;
    Weights center{};
    std::array<Weights, 8> directions{};
    std::array<double, 16> fitness{};
    int member = 0;
    std::uint64_t generation = 0;
    double sigma = 0.03;
};
