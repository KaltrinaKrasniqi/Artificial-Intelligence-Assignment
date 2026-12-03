#include "torso.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <limits>
#include <numeric>
#include <queue>
#include <stdexcept>

namespace {
struct Candidate {
    Ordering order;
    std::vector<int> raw;
    double quality = 0;
};

double quality(const std::vector<int> &profile) {
    const int n = static_cast<int>(profile.size());
    double area = 0;
    for (int width : profile)
        area += n - width;
    if (profile[0] > 500)
        return -double(n) * n - double(profile[0] - 500) * n + area / (double(n) * n);
    return area;
}

Ordering perturb(const Candidate &current, std::mt19937 &random, int kind) {
    auto order = current.order;
    const int n = static_cast<int>(order.size());
    int a = random() % n, b = random() % n;
    while (a == b)
        b = random() % n;
    if (kind == 0) {
        b = (a + 1) % n;
        std::swap(order[a], order[b]);
    } else if (kind == 1)
        std::swap(order[a], order[b]);
    else {
        int t = random() % n;
        int width = current.raw[t];
        int bottleneck = t;
        while (bottleneck + 1 < n && current.raw[bottleneck + 1] == width)
            ++bottleneck;
        a = bottleneck;
        b = a ? static_cast<int>(random() % a) : b;
        if (kind == 2)
            std::swap(order[a], order[b]);
        else {
            int vertex = order[a];
            order.erase(order.begin() + a);
            order.insert(order.begin() + b, vertex);
        }
    }
    return order;
}

Ordering crossover(const Ordering &a, const Ordering &b, std::mt19937 &random) {
    const int n = static_cast<int>(a.size());
    int left = random() % n, right = random() % n;
    if (left > right)
        std::swap(left, right);
    Ordering child(n, -1);
    std::vector<bool> used(n);
    for (int i = left; i <= right; ++i) {
        child[i] = a[i];
        used[a[i]] = true;
    }
    int index = 0;
    for (int v : b) {
        if (!used[v]) {
            while (child[index] != -1)
                ++index;
            child[index] = v;
        }
    }
    return child;
}

struct Policy {
    std::array<double, 40> weights{};
};
struct Features {
    std::vector<std::array<double, 4>> self, neighbor;
};
Features policy_features(const Graph &graph, const Ordering &base) {
    std::vector<int> rank(graph.n), degree(graph.n), core(graph.n);
    std::vector<bool> removed(graph.n);
    using Entry = std::pair<int, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> heap;
    for (int i = 0; i < graph.n; ++i) {
        rank[base[i]] = i;
        degree[i] = static_cast<int>(graph.adjacent[i].size());
        heap.emplace(degree[i], i);
    }
    while (!heap.empty()) {
        auto [d, v] = heap.top();
        heap.pop();
        if (removed[v] || degree[v] != d)
            continue;
        removed[v] = true;
        core[v] = d;
        for (int u : graph.adjacent[v])
            if (!removed[u] && degree[u] > d) {
                --degree[u];
                heap.emplace(degree[u], u);
            }
    }
    double maximum = 1;
    for (const auto &neighbors : graph.adjacent)
        maximum = std::max(maximum, std::log1p(double(neighbors.size())));
    const int max_core = std::max(1, *std::max_element(core.begin(), core.end()));
    Features features;
    features.self.resize(graph.n);
    features.neighbor.resize(graph.n);
    for (int v = 0; v < graph.n; ++v) {
        double neighbor_degree = 0;
        for (int u : graph.adjacent[v])
            neighbor_degree += std::log1p(double(graph.adjacent[u].size())) / maximum;
        features.self[v] = {double(rank[v]) / graph.n,
                            std::log1p(double(graph.adjacent[v].size())) / maximum,
                            neighbor_degree / std::max<std::size_t>(1, graph.adjacent[v].size()),
                            double(core[v]) / max_core};
    }
    for (int v = 0; v < graph.n; ++v)
        for (int u : graph.adjacent[v])
            for (int j = 0; j < 4; ++j)
                features.neighbor[v][j] +=
                    features.self[u][j] / std::max<std::size_t>(1, graph.adjacent[v].size());
    return features;
}
Ordering policy_order(const Features &features, const Policy &policy) {
    const int n = static_cast<int>(features.self.size());
    std::vector<double> scores(n);
    for (int v = 0; v < n; ++v) {
        double score = features.self[v][0];
        for (int hidden = 0; hidden < 4; ++hidden) {
            double value = policy.weights[hidden * 9 + 8];
            for (int j = 0; j < 4; ++j)
                value += policy.weights[hidden * 9 + j] * features.self[v][j] +
                         policy.weights[hidden * 9 + 4 + j] * features.neighbor[v][j];
            score += policy.weights[36 + hidden] * std::tanh(value);
        }
        scores[v] = score;
    }
    Ordering order(n);
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        return scores[a] != scores[b] ? scores[a] < scores[b] : a < b;
    });
    return order;
}
} // namespace

Experiment run(const Graph &graph, const SearchOptions &options) {
    if (graph.n < 2 || options.seconds <= 0 || !std::isfinite(options.seconds))
        throw std::runtime_error("Positive finite search time and at least two vertices required.");
    if (options.method != "greedy" && options.method != "hill" && options.method != "anneal" &&
        options.method != "evolution" && options.method != "neuro" && options.method != "portfolio")
        throw std::runtime_error("Unknown search method.");
    using Clock = std::chrono::steady_clock;
    auto start = Clock::now();
    const auto elapsed = [&] {
        return std::chrono::duration<double>(Clock::now() - start).count();
    };
    std::mt19937 random(options.seed);
    std::uniform_real_distribution<double> chance(0, 1);
    std::normal_distribution<double> normal(0, 1);
    std::array<Point, 502> best;
    std::array<bool, 502> present{};
    Experiment result;
    const auto offer = [&](const Ordering &order, const std::vector<int> &raw) {
        int previous = -1;
        for (int cut = 0; cut < graph.n; ++cut) {
            int width = raw[0] > 500 ? 501 : raw[cut];
            if (width == previous)
                continue;
            previous = width;
            if (!present[width] || cut < best[width].cut) {
                present[width] = true;
                best[width] = {width, cut, order};
            }
        }
    };
    const auto front = [&] {
        std::vector<Point> points;
        for (int w = 0; w <= 501; ++w)
            if (present[w])
                points.push_back(best[w]);
        return nondominated(std::move(points));
    };
    const auto evaluate = [&](Ordering order) {
        Candidate c;
        c.order = std::move(order);
        c.raw = raw_profile(graph, c.order);
        c.quality = quality(c.raw);
        ++result.evaluations;
        offer(c.order, c.raw);
        return c;
    };
    Candidate resumed_best;
    resumed_best.quality = -std::numeric_limits<double>::infinity();
    for (const auto &point : options.resume) {
        if (point.cut < 0 || point.cut >= graph.n)
            throw std::runtime_error("Invalid resume threshold.");
        auto raw = raw_profile(graph, point.order);
        offer(point.order, raw);
        if (quality(raw) > resumed_best.quality)
            resumed_best = {point.order, raw, quality(raw)};
    }
    Candidate current = evaluate(greedy_order(graph, random, false));
    Candidate champion = current;
    if (resumed_best.quality > champion.quality)
        current = champion = std::move(resumed_best);
    const Ordering base = current.order;
    const auto features = policy_features(graph, base);
    std::vector<Candidate> population{current};
    Policy policy, paired_base;
    std::array<double, 40> direction{};
    bool negative_pair = false;
    double mutation_scale = 0.15;
    int policy_trials = 0, policy_successes = 0;
    std::array<double, 4> operator_credit{1, 1, 1, 1};
    double loss_sum = 0;
    int loss_count = 0;

    double policy_quality = current.quality;
    double temperature = std::max(1.0, graph.n * 0.5);
    std::uint64_t stale = 0, iteration = 0;
    double checkpoint_time = -1;
    const auto checkpoint = [&] {
        if (options.checkpoint)
            options.checkpoint(select_points(front(), graph.n), result.evaluations, elapsed());
    };
    checkpoint();
    checkpoint_time = elapsed();
    while (elapsed() < options.seconds &&
           (!options.evaluations || result.evaluations < options.evaluations)) {
        ++iteration;
        std::string method = options.method;
        if (method == "portfolio") {
            const std::array<std::string, 4> methods{"hill", "anneal", "evolution", "neuro"};
            method = methods[static_cast<int>(elapsed() / 30) % 4];
        }
        Candidate proposal;
        bool restart = stale > 1500;
        if (method == "greedy" || restart) {
            proposal = evaluate(greedy_order(graph, random, true));
            stale = 0;
        } else if (method == "evolution" && population.size() > 1) {
            const auto tournament = [&] {
                int a = random() % population.size(), b = random() % population.size();
                return population[a].quality >= population[b].quality ? a : b;
            };
            int a = tournament(), b = tournament();
            if (a == b)
                b = (a + 1) % population.size();
            auto child = crossover(population[a].order, population[b].order, random);
            Candidate temporary;
            temporary.order = std::move(child);
            temporary.raw = population[a].raw;
            proposal = evaluate(perturb(temporary, random, 1));
        } else if (method == "neuro") {
            if (!negative_pair) {
                paired_base = policy;
                for (auto &delta : direction)
                    delta = mutation_scale * normal(random);
            }
            Policy child = paired_base;
            for (std::size_t i = 0; i < child.weights.size(); ++i)
                child.weights[i] += (negative_pair ? -1 : 1) * direction[i];
            negative_pair = !negative_pair;
            proposal = evaluate(policy_order(features, child));
            ++policy_trials;
            if (proposal.quality > policy_quality) {
                policy = child;
                policy_quality = proposal.quality;
                ++policy_successes;
            }
            if (policy_trials == 100) {
                mutation_scale =
                    std::clamp(mutation_scale * (policy_successes > 20 ? 1.15 : 0.85), 0.01, 2.0);
                policy_trials = policy_successes = 0;
            }
        } else {
            std::array<double, 4> weights;
            for (int i = 0; i < 4; ++i)
                weights[i] = operator_credit[i] + 0.05;
            std::discrete_distribution<int> select(weights.begin(), weights.end());
            int kind = select(random);
            proposal = evaluate(perturb(current, random, kind));
            operator_credit[kind] = 0.98 * operator_credit[kind] +
                                    0.02 * (proposal.quality > current.quality ? 1.0 : 0.0);
        }
        if (proposal.quality > champion.quality) {
            champion = proposal;
            stale = 0;
        } else
            ++stale;
        const double delta = proposal.quality - current.quality;
        if (delta < 0 && current.raw[0] <= 500 && proposal.raw[0] <= 500 && loss_count < 200) {
            loss_sum -= delta;
            ++loss_count;
            temperature = std::max(1.0, loss_sum / loss_count / -std::log(0.1));
        }
        const double progress = std::fmod(elapsed(), 30.0) / 30;
        const double cooling = std::max(0.05, temperature * std::pow(0.002, progress));
        if (delta >= 0 || restart || method == "greedy" ||
            (method == "anneal" && chance(random) < std::exp(delta / cooling)))
            current = proposal;
        const bool duplicate =
            std::any_of(population.begin(), population.end(),
                        [&](const auto &c) { return c.order == proposal.order; });
        if (!duplicate) {
            if (population.size() < 16)
                population.push_back(proposal);
            else {
                auto worst = std::min_element(
                    population.begin(), population.end(),
                    [](const auto &a, const auto &b) { return a.quality < b.quality; });
                if (proposal.quality > worst->quality || chance(random) < 0.02)
                    *worst = proposal;
            }
        }
        if (iteration % 2000 == 0 && method == "hill")
            current = champion;
        if (elapsed() - checkpoint_time >= 30) {
            checkpoint();
            checkpoint_time = elapsed();
        }
    }
    result.front = select_points(front(), graph.n);
    result.seconds = elapsed();
    checkpoint();
    return result;
}
