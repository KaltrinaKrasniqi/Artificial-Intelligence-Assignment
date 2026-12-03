#include "neural.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <queue>

NeuralSearch::NeuralSearch(const Graph &g, const Ordering &base, std::mt19937 &random)
    : graph(g), features(g.n), neighbors(g.n), ranks(g.n) {
    std::vector<int> degree(g.n), core(g.n), position(g.n);
    std::vector<bool> removed(g.n);
    using Entry = std::pair<int, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> heap;
    for (int i = 0; i < g.n; ++i) {
        ranks[base[i]] = double(i) / g.n;
        position[base[i]] = i;
        degree[i] = static_cast<int>(g.adjacent[i].size());
        heap.emplace(degree[i], i);
    }
    while (!heap.empty()) {
        auto [d, v] = heap.top();
        heap.pop();
        if (removed[v] || degree[v] != d)
            continue;
        removed[v] = true;
        core[v] = d;
        for (int u : g.adjacent[v])
            if (!removed[u] && degree[u] > d) {
                --degree[u];
                heap.emplace(degree[u], u);
            }
    }
    const int words = (g.n + 63) / 64;
    std::vector<Bits> adjacency(g.n, Bits(words));
    for (auto [a, b] : g.edges) {
        adjacency[a][b / 64] |= std::uint64_t(1) << (b % 64);
        adjacency[b][a / 64] |= std::uint64_t(1) << (a % 64);
    }
    const auto distances = [&](int start) {
        std::vector<int> distance(g.n, -1), pending{start};
        distance[start] = 0;
        for (std::size_t i = 0; i < pending.size(); ++i)
            for (int u : g.adjacent[pending[i]])
                if (distance[u] < 0) {
                    distance[u] = distance[pending[i]] + 1;
                    pending.push_back(u);
                }
        return distance;
    };
    auto initial = distances(0);
    auto from_a = distances(std::max_element(initial.begin(), initial.end()) - initial.begin());
    auto from_b = distances(std::max_element(from_a.begin(), from_a.end()) - from_a.begin());
    for (int v = 0; v < g.n; ++v) {
        double neighbor_degree = 0, triangles_twice = 0, later = 0;
        const double d = g.adjacent[v].size();
        for (int u : g.adjacent[v]) {
            neighbor_degree += std::log1p(double(g.adjacent[u].size()));
            later += position[u] > position[v];
            for (int w = 0; w < words; ++w)
                triangles_twice += __builtin_popcountll(adjacency[v][w] & adjacency[u][w]);
        }
        features[v] = {std::log1p(d),
                       double(core[v]),
                       neighbor_degree / std::max(1.0, d),
                       ranks[v],
                       d > 1 ? triangles_twice / (d * (d - 1)) : 0,
                       later / std::max(1.0, d),
                       double(from_a[v]),
                       double(from_b[v])};
    }
    for (int j = 0; j < feature_count; ++j) {
        double mean = 0, variance = 0;
        for (const auto &x : features)
            mean += x[j] / g.n;
        for (const auto &x : features)
            variance += (x[j] - mean) * (x[j] - mean) / g.n;
        const double scale = std::max(1e-9, std::sqrt(variance));
        for (auto &x : features)
            x[j] = (x[j] - mean) / scale;
    }
    for (int v = 0; v < g.n; ++v)
        for (int u : g.adjacent[v])
            for (int j = 0; j < feature_count; ++j)
                neighbors[v][j] += features[u][j] / std::max<std::size_t>(1, g.adjacent[v].size());
    std::normal_distribution<double> normal(0, 0.25);
    for (int i = 0; i < output_offset; ++i)
        center[i] = normal(random);
}

Ordering NeuralSearch::ordering(const Weights &weights) const {
    std::vector<std::array<double, hidden>> first(graph.n), mean(graph.n);
    for (int v = 0; v < graph.n; ++v)
        for (int h = 0; h < hidden; ++h) {
            double value = weights[h * (2 * feature_count + 1) + 2 * feature_count];
            for (int j = 0; j < feature_count; ++j)
                value += weights[h * (2 * feature_count + 1) + j] * features[v][j] +
                         weights[h * (2 * feature_count + 1) + feature_count + j] * neighbors[v][j];
            first[v][h] = std::tanh(value);
        }
    for (int v = 0; v < graph.n; ++v)
        for (int u : graph.adjacent[v])
            for (int h = 0; h < hidden; ++h)
                mean[v][h] += first[u][h] / std::max<std::size_t>(1, graph.adjacent[v].size());
    std::vector<double> scores = ranks;
    for (int v = 0; v < graph.n; ++v) {
        for (int j = 0; j < feature_count; ++j)
            scores[v] += weights[direct_offset + j] * features[v][j];
        for (int h = 0; h < hidden; ++h) {
            double value = weights[first_count + h * (2 * hidden + 1) + 2 * hidden];
            for (int j = 0; j < hidden; ++j)
                value += weights[first_count + h * (2 * hidden + 1) + j] * first[v][j] +
                         weights[first_count + h * (2 * hidden + 1) + hidden + j] * mean[v][j];
            scores[v] += weights[output_offset + h] * std::tanh(value);
        }
    }
    Ordering order(graph.n);
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        return scores[a] != scores[b] ? scores[a] < scores[b] : a < b;
    });
    return order;
}

Ordering NeuralSearch::propose(std::mt19937 &random) {
    if (member == 0) {
        std::normal_distribution<double> normal(0, 1);
        for (auto &direction : directions)
            for (auto &value : direction)
                value = normal(random);
    }
    auto weights = center;
    const double sign = member < 8 ? 1 : -1;
    for (int j = 0; j < dimensions; ++j)
        weights[j] += sign * sigma * directions[member % 8][j];
    return ordering(weights);
}

void NeuralSearch::observe(double value) {
    fitness[member++] = value;
    if (member != 16)
        return;
    std::array<int, 16> sorted;
    std::iota(sorted.begin(), sorted.end(), 0);
    std::stable_sort(sorted.begin(), sorted.end(),
                     [&](int a, int b) { return fitness[a] < fitness[b]; });
    std::array<double, 16> rank{};
    for (int begin = 0; begin < 16;) {
        int end = begin + 1;
        while (end < 16 && fitness[sorted[end]] == fitness[sorted[begin]])
            ++end;
        for (int i = begin; i < end; ++i)
            rank[sorted[i]] = double(begin + end - 1) / 30 - 0.5;
        begin = end;
    }
    for (int j = 0; j < dimensions; ++j) {
        double direction = 0;
        for (int i = 0; i < 8; ++i)
            direction += (rank[i] - rank[i + 8]) * directions[i][j];
        center[j] = std::clamp(center[j] + 0.008 * direction / (8 * sigma), -5.0, 5.0);
    }
    member = 0;
    ++generation;
}
