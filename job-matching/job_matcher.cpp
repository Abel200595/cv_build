#include "job_matcher.h"

#include <algorithm>
#include <string_view>
#include <unordered_set>
#include <utility>

namespace cv {
namespace {

std::string trim(std::string_view skill) {
    constexpr std::string_view whitespace = " \t\r\n\v\f";
    const auto start = skill.find_first_not_of(whitespace);
    if (start == std::string_view::npos) {
        return {};
    }
    return std::string(skill.substr(start, skill.find_last_not_of(whitespace) - start + 1));
}

std::string normalize(std::string skill) {
    for (auto& letter : skill) {
        if (letter >= 'A' && letter <= 'Z') {
            letter = static_cast<char>(letter - 'A' + 'a');
        }
    }
    return skill;
}

}  // namespace

MatchResult JobMatcher::match(const std::vector<std::string>& profile_skills,
                              const std::vector<JobPosting>& jobs) const {
    std::unordered_set<std::string> skills;
    for (const auto& skill : profile_skills) {
        auto tag = normalize(trim(skill));
        if (!tag.empty()) {
            skills.insert(std::move(tag));
        }
    }
    if (skills.empty()) {
        return {MatchStatus::no_profile_skills, {}};
    }

    MatchResult result{MatchStatus::no_matching_jobs, {}};
    for (const auto& job : jobs) {
        Recommendation item{job.id, job.title, job.description, 0.0, {}, {}};
        std::unordered_set<std::string> required;
        for (const auto& skill : job.required_skills) {
            auto label = trim(skill);
            auto tag = normalize(label);
            if (tag.empty() || !required.insert(tag).second) {
                continue;
            }
            if (skills.count(tag) != 0) {
                item.matched_skills.push_back(std::move(label));
            } else {
                item.missing_skills.push_back(std::move(label));
            }
        }
        if (item.matched_skills.empty()) {
            continue;
        }
        item.score = static_cast<double>(item.matched_skills.size()) / required.size();
        result.recommendations.push_back(std::move(item));
    }

    auto& recommendations = result.recommendations;
    if (!recommendations.empty()) {
        result.status = MatchStatus::matched;
        std::sort(recommendations.begin(), recommendations.end(), [](const auto& lhs, const auto& rhs) {
            if (lhs.score == rhs.score) {
                return lhs.job_id < rhs.job_id;
            }
            return lhs.score > rhs.score;
        });
        if (recommendations.size() > 5) {
            recommendations.resize(5);
        }
    }
    return result;
}

}  // namespace cv
