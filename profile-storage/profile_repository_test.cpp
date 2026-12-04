#include "profile_repository.h"

#include <sqlite3.h>

#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace {

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void run_sql(const std::string& path, const char* sql) {
    sqlite3* connection = nullptr;
    const int result = sqlite3_open(path.c_str(), &connection);
    const std::unique_ptr<sqlite3, decltype(&sqlite3_close)> db(connection, sqlite3_close);
    require(result == SQLITE_OK, "could not open test database");
    require(sqlite3_exec(db.get(), sql, nullptr, nullptr, nullptr) == SQLITE_OK,
            "could not set up database assertion");
}

void test_repository(const std::string& path) {
    cv::ProfileData profile{"O'Neil 杨", "student@example.com", "555-0100",
        {{"NYU", "BS", "Computer Science", "2023-09", ""},
         {"Example College", "AA", "Math", "2021-09", "2023-05"}},
        {{"Campus Lab", "Assistant", "2024-09", "", "First line\nSecond line"},
         {"Student Club", "Lead", "2023-09", "2024-05", "Organized events"}},
        {"SQLite", "C++"}};

    cv::ProfileId id;
    {
        cv::ProfileRepository repo(path);
        require(repo.list().empty(), "a new database should have no profiles");
        id = repo.create(profile);
        const auto profiles = repo.list();
        require(profiles.size() == 1 && profiles.front().id == id &&
                profiles.front().full_name == profile.full_name &&
                profiles.front().email == profile.email, "list summary is wrong");
    }

    cv::ProfileRepository repo(path);
    const auto original = repo.find(id);
    require(original && original->phone == profile.phone &&
            original->education.size() == 2 && original->education[0].end_date.empty() &&
            original->education[1].field_of_study == "Math" &&
            original->experience.size() == 2 &&
            original->experience[0].description == profile.experience[0].description &&
            original->experience[1].title == "Lead" && original->skills == profile.skills,
            "profile did not survive reopening with its entries in order");

    const auto second = repo.create(profile);
    profile.phone.clear();
    profile.education.clear();
    profile.experience.erase(profile.experience.begin());
    profile.skills = {"Git"};
    require(repo.update(id, profile) && repo.update(id, profile), "update failed");
    const auto updated = repo.find(id);
    require(updated && updated->phone.empty() && updated->education.empty() &&
            updated->experience.size() == 1 && updated->experience[0].title == "Lead" &&
            updated->skills == profile.skills, "update did not replace existing values");
    require(repo.find(second)->education.size() == 2, "update affected another profile");

    run_sql(path, "CREATE TRIGGER reject_test_skill BEFORE INSERT ON profile_skills "
                  "WHEN NEW.skill = 'reject' BEGIN SELECT RAISE(ABORT, 'test'); END");
    profile.full_name = "Changed";
    profile.skills = {"Git", "reject"};

    bool update_failed = false;
    try {
        repo.update(id, profile);
    } catch (const std::runtime_error&) {
        update_failed = true;
    }
    const auto restored = repo.find(id);
    require(update_failed && restored && restored->full_name == original->full_name &&
            restored->experience.size() == 1 && restored->skills == std::vector<std::string>{"Git"},
            "failed update did not roll back");

    bool create_failed = false;
    try {
        repo.create(profile);
    } catch (const std::runtime_error&) {
        create_failed = true;
    }
    require(create_failed && repo.list().size() == 2, "failed create left an incomplete profile");

    require(repo.remove(second) && repo.remove(id), "delete failed");
    require(!repo.find(id) && !repo.remove(id) && !repo.update(id, profile) &&
            repo.list().empty(), "missing or deleted profile handling failed");
    run_sql(path, R"sql(
        CREATE TABLE assert_no_orphans (count INTEGER CHECK (count = 0));
        INSERT INTO assert_no_orphans SELECT COUNT(*) FROM profile_education;
        INSERT INTO assert_no_orphans SELECT COUNT(*) FROM profile_experience;
        INSERT INTO assert_no_orphans SELECT COUNT(*) FROM profile_skills;
    )sql");
}

}  // namespace

int main(int argc, char** argv) {
    try {
        require(argc == 2, "provide a fresh test database path");
        require(!std::filesystem::exists(argv[1]), "test database path already exists");
        test_repository(argv[1]);
        std::cout << "Profile repository checks passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
