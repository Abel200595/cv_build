#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace cv {

struct JobPosting {
    std::int64_t id;
    std::string title;
    std::string description;
    std::vector<std::string> required_skills;
};

struct Recommendation {
    std::int64_t job_id;
    std::string title;
    std::string description;
    double score;
    std::vector<std::string> matched_skills;
    std::vector<std::string> missing_skills;
};

enum class MatchStatus { matched, no_profile_skills, no_matching_jobs };

struct MatchResult {
    MatchStatus status;
    std::vector<Recommendation> recommendations;
};

class JobMatcher {
public:
    MatchResult match(const std::vector<std::string>& profile_skills,
                      const std::vector<JobPosting>& jobs) const;
};

std::vector<JobPosting> load_sample_jobs(const std::string& database_path);

}  // namespace cv
