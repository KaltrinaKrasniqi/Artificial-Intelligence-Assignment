#include "torso.hpp"
#include "neural.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <limits>
#include <memory>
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
    std::vector<Candidate> population{current};
    const int starts =
        options.evaluations ? std::min<std::uint64_t>(16, options.evaluations / 5) : 16;
    for (int i = 0; i < starts && (options.evaluations || elapsed() < options.seconds * 0.08);
         ++i) {
        auto seed = evaluate(greedy_order(graph, random, true, i % 4 == 0 ? 8 : 1));
        if (seed.quality > champion.quality)
            current = champion = seed;
        if (population.size() < 16 &&
            std::none_of(population.begin(), population.end(),
                         [&](const auto &candidate) { return candidate.order == seed.order; }))
            population.push_back(std::move(seed));
    }
    std::unique_ptr<NeuralSearch> neural;
    if (options.method == "neuro" || options.method == "portfolio")
        neural = std::make_unique<NeuralSearch>(graph, champion.order, random);
    Candidate neural_elite = champion;
    double neural_gain = -1;
    std::uint64_t reference_generation = std::numeric_limits<std::uint64_t>::max();
    std::vector<int> neural_reference(graph.n);
    std::array<double, 4> operator_credit{1, 1, 1, 1};
    double loss_sum = 0;
    int loss_count = 0;
    std::string previous_method;
    int focus_width = -1;
    std::uint64_t local_steps = 0;
    const auto local_quality = [&](const Candidate &candidate) {
        if (focus_width < 0 || candidate.raw[0] > 500)
            return candidate.quality;
        auto position = std::find_if(candidate.raw.begin(), candidate.raw.end(),
                                     [&](int width) { return width <= focus_width; });
        const auto cut = std::distance(candidate.raw.begin(), position);
        return -double(cut) * graph.n + 0.001 * candidate.quality / graph.n;
    };
    double phase_start = elapsed();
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
        const double fraction = options.evaluations
                                    ? double(result.evaluations) / options.evaluations
                                    : elapsed() / options.seconds;
        if (method == "neuro")
            method = fraction < 0.55 ? "neuro" : "anneal";
        if (method == "portfolio") {
            const std::array<std::string, 4> methods{"neuro", "anneal", "evolution", "hill"};
            double cycle = options.evaluations
                               ? fraction
                               : std::fmod(elapsed(), std::min(120.0, options.seconds)) /
                                     std::min(120.0, options.seconds);
            method = methods[std::min(3, int(cycle * 4))];
        }
        if (method != previous_method) {
            current = previous_method == "neuro" ? neural_elite : champion;
            if (method == "neuro") {
                neural_elite = champion;
                neural_gain = -1;
            }
            loss_sum = 0;
            loss_count = 0;
            phase_start = elapsed();
            previous_method = method;
            focus_width = -1;
            local_steps = 0;
        }
        if (method == "anneal" && local_steps++ % 1000 == 0) {
            focus_width = -1;
            if ((local_steps / 1000) % 3 != 0) {
                focus_width = 1 + random() % std::max(1, std::min(500, champion.raw[0]));
                int witness = -1;
                for (int width = 0; width <= focus_width; ++width)
                    if (present[width] && (witness < 0 || best[width].cut < best[witness].cut))
                        witness = width;
                if (witness >= 0)
                    current = evaluate(best[witness].order);
            } else {
                current = champion;
            }
            loss_count = 0;
            loss_sum = 0;
            phase_start = elapsed();
        }
        if (options.evaluations && result.evaluations >= options.evaluations)
            break;
        Candidate proposal;
        bool restart = method != "neuro" && focus_width < 0 && stale > 5000;
        if (method == "greedy" || restart) {
            proposal = evaluate(greedy_order(graph, random, true, iteration % 4 == 0 ? 8 : 1));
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
            if (reference_generation != neural->generations()) {
                reference_generation = neural->generations();
                auto points = front();
                std::size_t index = 0;
                int width = graph.n;
                for (int t = 0; t < graph.n; ++t) {
                    while (index < points.size() && points[index].cut <= t)
                        width = std::min(width, points[index++].width);
                    neural_reference[t] = width;
                }
            }
            proposal = evaluate(neural->propose(random));
            double gain = 0;
            if (proposal.raw[0] <= 500) {
                for (int t = 0; t < graph.n; ++t)
                    gain += std::max(0, neural_reference[t] - proposal.raw[t]);
                neural->observe(gain +
                                0.001 * (proposal.quality - double(graph.n) * graph.n) / graph.n);
            } else {
                neural->observe(proposal.quality);
            }
            if (proposal.raw[0] <= 500 &&
                (gain > neural_gain ||
                 (gain == neural_gain && proposal.quality > neural_elite.quality))) {
                neural_gain = gain;
                neural_elite = proposal;
            }
        } else {
            std::array<double, 4> weights;
            for (int i = 0; i < 4; ++i)
                weights[i] = operator_credit[i] + 0.05;
            std::discrete_distribution<int> select(weights.begin(), weights.end());
            int kind = select(random);
            proposal = evaluate(perturb(current, random, kind));
            operator_credit[kind] =
                0.98 * operator_credit[kind] +
                0.02 * (local_quality(proposal) > local_quality(current) ? 1.0 : 0.0);
        }
        if (proposal.quality > champion.quality) {
            champion = proposal;
            stale = 0;
        } else
            ++stale;
        const double delta = local_quality(proposal) - local_quality(current);
        if (delta < 0 && current.raw[0] <= 500 && proposal.raw[0] <= 500 && loss_count < 200) {
            loss_sum -= delta;
            ++loss_count;
            temperature = std::max(1.0, loss_sum / loss_count / -std::log(0.05));
        }
        const double progress = std::fmod(elapsed() - phase_start, 30.0) / 30;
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
    if (neural)
        result.neural_generations = neural->generations();
    checkpoint();
    return result;
}
