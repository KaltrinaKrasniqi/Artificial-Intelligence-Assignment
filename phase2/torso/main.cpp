#include "torso.hpp"
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <limits>
#include <mutex>
#include <stdexcept>

namespace {
std::mutex output_mutex;
Graph load(const std::string &path) {
    std::ifstream input(path);
    if (!input)
        throw std::runtime_error("Cannot open graph: " + path);
    return read_graph(input);
}
std::string problem_id(const Graph &graph) {
    if (graph.n == 1357)
        return "small-graph";
    if (graph.n == 1399)
        return "medium-graph";
    if (graph.n == 2426)
        return "large-graph";
    throw std::runtime_error("For submission export, use an official ESA graph size.");
}
std::uint64_t integer(const std::string &s) {
    if (s.empty() || s.find_first_not_of("0123456789") != std::string::npos)
        throw std::runtime_error("Expected nonnegative integer.");
    return std::stoull(s);
}
double seconds(const std::string &s) {
    std::size_t used = 0;
    double value = std::stod(s, &used);
    if (used != s.size() || !std::isfinite(value) || value <= 0)
        throw std::runtime_error("Positive finite seconds required.");
    return value;
}
void search(const std::string &graph_path, const std::string &output, SearchOptions options,
            const std::string &resume) {
    auto graph = load(graph_path);
    const auto problem = problem_id(graph);
    if (std::filesystem::weakly_canonical(graph_path) == std::filesystem::weakly_canonical(output))
        throw std::runtime_error("Output must not overwrite graph.");
    if (!resume.empty()) {
        auto previous = read_submission(resume);
        validate_submission(graph, previous);
        options.resume = previous.points;
    }
    const auto parent = std::filesystem::path(output).parent_path();
    if (!parent.empty())
        std::filesystem::create_directories(parent);
    const bool new_log = !std::filesystem::exists(output + ".progress.csv");
    std::ofstream log(output + ".progress.csv", std::ios::app);
    if (!log)
        throw std::runtime_error("Cannot create progress log.");
    if (new_log)
        log << "unix_seconds,run_seconds,evaluations,score,vectors,method,seed\n";
    options.checkpoint = [&](const std::vector<Point> &points, std::uint64_t evaluations,
                             double elapsed) {
        Submission submission{problem, points};
        const auto score = validate_submission(graph, submission);
        write_submission(output, submission);
        const auto timestamp = std::chrono::duration_cast<std::chrono::seconds>(
                                   std::chrono::system_clock::now().time_since_epoch())
                                   .count();
        log << timestamp << ',' << elapsed << ',' << evaluations << ',' << score << ','
            << points.size() << ',' << options.method << ',' << options.seed << '\n';
        log.flush();
        if (!log)
            throw std::runtime_error("Cannot write progress log.");
        std::lock_guard<std::mutex> lock(output_mutex);
        std::cout << "[" << problem << "] seconds=" << elapsed << " evaluations=" << evaluations
                  << " score=" << score << " vectors=" << points.size() << std::endl;
    };
    auto result = run(graph, options);
    Submission submission{problem, result.front};
    auto score = validate_submission(graph, submission);
    std::cout << "Graph: " << problem << " Method: " << options.method
              << " Seconds: " << result.seconds << " Evaluations: " << result.evaluations
              << " Vectors: " << result.front.size() << " Score: " << score
              << " Neural generations: " << result.neural_generations << std::endl;
}
} // namespace

int main(int argc, char **argv) {
    try {
        if (argc < 2 || std::string(argv[1]) == "--help") {
            std::cout << "torso search graph.gr method seconds seed output.json [--resume "
                         "previous.json] [--evaluations N]\n"
                         "torso validate graph.gr submission.json\n"
                         "torso merge graph.gr output.json input1.json [input2.json ...]\n"
                         "torso suite data_directory output_directory seconds_per_graph "
                         "[seed]\n"
                         "Methods: greedy, hill, anneal, evolution, neuro, portfolio.\n"
                         "Score is official negative hypervolume with reference (n,n); "
                         "lower is better.\n";
            return argc < 2 ? 1 : 0;
        }
        const std::string command = argv[1];
        if (command == "validate" && argc == 4) {
            auto graph = load(argv[2]);
            auto submission = read_submission(argv[3]);
            const auto score = validate_submission(graph, submission);
            std::cout << "Validation: PASS\nVectors: " << submission.points.size()
                      << "\nScore: " << score << '\n';
            for (const auto &point : submission.points)
                std::cout << "Width: " << point.width << " Cut: " << point.cut
                          << " Size: " << graph.n - point.cut << '\n';
        } else if (command == "search" && argc >= 7) {
            SearchOptions options;
            options.method = argv[3];
            options.seconds = seconds(argv[4]);
            auto seed = integer(argv[5]);
            if (seed > UINT32_MAX)
                throw std::runtime_error("Seed exceeds uint32.");
            options.seed = static_cast<std::uint32_t>(seed);
            std::string resume;
            for (int i = 7; i < argc; ++i) {
                const std::string flag = argv[i];
                if (++i == argc)
                    throw std::runtime_error("Missing option value.");
                if (flag == "--resume")
                    resume = argv[i];
                else if (flag == "--evaluations")
                    options.evaluations = integer(argv[i]);
                else
                    throw std::runtime_error("Unknown search option.");
            }
            search(argv[2], argv[6], options, resume);
        } else if (command == "merge" && argc >= 5) {
            auto graph = load(argv[2]);
            std::vector<Point> points;
            if (std::filesystem::weakly_canonical(argv[2]) ==
                std::filesystem::weakly_canonical(argv[3]))
                throw std::runtime_error("Output must not overwrite graph.");
            for (int i = 4; i < argc; ++i) {
                auto submission = read_submission(argv[i]);
                validate_submission(graph, submission);
                points.insert(points.end(), submission.points.begin(), submission.points.end());
            }
            Submission submission{problem_id(graph), select_points(std::move(points), graph.n)};
            const auto score = validate_submission(graph, submission);
            write_submission(argv[3], submission);
            std::cout << "Validation: PASS\nVectors: " << submission.points.size()
                      << "\nMerged score: " << score << '\n';
        } else if (command == "suite" && (argc == 5 || argc == 6)) {
            const auto duration = seconds(argv[4]);
            auto seed = argc == 6 ? integer(argv[5]) : 42;
            if (seed > UINT32_MAX)
                throw std::runtime_error("Seed exceeds uint32.");
            std::vector<std::future<void>> jobs;
            int index = 0;
            for (const std::string name : {"easy", "medium", "hard"}) {
                const auto graph = (std::filesystem::path(argv[2]) / (name + ".gr")).string();
                const auto output = (std::filesystem::path(argv[3]) / (name + ".json")).string();
                SearchOptions options;
                options.seconds = duration;
                options.seed = static_cast<std::uint32_t>(seed + index++);
                const std::string resume = std::filesystem::exists(output) ? output : "";
                jobs.push_back(std::async(std::launch::async, [graph, output, options, resume] {
                    search(graph, output, options, resume);
                }));
            }
            for (auto &job : jobs)
                job.get();
        } else
            throw std::runtime_error("Invalid command. Use --help.");
    } catch (const std::exception &error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
