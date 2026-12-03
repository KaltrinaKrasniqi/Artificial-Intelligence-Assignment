#include "torso.hpp"
#include <algorithm>
#include <istream>
#include <limits>
#include <numeric>
#include <queue>
#include <sstream>
#include <stdexcept>
#include <tuple>

Graph read_graph(std::istream &input) {
    Graph graph;
    std::string line;
    while (std::getline(input, line)) {
        std::istringstream fields(line.substr(0, line.find('#')));
        fields >> std::ws;
        if (fields.eof())
            continue;
        int a, b;
        char extra;
        if (!(fields >> a >> b) || a < 0 || b < 0 || a == b || (fields >> extra)) {
            throw std::runtime_error("Expected distinct nonnegative vertex IDs per edge.");
        }
        if (a > b)
            std::swap(a, b);
        if (b == std::numeric_limits<int>::max())
            throw std::runtime_error("Vertex ID too large.");
        graph.edges.emplace_back(a, b);
        graph.n = std::max(graph.n, b + 1);
    }
    if (input.bad() || graph.edges.empty())
        throw std::runtime_error("Cannot read graph edges.");
    std::sort(graph.edges.begin(), graph.edges.end());
    graph.edges.erase(std::unique(graph.edges.begin(), graph.edges.end()), graph.edges.end());
    graph.adjacent.resize(graph.n);
    for (auto [a, b] : graph.edges) {
        graph.adjacent[a].push_back(b);
        graph.adjacent[b].push_back(a);
    }
    std::vector<bool> seen(graph.n);
    std::vector<int> pending{0};
    seen[0] = true;
    for (std::size_t i = 0; i < pending.size(); ++i) {
        for (int v : graph.adjacent[pending[i]]) {
            if (!seen[v]) {
                seen[v] = true;
                pending.push_back(v);
            }
        }
    }
    if (pending.size() != static_cast<std::size_t>(graph.n))
        throw std::runtime_error("Graph must be connected with IDs 0..n-1.");
    return graph;
}

namespace {
int bit_count(const Bits &bits) {
    int total = 0;
    for (auto word : bits)
        total += __builtin_popcountll(word);
    return total;
}
} // namespace

std::vector<int> raw_profile(const Graph &graph, const Ordering &order) {
    if (graph.n < 1)
        throw std::runtime_error("Empty graph.");
    if (order.size() != static_cast<std::size_t>(graph.n))
        throw std::runtime_error("Wrong permutation length.");
    std::vector<int> position(graph.n, -1);
    for (int i = 0; i < graph.n; ++i) {
        int v = order[i];
        if (v < 0 || v >= graph.n || position[v] != -1)
            throw std::runtime_error("Invalid vertex permutation.");
        position[v] = i;
    }
    const int words = (graph.n + 63) / 64;
    std::vector<Bits> higher(graph.n, Bits(words));
    for (auto [u, v] : graph.edges) {
        int a = position[u], b = position[v];
        if (a > b)
            std::swap(a, b);
        higher[a][b / 64] |= std::uint64_t(1) << (b % 64);
    }
    std::vector<int> degree(graph.n);
    for (int i = 0; i < graph.n; ++i) {
        degree[i] = bit_count(higher[i]);
        int parent = -1;
        for (int w = 0; w < words; ++w) {
            if (higher[i][w]) {
                parent = w * 64 + __builtin_ctzll(higher[i][w]);
                break;
            }
        }
        if (parent != -1) {
            for (int w = parent / 64; w < words; ++w)
                higher[parent][w] |= higher[i][w];
            higher[parent][parent / 64] &= ~(std::uint64_t(1) << (parent % 64));
        }
    }
    for (int i = graph.n - 2; i >= 0; --i)
        degree[i] = std::max(degree[i], degree[i + 1]);
    return degree;
}

std::vector<int> official_profile(const Graph &graph, const Ordering &order) {
    auto profile = raw_profile(graph, order);
    if (profile[0] > 500)
        std::fill(profile.begin(), profile.end(), 501);
    return profile;
}

Ordering greedy_order(const Graph &graph, std::mt19937 &random, bool randomized,
                      int fill_candidates) {
    if (fill_candidates < 1 || fill_candidates > 32)
        throw std::runtime_error("Use between 1 and 32 fill candidates.");
    const int words = (graph.n + 63) / 64;
    std::vector<Bits> adjacency(graph.n, Bits(words));
    for (auto [a, b] : graph.edges) {
        adjacency[a][b / 64] |= std::uint64_t(1) << (b % 64);
        adjacency[b][a / 64] |= std::uint64_t(1) << (a % 64);
    }
    using Entry = std::tuple<int, std::uint32_t, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> heap;
    std::vector<int> degree(graph.n);
    std::vector<std::uint32_t> priority(graph.n);
    std::vector<bool> removed(graph.n);
    for (int v = 0; v < graph.n; ++v) {
        degree[v] = static_cast<int>(graph.adjacent[v].size());
        priority[v] = randomized ? random() : static_cast<std::uint32_t>(v);
        heap.emplace(degree[v], priority[v], v);
    }
    Ordering order;
    while (order.size() < static_cast<std::size_t>(graph.n)) {
        std::vector<Entry> choices;
        while (!heap.empty() && choices.size() < static_cast<std::size_t>(fill_candidates)) {
            auto entry = heap.top();
            heap.pop();
            auto [d, p, v] = entry;
            if (removed[v] || degree[v] != d ||
                std::find(choices.begin(), choices.end(), entry) != choices.end())
                continue;
            choices.push_back(entry);
        }
        std::size_t chosen = 0;
        std::int64_t least_fill = std::numeric_limits<std::int64_t>::max();
        for (std::size_t i = 0; choices.size() > 1 && i < choices.size(); ++i) {
            const auto [d, p, v] = choices[i];
            std::int64_t fill = 0;
            for (int word = 0; word < words; ++word) {
                auto bits = adjacency[v][word];
                while (bits) {
                    int u = word * 64 + __builtin_ctzll(bits);
                    bits &= bits - 1;
                    int shared = 0;
                    for (int w = 0; w < words; ++w)
                        shared += __builtin_popcountll(adjacency[v][w] & adjacency[u][w]);
                    fill += d - 1 - shared;
                }
            }
            if (fill < least_fill) {
                least_fill = fill;
                chosen = i;
            }
        }
        for (std::size_t i = 0; i < choices.size(); ++i)
            if (i != chosen)
                heap.push(choices[i]);
        auto [d, p, v] = choices.at(chosen);
        removed[v] = true;
        order.push_back(v);
        auto neighbors = adjacency[v];
        for (int w = 0; w < words; ++w) {
            auto bits = neighbors[w];
            while (bits) {
                int u = w * 64 + __builtin_ctzll(bits);
                bits &= bits - 1;
                for (int j = 0; j < words; ++j)
                    adjacency[u][j] |= neighbors[j];
                adjacency[u][u / 64] &= ~(std::uint64_t(1) << (u % 64));
                adjacency[u][v / 64] &= ~(std::uint64_t(1) << (v % 64));
                degree[u] = bit_count(adjacency[u]);
                heap.emplace(degree[u], priority[u], u);
            }
        }
        std::fill(adjacency[v].begin(), adjacency[v].end(), 0);
    }
    return order;
}
