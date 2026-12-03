#include "torso.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <tuple>

std::vector<Point> nondominated(std::vector<Point> points) {
    std::sort(points.begin(), points.end(), [](const Point &a, const Point &b) {
        return std::tie(a.cut, a.width) < std::tie(b.cut, b.width);
    });
    std::vector<Point> front;
    int best = std::numeric_limits<int>::max();
    for (auto &point : points) {
        if (point.width < best) {
            best = point.width;
            front.push_back(std::move(point));
        }
    }
    return front;
}

std::int64_t hypervolume(const std::vector<Point> &points, int n) {
    auto front = nondominated(points);
    std::int64_t area = 0;
    for (std::size_t i = 0; i < front.size(); ++i) {
        if (front[i].width > n || front[i].cut < 0 || front[i].cut >= n)
            throw std::runtime_error("Point outside official hypervolume reference.");
        int next = i + 1 < front.size() ? front[i + 1].cut : n;
        area += std::int64_t(next - front[i].cut) * (n - front[i].width);
    }
    return area;
}

std::vector<Point> select_points(std::vector<Point> points, int n, int maximum) {
    if (maximum < 1 || maximum > 20)
        throw std::runtime_error("Select between 1 and 20 decision vectors.");
    auto front = nondominated(std::move(points));
    const int m = static_cast<int>(front.size());
    if (m <= maximum)
        return front;
    std::vector<std::vector<std::int64_t>> dp(maximum + 1, std::vector<std::int64_t>(m));
    std::vector<std::vector<int>> next(maximum + 1, std::vector<int>(m, -1));
    for (int count = 1; count <= maximum; ++count) {
        for (int i = m - 1; i >= 0; --i) {
            const int height = n - front[i].width;
            dp[count][i] = std::int64_t(n - front[i].cut) * height;
            if (count > 1) {
                for (int j = i + 1; j < m; ++j) {
                    auto value =
                        std::int64_t(front[j].cut - front[i].cut) * height + dp[count - 1][j];
                    if (value > dp[count][i]) {
                        dp[count][i] = value;
                        next[count][i] = j;
                    }
                }
            }
        }
    }
    int i = static_cast<int>(std::max_element(dp[maximum].begin(), dp[maximum].end()) -
                             dp[maximum].begin());
    std::vector<Point> chosen;
    for (int count = maximum; i != -1 && count > 0; --count) {
        chosen.push_back(std::move(front[i]));
        i = next[count][i];
    }
    return chosen;
}

namespace {
void expect(std::istream &input, char c) {
    input >> std::ws;
    if (input.get() != c)
        throw std::runtime_error("Invalid submission JSON.");
}
std::string text(std::istream &input) {
    expect(input, '"');
    std::string value;
    char c;
    while (input.get(c)) {
        if (c == '"')
            return value;
        if (c == '\\' || static_cast<unsigned char>(c) < 32)
            throw std::runtime_error("Unsupported JSON string escape.");
        value += c;
    }
    throw std::runtime_error("Unterminated JSON string.");
}
bool take(std::istream &input, char c) {
    input >> std::ws;
    if (input.peek() != c)
        return false;
    input.get();
    return true;
}
} // namespace

void write_submission(const std::string &path, const Submission &submission) {
    if (submission.points.empty() || submission.points.size() > 20)
        throw std::runtime_error("Submission must have 1..20 vectors.");
    if (submission.problem != "small-graph" && submission.problem != "medium-graph" &&
        submission.problem != "large-graph")
        throw std::runtime_error("Unknown ESA problem ID.");
    const auto temporary = path + ".tmp";
    std::ofstream output(temporary, std::ios::binary);
    if (!output)
        throw std::runtime_error("Cannot create submission checkpoint.");
    output << "[{\"decisionVector\":[";
    for (std::size_t i = 0; i < submission.points.size(); ++i) {
        if (i)
            output << ',';
        output << '[';
        for (int v : submission.points[i].order)
            output << v << ',';
        output << submission.points[i].cut << ']';
    }
    output << "],\"problem\":\"" << submission.problem
           << "\",\"challenge\":\"spoc-3-torso-decompositions\"}]\n";
    output.close();
    if (!output)
        throw std::runtime_error("Cannot finish checkpoint.");
    std::error_code error;
    std::filesystem::rename(temporary, path, error);
    if (error) {
        if (!std::filesystem::exists(path))
            throw std::runtime_error(error.message());
        std::filesystem::copy_file(path, path + ".previous",
                                   std::filesystem::copy_options::overwrite_existing);
        std::filesystem::remove(path);
        std::filesystem::rename(temporary, path);
    }
}

Submission read_submission(const std::string &path) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        throw std::runtime_error("Cannot open submission JSON.");
    Submission result;
    bool decisions = false, problem = false, challenge = false;
    expect(input, '[');
    expect(input, '{');
    do {
        auto key = text(input);
        expect(input, ':');
        if (key == "decisionVector" && !decisions) {
            decisions = true;
            expect(input, '[');
            do {
                expect(input, '[');
                Ordering vector;
                do {
                    input >> std::ws;
                    if (input.peek() < '0' || input.peek() > '9')
                        throw std::runtime_error(
                            "Decision vector entries must be nonnegative integers.");
                    int value;
                    if (!(input >> value))
                        throw std::runtime_error("Invalid decision vector integer.");
                    vector.push_back(value);
                } while (take(input, ','));
                expect(input, ']');
                if (vector.size() < 2)
                    throw std::runtime_error("Decision vector too short.");
                int cut = vector.back();
                vector.pop_back();
                result.points.push_back({0, cut, std::move(vector)});
                if (result.points.size() > 20)
                    throw std::runtime_error("More than 20 decision vectors.");
            } while (take(input, ','));
            expect(input, ']');
        } else if (key == "problem" && !problem) {
            problem = true;
            result.problem = text(input);
        } else if (key == "challenge" && !challenge) {
            challenge = true;
            if (text(input) != "spoc-3-torso-decompositions")
                throw std::runtime_error("Wrong challenge ID.");
        } else
            throw std::runtime_error("Unknown or duplicate submission field.");
    } while (take(input, ','));
    expect(input, '}');
    expect(input, ']');
    input >> std::ws;
    if (!input.eof() || !decisions || !problem || !challenge || result.points.empty())
        throw std::runtime_error("Incomplete submission JSON.");
    return result;
}

std::int64_t validate_submission(const Graph &graph, Submission &submission) {
    const int expected = submission.problem == "small-graph"    ? 1357
                         : submission.problem == "medium-graph" ? 1399
                         : submission.problem == "large-graph"  ? 2426
                                                                : -1;
    if (graph.n != expected)
        throw std::runtime_error("Graph size does not match the ESA problem ID.");
    if (submission.points.empty() || submission.points.size() > 20)
        throw std::runtime_error("Expected 1..20 vectors.");
    for (auto &point : submission.points) {
        if (point.cut < 0 || point.cut >= graph.n)
            throw std::runtime_error("Invalid threshold.");
        point.width = official_profile(graph, point.order)[point.cut];
    }
    return -hypervolume(submission.points, graph.n);
}
