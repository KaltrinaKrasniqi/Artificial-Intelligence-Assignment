#include "torso.hpp"
#include "neural.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <numeric>
#include <sstream>
#include <stdexcept>

namespace {
int checks = 0;
void require(bool value, const char *message) {
    if (!value)
        throw std::runtime_error(message);
    ++checks;
}
template <class Action> void rejects(Action action) {
    bool rejected = false;
    try {
        action();
    } catch (const std::exception &) {
        rejected = true;
    }
    require(rejected, "Invalid input not rejected.");
}
Graph make_graph(int n, const std::vector<std::pair<int, int>> &edges) {
    Graph g;
    g.n = n;
    g.edges = edges;
    g.adjacent.resize(n);
    for (auto [a, b] : edges) {
        g.adjacent[a].push_back(b);
        g.adjacent[b].push_back(a);
    }
    return g;
}
std::vector<int> literal(const Graph &graph, const Ordering &order) {
    std::vector<std::vector<bool>> edges(graph.n, std::vector<bool>(graph.n));
    for (auto [a, b] : graph.edges)
        edges[a][b] = edges[b][a] = true;
    std::vector<int> degrees;
    for (int vertex : order) {
        std::vector<int> neighbors;
        for (int other = 0; other < graph.n; ++other)
            if (edges[vertex][other])
                neighbors.push_back(other);
        degrees.push_back(static_cast<int>(neighbors.size()));
        for (int a : neighbors) {
            edges[a][vertex] = edges[vertex][a] = false;
            for (int b : neighbors)
                if (a != b)
                    edges[a][b] = edges[b][a] = true;
        }
    }
    for (int i = graph.n - 2; i >= 0; --i)
        degrees[i] = std::max(degrees[i], degrees[i + 1]);
    if (degrees[0] > 500)
        std::fill(degrees.begin(), degrees.end(), 501);
    return degrees;
}
std::int64_t grid_hv(const std::vector<Point> &points, int n) {
    std::int64_t area = 0;
    for (int x = 0; x < n; ++x)
        for (int y = 0; y < n; ++y) {
            if (std::any_of(points.begin(), points.end(),
                            [&](const Point &p) { return p.cut <= x && p.width <= y; }))
                ++area;
        }
    return area;
}
} // namespace

int main() {
    try {
        const auto example = make_graph(
            10, {{0, 1}, {0, 2}, {1, 6}, {2, 8}, {3, 8}, {3, 9}, {4, 5}, {4, 6}, {4, 7}});
        require(official_profile(example, {0, 1, 2, 4, 5, 3, 6, 8, 9, 7})[6] == 2,
                "Official example differs.");
        std::mt19937 random(8921);
        {
            Ordering base{0, 1, 2, 4, 5, 3, 6, 8, 9, 7};
            NeuralSearch neural(example, base, random);
            require(neural.ordering(NeuralSearch::Weights{}) == base,
                    "Zero neural residual must preserve the starting ordering.");
            for (int i = 0; i < 48; ++i) {
                auto order = neural.propose(random);
                auto sorted = order;
                std::sort(sorted.begin(), sorted.end());
                Ordering expected(example.n);
                std::iota(expected.begin(), expected.end(), 0);
                require(sorted == expected, "Neural search did not produce a permutation.");
                neural.observe(-double(i % 5));
            }
            require(neural.generations() == 3, "Neural generation accounting differs.");
        }
        for (int trial = 0; trial < 400; ++trial) {
            int n = 2 + random() % 18;
            std::vector<std::pair<int, int>> edges;
            for (int a = 0; a < n; ++a)
                for (int b = a + 1; b < n; ++b)
                    if (b == a + 1 || random() % 4 == 0)
                        edges.emplace_back(a, b);
            auto graph = make_graph(n, edges);
            Ordering order(n);
            std::iota(order.begin(), order.end(), 0);
            std::shuffle(order.begin(), order.end(), random);
            require(official_profile(graph, order) == literal(graph, order),
                    "Fast evaluator differs from literal elimination.");
            auto greedy = greedy_order(graph, random, true);
            auto sorted = greedy;
            std::sort(sorted.begin(), sorted.end());
            Ordering expected(n);
            std::iota(expected.begin(), expected.end(), 0);
            require(sorted == expected, "Greedy output is not a permutation.");
            if (trial < 20) {
                auto fill = greedy_order(graph, random, true, 8);
                require(official_profile(graph, fill) == literal(graph, fill),
                        "Minimum-fill construction disagrees with literal elimination.");
            }
        }
        for (int n : {63, 64, 65, 127, 128, 129}) {
            std::vector<std::pair<int, int>> edges;
            for (int a = 0; a < n; ++a)
                for (int b = a + 1; b < n; ++b)
                    if (b == a + 1 || random() % 12 == 0)
                        edges.emplace_back(a, b);
            auto graph = make_graph(n, edges);
            Ordering permutation(n);
            std::iota(permutation.begin(), permutation.end(), 0);
            std::shuffle(permutation.begin(), permutation.end(), random);
            require(official_profile(graph, permutation) == literal(graph, permutation),
                    "Evaluator failed across a 64-bit word boundary.");
        }
        std::vector<std::pair<int, int>> clique;
        for (int a = 0; a < 502; ++a)
            for (int b = a + 1; b < 502; ++b)
                clique.emplace_back(a, b);
        auto dense = make_graph(502, clique);
        Ordering order(502);
        std::iota(order.begin(), order.end(), 0);
        require(raw_profile(dense, order).back() == 0 &&
                    official_profile(dense, order).back() == 501,
                "Whole-permutation penalty was not applied before the threshold.");
        for (int trial = 0; trial < 80; ++trial) {
            std::vector<Point> points;
            for (int i = 0; i < 8; ++i)
                points.push_back(
                    {static_cast<int>(random() % 20), static_cast<int>(random() % 20), {}});
            require(hypervolume(points, 20) == grid_hv(points, 20),
                    "Hypervolume differs from independent grid area.");
            int k = 1 + random() % 4;
            std::int64_t best = 0;
            for (int mask = 1; mask < 256; ++mask) {
                if (__builtin_popcount(static_cast<unsigned>(mask)) > k)
                    continue;
                std::vector<Point> subset;
                for (int i = 0; i < 8; ++i)
                    if (mask & (1 << i))
                        subset.push_back(points[i]);
                best = std::max(best, grid_hv(subset, 20));
            }
            auto selected = select_points(points, 20, k);
            require(selected.size() <= static_cast<std::size_t>(k) &&
                        hypervolume(selected, 20) == best,
                    "Bounded subset selection is not optimal.");
        }
        for (const std::string method :
             {"greedy", "hill", "anneal", "evolution", "neuro", "portfolio"}) {
            SearchOptions options;
            options.method = method;
            options.seconds = 2;
            options.evaluations = 30;
            options.seed = 37;
            auto first = run(example, options);
            auto second = run(example, options);
            require(first.evaluations == 30 && second.evaluations == 30,
                    "Evaluation budget differs.");
            require(hypervolume(first.front, 10) == hypervolume(second.front, 10),
                    "Fixed-seed evaluation-budget run is not reproducible.");
            require(first.front.size() <= 20 && !first.front.empty(),
                    "Invalid output point count.");
            for (const auto &point : first.front)
                require(point.width == literal(example, point.order)[point.cut],
                        "Archived width is incorrect.");
            options.resume = first.front;
            auto resumed = run(example, options);
            require(hypervolume(resumed.front, 10) >= hypervolume(first.front, 10),
                    "Resuming lost an archived result.");
        }
        {
            SearchOptions options;
            options.method = "anneal";
            options.seconds = 5;
            options.evaluations = 3001;
            auto focused = run(example, options);
            require(focused.evaluations == options.evaluations,
                    "Focused annealing exceeded its evaluation budget.");
            for (const auto &point : focused.front)
                require(point.width == literal(example, point.order)[point.cut],
                        "Focused annealing archived an incorrect objective.");
        }
        rejects([&] { official_profile(example, Ordering(10, 0)); });
        rejects([&] { official_profile(example, {0, 1}); });
        for (const std::string input : {"", "0 0", "-1 2", "0 2", "0 1 extra"})
            rejects([&] {
                std::istringstream stream(input);
                read_graph(stream);
            });
        auto directory = std::filesystem::temp_directory_path();
        auto path = (directory /
                     ("esa-torso-native-" +
                      std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) +
                      ".json"))
                        .string();
        auto tiny = make_graph(1357, {});
        for (int v = 1; v < tiny.n; ++v) {
            tiny.edges.emplace_back(v - 1, v);
            tiny.adjacent[v - 1].push_back(v);
            tiny.adjacent[v].push_back(v - 1);
        }
        Ordering natural(tiny.n);
        std::iota(natural.begin(), natural.end(), 0);
        Submission submission{"small-graph", {{1, 0, natural}, {0, 1356, natural}}};
        write_submission(path, submission);
        auto decoded = read_submission(path);
        require(validate_submission(tiny, decoded) == -hypervolume(submission.points, tiny.n),
                "Submission round trip changed score.");
        decoded.points[0].cut = -1;
        rejects([&] { validate_submission(tiny, decoded); });
        decoded = read_submission(path);
        decoded.problem = "large-graph";
        rejects([&] { validate_submission(tiny, decoded); });
        submission.points.resize(21, submission.points[0]);
        rejects([&] { write_submission(path, submission); });
        std::filesystem::remove(path);
        std::cout << "All " << checks << " native C++ checks passed.\n";
    } catch (const std::exception &error) {
        std::cerr << "Test failure: " << error.what() << '\n';
        return 1;
    }
}
