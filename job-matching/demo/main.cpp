#include "job_matcher.h"
#include "profile_repository.h"

#include <cmath>
#include <exception>
#include <iostream>
#include <string>
#include <vector>

void print_skills(const char* label, const std::vector<std::string>& skills) {
    std::cout << label;
    if (skills.empty()) {
        std::cout << " none";
    }
    for (const auto& skill : skills) {
        std::cout << ' ' << skill;
    }
    std::cout << '\n';
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: job_matching_demo SEEDED_DEMO_DB [SKILL ...]\n";
        return 1;
    }

    try {
        const std::string database_path = argv[1];
        const auto jobs = cv::load_sample_jobs(database_path);
        cv::ProfileData profile;
        profile.full_name = "Demo Student";
        profile.email = "student@example.com";
        for (int i = 2; i < argc; ++i) {
            profile.skills.push_back(argv[i]);
        }

        cv::ProfileId id;
        {
            cv::ProfileRepository profiles(database_path);
            id = profiles.create(profile);
        }
        const cv::ProfileRepository profiles(database_path);
        const auto saved = profiles.find(id);
        if (!saved) {
            std::cerr << "Could not reopen the saved profile.\n";
            return 1;
        }

        std::cout << "Saved and reopened profile " << id << " for " << saved->full_name << '\n';
        print_skills("Profile skills:", saved->skills);
        const cv::JobMatcher matcher;
        const auto result = matcher.match(saved->skills, jobs);
        if (result.status == cv::MatchStatus::no_profile_skills) {
            std::cout << "Add at least one skill to get recommendations.\n";
        } else if (result.status == cv::MatchStatus::no_matching_jobs) {
            std::cout << "None of the sample jobs match the profile skills.\n";
        }
        for (const auto& job : result.recommendations) {
            std::cout << "\n" << job.title << " (" << std::lround(job.score * 100) << "%)\n";
            std::cout << job.description << '\n';
            print_skills("Matched:", job.matched_skills);
            print_skills("Missing:", job.missing_skills);
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
