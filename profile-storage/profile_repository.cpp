#include "profile_repository.h"

#include <sqlite3.h>

#include <stdexcept>

namespace cv {
namespace {

void check(sqlite3* db, int result) {
    if (result != SQLITE_OK) {
        throw std::runtime_error("SQLite: " + std::string(sqlite3_errmsg(db)));
    }
}

void execute(sqlite3* db, const char* sql) {
    check(db, sqlite3_exec(db, sql, nullptr, nullptr, nullptr));
}

class Transaction {
public:
    Transaction(sqlite3* db, const char* begin) : db_(db) {
        execute(db_, begin);
    }

    ~Transaction() {
        if (!committed_) {
            sqlite3_exec(db_, "ROLLBACK", nullptr, nullptr, nullptr);
        }
    }

    void commit() {
        execute(db_, "COMMIT");
        committed_ = true;
    }

    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

private:
    sqlite3* db_;
    bool committed_ = false;
};

class Statement {
public:
    Statement(sqlite3* db, const char* sql) : db_(db) {
        sqlite3_stmt* statement = nullptr;
        const int result = sqlite3_prepare_v2(db, sql, -1, &statement, nullptr);
        statement_.reset(statement);
        check(db_, result);
    }

    void bind(int index, std::int64_t value) {
        check(db_, sqlite3_bind_int64(statement_.get(), index, value));
    }

    void bind(int index, const std::string& value) {
        check(db_, sqlite3_bind_text64(statement_.get(), index, value.data(), value.size(),
                                      SQLITE_TRANSIENT, SQLITE_UTF8));
    }

    void write() {
        const int result = sqlite3_step(statement_.get());
        if (result != SQLITE_DONE) {
            check(db_, result);
        }
    }

    void write_and_reset() {
        write();
        check(db_, sqlite3_reset(statement_.get()));
        check(db_, sqlite3_clear_bindings(statement_.get()));
    }

    bool next() {
        const int result = sqlite3_step(statement_.get());
        if (result == SQLITE_DONE) {
            return false;
        }
        if (result != SQLITE_ROW) {
            check(db_, result);
        }
        return true;
    }

    std::int64_t number(int index) const {
        return sqlite3_column_int64(statement_.get(), index);
    }

    std::string text(int index) const {
        const auto* value = sqlite3_column_text(statement_.get(), index);
        if (!value) {
            throw std::runtime_error("SQLite: could not read required text column");
        }
        return std::string(reinterpret_cast<const char*>(value),
                           sqlite3_column_bytes(statement_.get(), index));
    }

private:
    sqlite3* db_;
    std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>
        statement_{nullptr, sqlite3_finalize};
};

constexpr const char* schema = R"sql(
    CREATE TABLE IF NOT EXISTS profiles (
        id INTEGER PRIMARY KEY AUTOINCREMENT,
        full_name TEXT NOT NULL,
        email TEXT NOT NULL,
        phone TEXT NOT NULL
    );

    CREATE TABLE IF NOT EXISTS profile_education (
        profile_id INTEGER NOT NULL REFERENCES profiles(id) ON DELETE CASCADE,
        position INTEGER NOT NULL,
        school TEXT NOT NULL,
        degree TEXT NOT NULL,
        field_of_study TEXT NOT NULL,
        start_date TEXT NOT NULL,
        end_date TEXT NOT NULL,
        PRIMARY KEY (profile_id, position)
    );

    CREATE TABLE IF NOT EXISTS profile_experience (
        profile_id INTEGER NOT NULL REFERENCES profiles(id) ON DELETE CASCADE,
        position INTEGER NOT NULL,
        organization TEXT NOT NULL,
        title TEXT NOT NULL,
        start_date TEXT NOT NULL,
        end_date TEXT NOT NULL,
        description TEXT NOT NULL,
        PRIMARY KEY (profile_id, position)
    );

    CREATE TABLE IF NOT EXISTS profile_skills (
        profile_id INTEGER NOT NULL REFERENCES profiles(id) ON DELETE CASCADE,
        position INTEGER NOT NULL,
        skill TEXT NOT NULL,
        PRIMARY KEY (profile_id, position)
    );
)sql";

void bind_contact(Statement& statement, const ProfileData& profile) {
    statement.bind(1, profile.full_name);
    statement.bind(2, profile.email);
    statement.bind(3, profile.phone);
}

void insert_entries(sqlite3* db, ProfileId id, const ProfileData& profile) {
    Statement education(db, R"sql(
        INSERT INTO profile_education
            (profile_id, position, school, degree, field_of_study, start_date, end_date)
        VALUES (?, ?, ?, ?, ?, ?, ?)
    )sql");
    std::int64_t position = 0;
    for (const auto& entry : profile.education) {
        education.bind(1, id);
        education.bind(2, position++);
        education.bind(3, entry.school);
        education.bind(4, entry.degree);
        education.bind(5, entry.field_of_study);
        education.bind(6, entry.start_date);
        education.bind(7, entry.end_date);
        education.write_and_reset();
    }

    Statement experience(db, R"sql(
        INSERT INTO profile_experience
            (profile_id, position, organization, title, start_date, end_date, description)
        VALUES (?, ?, ?, ?, ?, ?, ?)
    )sql");
    position = 0;
    for (const auto& entry : profile.experience) {
        experience.bind(1, id);
        experience.bind(2, position++);
        experience.bind(3, entry.organization);
        experience.bind(4, entry.title);
        experience.bind(5, entry.start_date);
        experience.bind(6, entry.end_date);
        experience.bind(7, entry.description);
        experience.write_and_reset();
    }

    Statement skills(db, "INSERT INTO profile_skills (profile_id, position, skill) VALUES (?, ?, ?)");
    position = 0;
    for (const auto& skill : profile.skills) {
        skills.bind(1, id);
        skills.bind(2, position++);
        skills.bind(3, skill);
        skills.write_and_reset();
    }
}

void read_entries(sqlite3* db, ProfileId id, ProfileData& profile) {
    Statement education(db, R"sql(
        SELECT school, degree, field_of_study, start_date, end_date
        FROM profile_education WHERE profile_id = ? ORDER BY position
    )sql");
    education.bind(1, id);
    while (education.next()) {
        profile.education.push_back({education.text(0), education.text(1), education.text(2),
                                     education.text(3), education.text(4)});
    }

    Statement experience(db, R"sql(
        SELECT organization, title, start_date, end_date, description
        FROM profile_experience WHERE profile_id = ? ORDER BY position
    )sql");
    experience.bind(1, id);
    while (experience.next()) {
        profile.experience.push_back({experience.text(0), experience.text(1), experience.text(2),
                                      experience.text(3), experience.text(4)});
    }

    Statement skills(db, "SELECT skill FROM profile_skills WHERE profile_id = ? ORDER BY position");
    skills.bind(1, id);
    while (skills.next()) {
        profile.skills.push_back(skills.text(0));
    }
}

void delete_by_id(sqlite3* db, const char* sql, ProfileId id) {
    Statement statement(db, sql);
    statement.bind(1, id);
    statement.write();
}

}  // namespace

void ProfileRepository::CloseDatabase::operator()(sqlite3* db) const noexcept {
    sqlite3_close(db);
}

ProfileRepository::ProfileRepository(const std::string& database_path) {
    sqlite3* db = nullptr;
    const int result = sqlite3_open(database_path.c_str(), &db);
    db_.reset(db);
    if (!db) {
        throw std::runtime_error("SQLite: could not allocate a database connection");
    }
    check(db, result);
    check(db, sqlite3_busy_timeout(db, 3000));
    execute(db, "PRAGMA foreign_keys = ON");
    Transaction transaction(db, "BEGIN IMMEDIATE");
    execute(db, schema);
    transaction.commit();
}

ProfileId ProfileRepository::create(const ProfileData& profile) {
    const std::lock_guard<std::mutex> lock(mutex_);
    auto* db = db_.get();
    Transaction transaction(db, "BEGIN IMMEDIATE");
    Statement insert(db, "INSERT INTO profiles (full_name, email, phone) VALUES (?, ?, ?)");
    bind_contact(insert, profile);
    insert.write();
    const ProfileId id = sqlite3_last_insert_rowid(db);
    insert_entries(db, id, profile);
    transaction.commit();
    return id;
}

std::vector<ProfileSummary> ProfileRepository::list() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    Statement query(db_.get(), "SELECT id, full_name, email FROM profiles ORDER BY id");
    std::vector<ProfileSummary> profiles;
    while (query.next()) {
        profiles.push_back({query.number(0), query.text(1), query.text(2)});
    }
    return profiles;
}

std::optional<ProfileData> ProfileRepository::find(ProfileId id) const {
    const std::lock_guard<std::mutex> lock(mutex_);
    auto* db = db_.get();
    Transaction transaction(db, "BEGIN");
    ProfileData profile;
    {
        Statement query(db, "SELECT full_name, email, phone FROM profiles WHERE id = ?");
        query.bind(1, id);
        if (!query.next()) {
            return std::nullopt;
        }
        profile.full_name = query.text(0);
        profile.email = query.text(1);
        profile.phone = query.text(2);
    }
    read_entries(db, id, profile);
    transaction.commit();
    return profile;
}

bool ProfileRepository::update(ProfileId id, const ProfileData& profile) {
    const std::lock_guard<std::mutex> lock(mutex_);
    auto* db = db_.get();
    Transaction transaction(db, "BEGIN IMMEDIATE");
    Statement update(db, "UPDATE profiles SET full_name = ?, email = ?, phone = ? WHERE id = ?");
    bind_contact(update, profile);
    update.bind(4, id);
    update.write();
    if (sqlite3_changes(db) == 0) {
        return false;
    }

    delete_by_id(db, "DELETE FROM profile_education WHERE profile_id = ?", id);
    delete_by_id(db, "DELETE FROM profile_experience WHERE profile_id = ?", id);
    delete_by_id(db, "DELETE FROM profile_skills WHERE profile_id = ?", id);
    insert_entries(db, id, profile);
    transaction.commit();
    return true;
}

bool ProfileRepository::remove(ProfileId id) {
    const std::lock_guard<std::mutex> lock(mutex_);
    auto* db = db_.get();
    delete_by_id(db, "DELETE FROM profiles WHERE id = ?", id);
    return sqlite3_changes(db) != 0;
}

}  // namespace cv
