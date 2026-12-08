#include "job_matcher.h"

#include <sqlite3.h>

#include <memory>
#include <stdexcept>

namespace cv {
namespace {

std::string read_text(sqlite3_stmt* statement, int column) {
    const auto* value = sqlite3_column_text(statement, column);
    if (!value) {
        throw std::runtime_error("SQLite: could not read sample job text");
    }
    return {reinterpret_cast<const char*>(value),
            static_cast<std::size_t>(sqlite3_column_bytes(statement, column))};
}

}  // namespace

std::vector<JobPosting> load_sample_jobs(const std::string& database_path) {
    sqlite3* connection = nullptr;
    const int opened = sqlite3_open_v2(database_path.c_str(), &connection, SQLITE_OPEN_READONLY, nullptr);
    const std::unique_ptr<sqlite3, decltype(&sqlite3_close)> db(connection, sqlite3_close);
    if (!db || opened != SQLITE_OK) {
        throw std::runtime_error("Could not open sample jobs database: " +
                                 std::string(db ? sqlite3_errmsg(db.get()) : "out of memory"));
    }
    if (sqlite3_busy_timeout(db.get(), 3000) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(db.get()));
    }

    constexpr const char* sql = R"sql(
        SELECT jobs.id, jobs.title, jobs.description, skills.skill
        FROM sample_jobs AS jobs
        LEFT JOIN sample_job_skills AS skills ON skills.job_id = jobs.id
        ORDER BY jobs.id, skills.skill COLLATE NOCASE
    )sql";
    sqlite3_stmt* query = nullptr;
    int status = sqlite3_prepare_v2(db.get(), sql, -1, &query, nullptr);
    const std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> statement(query, sqlite3_finalize);
    if (status != SQLITE_OK) {
        throw std::runtime_error("Could not prepare sample jobs query: " + std::string(sqlite3_errmsg(db.get())));
    }

    std::vector<JobPosting> jobs;
    while ((status = sqlite3_step(statement.get())) == SQLITE_ROW) {
        const auto id = sqlite3_column_int64(statement.get(), 0);
        if (jobs.empty() || jobs.back().id != id) {
            jobs.push_back({id, read_text(statement.get(), 1), read_text(statement.get(), 2), {}});
        }
        if (sqlite3_column_type(statement.get(), 3) != SQLITE_NULL) {
            jobs.back().required_skills.push_back(read_text(statement.get(), 3));
        }
    }
    if (status != SQLITE_DONE) {
        throw std::runtime_error("Could not read sample jobs: " + std::string(sqlite3_errmsg(db.get())));
    }
    return jobs;
}

}  // namespace cv
