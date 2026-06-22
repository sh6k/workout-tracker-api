# workout-tracker-api
Project : https://roadmap.sh/projects/fitness-workout-tracker
#A RESTful backend API for tracking gym workouts, built in C++. Features JWT authentication, full workout CRUD, exercise seeding, scheduled workouts, and progress reports.

## Stack

| Component | Library |
|---|---|
| Language | C++17 |
| HTTP Server | [cpp-httplib](https://github.com/yhirose/cpp-httplib) (single header) |
| Database | SQLite3 (bundled) |
| JSON | [nlohmann/json](https://github.com/nlohmann/json) (single header) |
| Auth | HS256 JWT (hand-rolled, no dependencies) |
| Build | CMake 3.20+ |
| Platform | Windows (MSVC) |

## Project Structure

```
workout_tracker/
├── src/
│   ├── main.cpp          # Entry point, server setup
│   ├── database.h/cpp    # SQLite wrapper, schema init, exercise seeder
│   ├── auth.h/cpp        # Signup + login endpoints
│   ├── workouts.h/cpp    # Workout CRUD + report endpoints
│   ├── jwt.h             # JWT create/verify (HS256)
│   └── middleware.h      # Auth guard for protected routes
├── third_party/
│   ├── httplib.h
│   ├── json.hpp
│   ├── sha256.h          # SHA-256 + HMAC-SHA256 (public domain)
│   └── sqlite/
│       ├── sqlite3.h
│       └── sqlite3.c
├── tests/
│   └── test_main.cpp     # 7 unit tests
├── docs/
│   └── openapi.yaml      # OpenAPI 3.0 spec
└── CMakeLists.txt
```

## Build

Requirements: Visual Studio 2022 (MSVC), CMake 3.20+

```bash
git clone https://github.com/sh6k/workout-tracker-api
cd workout-tracker-api

mkdir build && cd build
cmake ..
cmake --build .
```

Run the server:
```bash
Debug\workout_tracker.exe
# [DB] Schema ready, exercises seeded.
# [Server] Listening on http://localhost:8080
```

Run unit tests:
```bash
Debug\run_tests.exe
# === All 7 tests passed ===
```

## API Endpoints

All protected endpoints require `Authorization: Bearer <token>`.

### Auth

| Method | Endpoint | Description |
|---|---|---|
| POST | `/api/auth/signup` | Create account |
| POST | `/api/auth/login` | Login, receive JWT |

### Exercises

| Method | Endpoint | Description |
|---|---|---|
| GET | `/api/exercises` | List all seeded exercises |

### Workouts

| Method | Endpoint | Description |
|---|---|---|
| POST | `/api/workouts` | Create a workout |
| GET | `/api/workouts` | List workouts (default: pending, sorted by schedule) |
| GET | `/api/workouts/:id` | Get workout detail with exercises |
| PUT | `/api/workouts/:id` | Update title, notes, schedule, or status |
| DELETE | `/api/workouts/:id` | Delete a workout |
| GET | `/api/workouts/report` | Progress report for completed workouts |

Full API docs: see [`docs/openapi.yaml`](docs/openapi.yaml) or paste into [Swagger Editor](https://editor.swagger.io).

## Usage Example

```bash
# 1. Sign up
curl -X POST http://localhost:8080/api/auth/signup \
  -H "Content-Type: application/json" \
  -d "{\"username\":\"shak\",\"email\":\"shak@test.com\",\"password\":\"secret123\"}"

# 2. Login
curl -X POST http://localhost:8080/api/auth/login \
  -H "Content-Type: application/json" \
  -d "{\"username\":\"shak\",\"password\":\"secret123\"}"

# 3. Create a workout (use token from step 2)
set TOKEN=<your_jwt_here>
curl -X POST http://localhost:8080/api/workouts \
  -H "Content-Type: application/json" \
  -H "Authorization: Bearer %TOKEN%" \
  -d "{\"title\":\"Push Day\",\"scheduled_at\":\"2024-06-25 09:00\",\"exercises\":[{\"exercise_id\":1,\"sets\":4,\"reps\":8,\"weight_kg\":80}]}"

# 4. Mark completed
curl -X PUT http://localhost:8080/api/workouts/1 \
  -H "Content-Type: application/json" \
  -H "Authorization: Bearer %TOKEN%" \
  -d "{\"status\":\"completed\"}"

# 5. View progress report
curl http://localhost:8080/api/workouts/report \
  -H "Authorization: Bearer %TOKEN%"
```

## Seeded Exercises

23 exercises across three categories:

- **Strength** — Bench Press, Incline DB Press, Squat, Deadlift, OHP, Barbell Row, Pull-Up, Dip, Leg Press, Lat Pulldown, Bicep Curl, Tricep Pushdown, Lateral Raise, Romanian Deadlift, Bulgarian Split Squat
- **Cardio** — Running, Cycling, Jump Rope, Rowing Machine, Stair Climber
- **Flexibility** — Static Stretching, Yoga Flow, Foam Rolling

## Report Metrics

The `/api/workouts/report` endpoint returns per-workout and cumulative stats:
- Total completed workouts
- Grand total volume (kg) = sum of `sets × reps × weight_kg` across all exercises
- Per-workout breakdown with exercise count and volume

## Security

- Passwords stored as `salt:sha256(salt+password)`
- JWTs signed with HMAC-SHA256, expire in 24 hours
- Users can only access their own workouts (enforced at query level)
- Foreign keys + CASCADE deletes enabled on SQLite
