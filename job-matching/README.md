# Job Matching

This module ranks 25 synthetic entry-level jobs using the skills from a
saved CV profile. Each result includes a score from 0 to 1 and the required
skills the student matches or is missing.

## Load the sample catalog

From this directory, run the seed script against the SQLite file the app
uses. The tables have their own names and can share the profile database.

```sh
sqlite3 -bail profiles.sqlite3 < sample_jobs.sql
```

Run the seed before starting the backend. It can be run again without
duplicating jobs or tags. The catalog is synthetic, and every description
begins with “Sample job:”.

## Connect it to the backend

Add `job_matcher.cpp` and `sample_job_catalog.cpp` to the C++17 backend and
link SQLite with `-lsqlite3`. Load the catalog once at server startup and
reuse it across requests. For a request with a selected profile ID, load the
profile with `ProfileRepository::find(id)`. Return the backend's usual
missing-profile response if the ID does not exist.

```cpp
// At startup, after applying the seed script.
const auto jobs = cv::load_sample_jobs(database_path);

// In the matching handler, after confirming that the profile exists.
const cv::JobMatcher matcher;
const auto result = matcher.match(profile->skills, jobs);
```

Compare tags after trimming surrounding whitespace and folding ASCII case.
Duplicate tags count once. The score is the number of matched tags divided
by the number of distinct required tags. Results with a positive score
are sorted from highest to lowest, with lower job IDs first for ties.
The module returns at most five entries.

| Status | Browser behavior |
| --- | --- |
| `matched` | Show the job title, description, score as a percentage, and matched and missing skills. |
| `no_profile_skills` | Ask the user to add skills to the selected profile. |
| `no_matching_jobs` | Explain that none of the sample jobs match the profile skills. |

## Verify locally

Use a C++17 compiler, SQLite development headers and libraries, and the
SQLite CLI. Run from this directory.

```sh
test_dir="$(mktemp -d)"
sqlite3 -bail "$test_dir/profiles.sqlite3" < sample_jobs.sql
c++ -std=c++17 -Wall -Wextra -Werror -pedantic \
  job_matcher.cpp sample_job_catalog.cpp job_matcher_test.cpp \
  -lsqlite3 -o "$test_dir/job_matching_test"
"$test_dir/job_matching_test" "$test_dir/profiles.sqlite3"
```

## Run the profile-to-recommendations demo

Place `job-matching` and `profile-storage` next to each other. Run these
commands from the directory containing both. The demo seeds a temporary
database, saves an example profile, reopens it, and prints the results.
It creates a sample profile each time, so use the temporary database path.

```sh
demo_dir="$(mktemp -d)"
sqlite3 -bail "$demo_dir/profiles.sqlite3" < job-matching/sample_jobs.sql
c++ -std=c++17 -Wall -Wextra -Werror -pedantic -pthread \
  -Ijob-matching -Iprofile-storage job-matching/demo/main.cpp \
  job-matching/job_matcher.cpp job-matching/sample_job_catalog.cpp \
  profile-storage/profile_repository.cpp -lsqlite3 -o "$demo_dir/job_matching_demo"
"$demo_dir/job_matching_demo" "$demo_dir/profiles.sqlite3" C++ Git
```

The first result should be C++ Software Engineering Intern at 67%, with
C++ and Git matched and Linux missing. Try `Fortran` for a no-match result,
or leave out the skills for an empty profile.
