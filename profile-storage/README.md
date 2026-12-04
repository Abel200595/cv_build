# Profile Storage

This C++17 module stores CV profiles in a local SQLite file. Add
`profile_repository.h` and `profile_repository.cpp` to the C++ backend target and
link SQLite with `-lsqlite3`. SQLite creates the file and tables on the first
open. Pass a stable file path in a writable directory that already exists,
and keep the database file out of Git.

## Integration with the profile backend

Create one repository when the server starts and reuse it across requests.

```cpp
#include "profile_repository.h"

cv::ProfileRepository profiles("profiles.sqlite3");
cv::ProfileData data;
data.full_name = "Example Student";
data.email = "student@example.com";
data.skills = {"C++", "SQLite"};

// In the HTTP handler, validate the domain model before saving.
const cv::ProfileId id = profiles.create(data);
const auto saved = profiles.find(id);
```

| Method | Result |
| --- | --- |
| `create(profile)` | Saves a new profile and returns its database ID. |
| `list()` | Returns the ID, full name, and email of each saved profile in ID order. |
| `find(id)` | Returns the full profile, or `std::nullopt` when the ID is missing. |
| `update(id, profile)` | Replaces the complete record and its lists. Returns `false` when the ID is missing. |
| `remove(id)` | Deletes the profile and its education, experience, and skills. Returns `false` when the ID is missing. |

The structs in the header define the storage payload. Map Abel's domain
model to and from `ProfileData` once the team agrees on the final fields.
The HTTP layer owns required-field, email, and date validation. Dates and
skills are stored as supplied. An empty end date can represent an ongoing
entry. To change only one field, the backend should merge the change into
the full profile before calling `update`. The repository throws
`std::runtime_error` on database errors. HTTP handlers should return a generic
server error and handle database diagnostics locally.

CV, cover-letter, and job-matching handlers can all load the selected profile
with `find(id)`. Skills are available in `ProfileData::skills`.

## Proposed profile API contract

This is a starting point for the UI and backend. Dates use `YYYY-MM`, with
an empty `end_date` for ongoing entries. Use arrays for education,
experience, and skills, including empty arrays when no entries are supplied.

```json
{
  "full_name": "Example Student",
  "email": "student@example.com",
  "phone": "",
  "education": [
    {
      "school": "Example University",
      "degree": "BS",
      "field_of_study": "Computer Science",
      "start_date": "2023-09",
      "end_date": ""
    }
  ],
  "experience": [
    {
      "organization": "Campus Lab",
      "title": "Student Assistant",
      "start_date": "2025-09",
      "end_date": "",
      "description": "Helped maintain lab equipment."
    }
  ],
  "skills": ["C++", "SQLite"]
}
```

| Proposed request | Expected response |
| --- | --- |
| `GET /api/profiles` | `200` with an array of summaries, each with `id`, `full_name`, and `email`. |
| `POST /api/profiles` | `201` with the saved profile and its generated `id`. |
| `GET /api/profiles/{id}` | `200` with the complete saved profile, including its `id`. |
| `PUT /api/profiles/{id}` | `200` with the updated profile, including its `id`. Send the full profile in the request. |
| `DELETE /api/profiles/{id}` | `204` with an empty response body. |

The backend can return `404` for a missing ID and `400` with field errors
for invalid input, for example `{"errors":{"email":"Enter a valid email address."}}`.
The server generates the ID, and the UI keeps it when opening a saved profile.
CV generation, cover-letter generation, and job matching can all use this ID
to look up the latest saved profile.

## Run the storage tests

Use a C++17 compiler and SQLite development headers and libraries. Run from
this directory. The test creates a fresh database in a temporary directory.

```sh
c++ -std=c++17 -Wall -Wextra -Werror -pedantic -pthread \
  profile_repository.cpp profile_repository_test.cpp -lsqlite3 \
  -o /tmp/cv-profile-storage-test
test_dir="$(mktemp -d)"
/tmp/cv-profile-storage-test "$test_dir/profiles.sqlite3"
```

The test covers reopening a database, preserving entry order, updating lists
without duplicates, rolling back failed creates and updates, and deleting
related rows.
