#include "database.h"
#include <stdexcept>
#include <vector>
#include <string>

Database::Database(const std::string& path) {
    if (sqlite3_open(path.c_str(), &db_) != SQLITE_OK)
        throw std::runtime_error("Cannot open DB: " + std::string(sqlite3_errmsg(db_)));
    exec("PRAGMA journal_mode=WAL;");
    exec("PRAGMA foreign_keys=ON;");
}

Database::~Database() {
    if (db_) sqlite3_close(db_);
}

void Database::exec(const std::string& sql) {
    char* err = nullptr;
    if (sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &err) != SQLITE_OK) {
        std::string msg(err);
        sqlite3_free(err);
        throw std::runtime_error("SQL error: " + msg);
    }
}

void Database::initSchema() {
    exec(R"(
        CREATE TABLE IF NOT EXISTS users (
            id        INTEGER PRIMARY KEY AUTOINCREMENT,
            username  TEXT UNIQUE NOT NULL,
            email     TEXT UNIQUE NOT NULL,
            password  TEXT NOT NULL,
            created_at TEXT DEFAULT (datetime('now'))
        );

        CREATE TABLE IF NOT EXISTS exercises (
            id          INTEGER PRIMARY KEY AUTOINCREMENT,
            name        TEXT UNIQUE NOT NULL,
            description TEXT,
            category    TEXT NOT NULL,
            muscle_group TEXT
        );

        CREATE TABLE IF NOT EXISTS workouts (
            id          INTEGER PRIMARY KEY AUTOINCREMENT,
            user_id     INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
            title       TEXT NOT NULL,
            notes       TEXT,
            scheduled_at TEXT,
            status      TEXT DEFAULT 'pending',
            created_at  TEXT DEFAULT (datetime('now')),
            updated_at  TEXT DEFAULT (datetime('now'))
        );

        CREATE TABLE IF NOT EXISTS workout_exercises (
            id          INTEGER PRIMARY KEY AUTOINCREMENT,
            workout_id  INTEGER NOT NULL REFERENCES workouts(id) ON DELETE CASCADE,
            exercise_id INTEGER NOT NULL REFERENCES exercises(id),
            sets        INTEGER NOT NULL DEFAULT 1,
            reps        INTEGER NOT NULL DEFAULT 1,
            weight_kg   REAL DEFAULT 0.0,
            notes       TEXT
        );
    )");
}

void Database::seedExercises() {
    // Skip if already seeded
    sqlite3_stmt* stmt;
    sqlite3_prepare_v2(db_, "SELECT COUNT(*) FROM exercises;", -1, &stmt, nullptr);
    sqlite3_step(stmt);
    int count = sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);
    if (count > 0) return;

    struct Ex { std::string name, desc, cat, muscle; };
    std::vector<Ex> exercises = {
        // Strength
        {"Bench Press",      "Barbell chest press on a flat bench",         "strength",    "chest"},
        {"Incline DB Press", "Dumbbell press on an incline bench",           "strength",    "chest"},
        {"Squat",            "Barbell back squat",                           "strength",    "legs"},
        {"Deadlift",         "Conventional barbell deadlift",                "strength",    "back"},
        {"Overhead Press",   "Barbell press overhead, standing",             "strength",    "shoulders"},
        {"Barbell Row",      "Bent-over barbell row",                        "strength",    "back"},
        {"Pull-Up",          "Bodyweight pull-up, overhand grip",            "strength",    "back"},
        {"Dip",              "Bodyweight tricep dip on parallel bars",       "strength",    "chest"},
        {"Leg Press",        "Machine leg press",                            "strength",    "legs"},
        {"Lat Pulldown",     "Cable lat pulldown",                           "strength",    "back"},
        {"Bicep Curl",       "Dumbbell or barbell curl",                     "strength",    "biceps"},
        {"Tricep Pushdown",  "Cable pushdown for triceps",                   "strength",    "triceps"},
        {"Lateral Raise",    "Dumbbell lateral raise for medial delts",      "strength",    "shoulders"},
        {"Romanian Deadlift","Hinge movement targeting hamstrings and glutes","strength",   "legs"},
        {"Bulgarian Split Squat","Single-leg squat with rear foot elevated", "strength",   "legs"},
        // Cardio
        {"Running",          "Outdoor or treadmill run",                     "cardio",      ""},
        {"Cycling",          "Stationary or outdoor cycling",                "cardio",      ""},
        {"Jump Rope",        "Skipping rope cardio",                         "cardio",      ""},
        {"Rowing Machine",   "Cardio on an ergometer",                       "cardio",      ""},
        {"Stair Climber",    "Stair climbing machine",                       "cardio",      ""},
        // Flexibility
        {"Static Stretching","Hold stretches 30-60s",                        "flexibility", ""},
        {"Yoga Flow",        "Dynamic yoga sequence",                        "flexibility", ""},
        {"Foam Rolling",     "Myofascial release with foam roller",          "flexibility", ""},
    };

    for (auto& e : exercises) {
        std::string sql = "INSERT OR IGNORE INTO exercises(name,description,category,muscle_group) VALUES('"
            + e.name + "','" + e.desc + "','" + e.cat + "','" + e.muscle + "');";
        exec(sql);
    }
}