#include "blocked_n_queens.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <limits>
#include <queue>
#include <stdexcept>
#include <utility>

namespace {
using Domains = std::vector<std::vector<int>>;

struct Node {
    std::vector<int> queens;
    Domains domains;
    int placed = 0;
    int estimate = 0;
    std::uint64_t order = 0;
};

struct LowerPriority {
    bool operator()(const Node &left, const Node &right) const {
        if (left.estimate != right.estimate) {
            return left.estimate > right.estimate;
        }
        if (left.placed != right.placed) {
            return left.placed < right.placed;
        }
        return left.order > right.order;
    }
};

bool augment(int row, const Domains &edges, std::vector<int> &owner, std::vector<bool> &visited) {
    for (int resource : edges[row]) {
        if (visited[resource]) {
            continue;
        }
        visited[resource] = true;
        if (owner[resource] == -1 || augment(owner[resource], edges, owner, visited)) {
            owner[resource] = row;
            return true;
        }
    }
    return false;
}

bool has_matching(const Node &node, int size, int type) {
    Domains edges;
    for (int row = 0; row < size; ++row) {
        if (node.queens[row] != -1) {
            continue;
        }
        auto &targets = edges.emplace_back();
        targets.reserve(node.domains[row].size());
        for (int column : node.domains[row]) {
            targets.push_back(type == 0   ? column
                              : type == 1 ? row + column
                                          : row - column + size - 1);
        }
    }
    std::stable_sort(edges.begin(), edges.end(),
                     [](const auto &a, const auto &b) { return a.size() < b.size(); });
    const int resources = type == 0 ? size : 2 * size - 1;
    std::vector<int> owner(resources, -1);
    for (int row = 0; row < static_cast<int>(edges.size()); ++row) {
        std::vector<bool> visited(resources);
        if (!augment(row, edges, owner, visited)) {
            return false;
        }
    }
    return true;
}

bool can_continue(const Node &node, Heuristic heuristic, int size) {
    std::size_t smallest = static_cast<std::size_t>(size);
    std::size_t total = 0;
    for (int row = 0; row < size; ++row) {
        if (node.queens[row] == -1) {
            if (node.domains[row].empty()) {
                return false;
            }
            smallest = std::min(smallest, node.domains[row].size());
            total += node.domains[row].size();
        }
    }
    if (heuristic == Heuristic::empty_domain || node.placed == size) {
        return true;
    }
    if (heuristic == Heuristic::adaptive && smallest > 2 &&
        total > 3 * static_cast<std::size_t>(size - node.placed)) {
        return true;
    }
    if (!has_matching(node, size, 0)) {
        return false;
    }
    if (heuristic != Heuristic::diagonal_matching) {
        return true;
    }
    return has_matching(node, size, 1) && has_matching(node, size, 2);
}

int select_row(const Node &node, int size) {
    int best = -1;
    for (int row = 0; row < size; ++row) {
        if (node.queens[row] == -1 &&
            (best == -1 || node.domains[row].size() < node.domains[best].size())) {
            best = row;
        }
    }
    return best;
}

Node place_queen(const Node &parent, int row, int column, int size) {
    Node child = parent;
    child.queens[row] = column;
    child.domains[row].clear();
    ++child.placed;
    for (int other = 0; other < size; ++other) {
        if (child.queens[other] != -1) {
            continue;
        }
        const int distance = std::abs(other - row);
        auto &domain = child.domains[other];
        domain.erase(std::remove_if(domain.begin(), domain.end(),
                                    [&](int candidate) {
                                        return candidate == column ||
                                               std::abs(candidate - column) == distance;
                                    }),
                     domain.end());
    }
    return child;
}
} // namespace

Result solve(const Board &board, Heuristic heuristic, SearchLimits limits) {
    if (board.size < 1 || board.size > std::numeric_limits<int>::max() / 2 ||
        board.blocked.size() != static_cast<std::size_t>(board.size)) {
        throw std::invalid_argument("Invalid board size.");
    }
    for (const auto &row : board.blocked) {
        if (row.size() != static_cast<std::size_t>(board.size)) {
            throw std::invalid_argument("Board must be square.");
        }
    }
    if (!limits.expansions || !limits.frontier || !limits.milliseconds) {
        throw std::invalid_argument("Search limits must be positive.");
    }

    using Clock = std::chrono::steady_clock;
    const auto started = Clock::now();
    Result result;
    std::priority_queue<Node, std::vector<Node>, LowerPriority> frontier;
    const auto stop = [&](const char *reason) {
        result.status = Status::limit;
        result.limit_reason = reason;
    };
    const auto expired = [&] {
        const auto elapsed =
            std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - started).count();
        return static_cast<std::uint64_t>(elapsed) >= limits.milliseconds;
    };
    const auto enqueue = [&](Node node) {
        node.order = result.generated++;
        if (!can_continue(node, heuristic, board.size)) {
            ++result.pruned;
            return;
        }
        if (frontier.size() >= limits.frontier) {
            stop("frontier");
            return;
        }
        const int g = node.placed;
        const int h = board.size - node.placed;
        node.estimate = g + h;
        frontier.push(std::move(node));
        result.max_frontier = std::max(result.max_frontier, frontier.size());
    };

    Node initial;
    initial.queens.assign(board.size, -1);
    initial.domains.resize(board.size);
    for (int row = 0; row < board.size; ++row) {
        for (int column = 0; column < board.size; ++column) {
            if (!board.blocked[row][column]) {
                initial.domains[row].push_back(column);
            }
        }
    }
    enqueue(std::move(initial));
    while (!frontier.empty() && result.status != Status::limit) {
        if (expired()) {
            stop("time");
            break;
        }
        Node current = frontier.top();
        frontier.pop();
        if (current.placed == board.size) {
            result.status = Status::solved;
            result.queens = std::move(current.queens);
            return result;
        }
        if (result.expanded >= limits.expansions) {
            stop("expansions");
            break;
        }
        ++result.expanded;
        const int row = select_row(current, board.size);
        for (int column : current.domains[row]) {
            if (expired()) {
                stop("time");
                break;
            }
            enqueue(place_queen(current, row, column, board.size));
            if (result.status == Status::limit) {
                break;
            }
        }
    }
    return result;
}
