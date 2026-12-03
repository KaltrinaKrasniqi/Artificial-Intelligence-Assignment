#pragma once
#include <cstdint>
#include <functional>
#include <iosfwd>
#include <random>
#include <string>
#include <vector>

using Ordering = std::vector<int>;
using Bits = std::vector<std::uint64_t>;
struct Graph {
    int n = 0;
    std::vector<std::vector<int>> adjacent;
    std::vector<std::pair<int, int>> edges;
};
struct Point {
    int width = 0, cut = 0;
    Ordering order;
};
struct Submission {
    std::string problem;
    std::vector<Point> points;
};
struct SearchOptions {
    std::string method = "portfolio";
    double seconds = 60;
    std::uint64_t evaluations = 0;
    std::uint32_t seed = 42;
    std::function<void(const std::vector<Point> &, std::uint64_t, double)> checkpoint;
    std::vector<Point> resume;
};
struct Experiment {
    std::vector<Point> front;
    std::uint64_t evaluations = 0;
    double seconds = 0;
    std::uint64_t neural_generations = 0;
};
Graph read_graph(std::istream &input);
std::vector<int> raw_profile(const Graph &graph, const Ordering &order);
std::vector<int> official_profile(const Graph &graph, const Ordering &order);
Ordering greedy_order(const Graph &graph, std::mt19937 &random, bool randomized,
                      int fill_candidates = 1);
std::vector<Point> nondominated(std::vector<Point> points);
std::int64_t hypervolume(const std::vector<Point> &points, int n);
std::vector<Point> select_points(std::vector<Point> points, int n, int maximum = 20);
void write_submission(const std::string &path, const Submission &submission);
Submission read_submission(const std::string &path);
std::int64_t validate_submission(const Graph &graph, Submission &submission);
Experiment run(const Graph &graph, const SearchOptions &options);
