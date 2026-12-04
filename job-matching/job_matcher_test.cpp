#include "job_matcher.h"

#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void test_ranking() {
    const cv::JobMatcher matcher;
    const std::vector<cv::JobPosting> jobs{
        {8, "Data Assistant", "Maintain reports.", {"SQL", "R", "Excel"}},
        {3, "Software Intern", "Fix application bugs.", {"C++", "Git", "Linux", "Python"}},
        {6, "Web Intern", "Build web pages.", {" Git ", "git", " "}},
        {4, "Build Intern", "Maintain builds.", {"C++", "Git"}},
        {7, "ML Intern", "Train models.", {"Python"}},
        {5, "Documentation Intern", "Maintain docs.", {"Git", "Markdown"}},
        {1, "Support Intern", "Review logs.", {"SQL", "Linux"}},
        {2, "QA Intern", "Test builds.", {"C++", "SQL"}},
        {9, "Sample Without Tags", "Incomplete fixture.", {" "}}
    };
    const auto result = matcher.match({" sql ", "c++", "GIT", "git", ""}, jobs);
    require(result.status == cv::MatchStatus::matched, "expected matching jobs");
    require(result.recommendations.size() == 5, "expected exactly five results");
    std::vector<std::int64_t> ids;
    for (const auto& recommendation : result.recommendations) {
        ids.push_back(recommendation.job_id);
    }
    require(ids == std::vector<std::int64_t>{2, 4, 6, 1, 3},
            "results should rank by score, then ID");
    const auto& partial = result.recommendations.back();
    require(partial.score == 0.5 &&
            partial.matched_skills == std::vector<std::string>{"C++", "Git"} &&
            partial.missing_skills == std::vector<std::string>{"Linux", "Python"},
            "expected matched and missing skills for partial match");
    require(result.recommendations[2].matched_skills == std::vector<std::string>{"Git"},
            "required tags should be trimmed and deduplicated");

    require(matcher.match({" ", "\n"}, jobs).status == cv::MatchStatus::no_profile_skills,
            "blank tags should be treated as empty profile skills");
    const auto no_matches = matcher.match({"Fortran"}, jobs);
    require(no_matches.status == cv::MatchStatus::no_matching_jobs &&
            no_matches.recommendations.empty(), "zero scores should not appear");
    require(matcher.match({"Git"}, {}).status == cv::MatchStatus::no_matching_jobs,
            "an empty catalog should produce no matches");
}

void test_catalog(const std::string& path) {
    const auto jobs = cv::load_sample_jobs(path);
    require(jobs.size() == 25, "expected 25 sample jobs");
    require(std::all_of(jobs.begin(), jobs.end(), [](const auto& job) {
        return !job.title.empty() && !job.description.empty() &&
               job.required_skills.size() >= 3 &&
               job.description.find("Sample job: ") == 0;
    }), "every sample job should be labeled and have a description and skills");

    const cv::JobMatcher matcher;
    const auto results = matcher.match({" c++ ", "git"}, jobs);
    require(!results.recommendations.empty() &&
            results.recommendations.front().job_id == 1,
            "expected the sample C++ role to rank first for C++ and Git");
}

}  // namespace

int main(int argc, char** argv) {
    try {
        require(argc == 2, "provide a database seeded with sample_jobs.sql");
        test_ranking();
        test_catalog(argv[1]);
        std::cout << "Job matching checks passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
