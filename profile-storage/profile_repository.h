#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

struct sqlite3;

namespace cv {

using ProfileId = std::int64_t;

struct EducationData {
    std::string school;
    std::string degree;
    std::string field_of_study;
    std::string start_date;
    std::string end_date;
};

struct ExperienceData {
    std::string organization;
    std::string title;
    std::string start_date;
    std::string end_date;
    std::string description;
};

struct ProfileData {
    std::string full_name;
    std::string email;
    std::string phone;
    std::vector<EducationData> education;
    std::vector<ExperienceData> experience;
    std::vector<std::string> skills;
};

struct ProfileSummary {
    ProfileId id;
    std::string full_name;
    std::string email;
};

class ProfileRepository {
public:
    explicit ProfileRepository(const std::string& database_path);

    ProfileId create(const ProfileData& profile);
    std::vector<ProfileSummary> list() const;
    std::optional<ProfileData> find(ProfileId id) const;
    bool update(ProfileId id, const ProfileData& profile);
    bool remove(ProfileId id);

private:
    struct CloseDatabase {
        void operator()(sqlite3* db) const noexcept;
    };

    std::unique_ptr<sqlite3, CloseDatabase> db_;
    mutable std::mutex mutex_;
};

}  // namespace cv
