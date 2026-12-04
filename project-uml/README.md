# CV Builder UML

The use-case diagram covers the proposed application. The descriptions and
sequence diagrams cover Sirius's storage and matching work and show how they
fit into the planned browser flow. The profile repository and job matcher
are implemented in C++. The form, HTTP handlers, and request validation shown
in the sequences belong to the planned integration.

![CV Builder use-case diagram](use-case-diagram.svg)

## UC1. Save a CV profile

| Item | Description |
| --- | --- |
| Primary actor | Student |
| Goal | Save a new profile or update a saved profile for later use. |
| Preconditions | The profile form is open. For an edit, the student has selected a saved profile. |
| Success postconditions | SQLite contains the contact information, education, experience, and skills. Existing profiles retain their IDs. |
| Failure postconditions | Invalid input is kept in the form. A failed database write leaves the previously saved data intact. |

1. The student enters or edits their contact information, education, experience, and skills.
2. The student selects **Save**. The form sends the profile and the existing ID, if there is one.
3. The backend checks required fields, email format, and date order.
4. The backend calls `create(profile)` or `update(id, profile)`.
5. The repository saves the profile and its related entries in one transaction.
6. The backend returns the profile ID, and the form confirms that the profile was saved.

**Alternative flows**

- Invalid field. Show field errors and let the student correct the form and try again.
- Missing profile during an edit. Explain that the profile is unavailable and let the student return to the saved profile list.
- Database error. Roll back the write and show a save error.

### Sequence diagram

```mermaid
sequenceDiagram
    actor Student
    participant UI as Profile form
    participant API as Profile backend
    participant Repo as ProfileRepository
    participant DB as SQLite

    Student->>UI: Select Save
    UI->>API: Submit profile and existing ID if editing
    API->>API: Check required fields, email, and dates
    alt Invalid profile
        API-->>UI: Return field errors
        UI-->>Student: Show errors and keep form values
    else Valid profile
        alt New profile
            API->>Repo: create(profile)
        else Existing profile
            API->>Repo: update(id, profile)
        end
        Repo->>DB: Begin write transaction
        alt Profile and entries saved
            Repo->>DB: Commit transaction
            Repo-->>API: Return new ID or update success
            API-->>UI: Return saved profile ID
            UI-->>Student: Confirm save
        else Existing profile ID is missing
            Repo->>DB: Roll back transaction
            Repo-->>API: Return false
            API-->>UI: Return profile unavailable
            UI-->>Student: Show missing-profile message
        else Database write fails
            Repo->>DB: Roll back transaction
            Repo-->>API: Throw database error
            API-->>UI: Return save error
            UI-->>Student: Show save error
        end
    end
```

## UC2. View job recommendations

| Item | Description |
| --- | --- |
| Primary actor | Student |
| Goal | See which sample jobs match the skills in a saved profile. |
| Preconditions | The sample catalog has been loaded and the student has selected a saved profile. |
| Success postconditions | The student sees up to five matching jobs and each job's score, matched skills, and missing skills. The profile stays as saved. |

1. The student opens job recommendations for the selected profile.
2. The backend calls `ProfileRepository::find(id)` to load the saved profile.
3. The backend passes the profile's skills and the sample jobs to `JobMatcher`.
4. The matcher compares normalized skill tags and scores each job by the fraction of its required skills that match. It ranks positive scores and keeps at most five. Ties use ascending job ID.
5. The backend returns the result. The interface shows the job titles, scores, and matched and missing skills.

**Alternative flows**

- Profile missing. Ask the student to select an available profile.
- Profile has no skills. Prompt the student to add skills.
- No jobs match. Explain that no sample jobs match the profile's current skills.

### Sequence diagram

```mermaid
sequenceDiagram
    actor Student
    participant UI as Recommendations view
    participant API as Matching backend
    participant Repo as ProfileRepository
    participant DB as SQLite
    participant Matcher as JobMatcher

    Note over API,DB: The backend loads the sample catalog at startup
    Student->>UI: Open recommendations
    UI->>API: Request matches for selected profile ID
    API->>Repo: find(id)
    Repo->>DB: Read profile and its saved entries
    DB-->>Repo: Profile rows or no rows
    Repo-->>API: Return profile or empty result
    alt Profile missing
        API-->>UI: Return profile unavailable
        UI-->>Student: Ask for an available profile
    else Profile exists
        API->>Matcher: match(profile.skills, jobs)
        Matcher->>Matcher: Normalize skills and rank positive scores
        Matcher-->>API: Return MatchResult
        API-->>UI: Return status and recommendations
        alt Matching jobs
            UI-->>Student: Show scores and skill breakdown
        else No profile skills
            UI-->>Student: Ask the student to add skills
        else No matching jobs
            UI-->>Student: Show no-match message
        end
    end
```

## Class diagram

The diagram shows the C++ types implemented for profile storage and job
matching. Merge this portion into the final class diagram with the team's
profile validation, HTTP handlers, and document generators once those
interfaces are agreed.

```mermaid
classDiagram
    class ProfileRepository {
        +create(profile) ProfileId
        +list() vector~ProfileSummary~
        +find(id) optional~ProfileData~
        +update(id, profile) bool
        +remove(id) bool
    }
    class ProfileData {
        +string full_name
        +string email
        +string phone
        +vector~string~ skills
    }
    class EducationData {
        +string school
        +string degree
        +string field_of_study
        +string start_date
        +string end_date
    }
    class ExperienceData {
        +string organization
        +string title
        +string start_date
        +string end_date
        +string description
    }
    class ProfileSummary {
        +ProfileId id
        +string full_name
        +string email
    }
    class JobMatcher {
        +match(profile_skills, jobs) MatchResult
    }
    class JobPosting {
        +int64_t id
        +string title
        +string description
        +vector~string~ required_skills
    }
    class MatchResult {
        +MatchStatus status
    }
    class MatchStatus {
        <<enumeration>>
        matched
        no_profile_skills
        no_matching_jobs
    }
    class Recommendation {
        +int64_t job_id
        +string title
        +string description
        +double score
        +vector~string~ matched_skills
        +vector~string~ missing_skills
    }

    ProfileRepository ..> ProfileData : stores and loads
    ProfileRepository ..> ProfileSummary : lists
    ProfileData "1" *-- "0..*" EducationData : education
    ProfileData "1" *-- "0..*" ExperienceData : experience
    JobMatcher ..> JobPosting : scores
    JobMatcher ..> MatchResult : returns
    MatchResult ..> MatchStatus : indicates
    MatchResult "1" *-- "0..5" Recommendation : recommendations
```
