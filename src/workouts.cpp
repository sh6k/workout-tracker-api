#include "workouts.h"
#include "middleware.h"
#include "../third_party/json.hpp"
#include <sqlite3.h>
#include <string>
#include <vector>

using json = nlohmann::json;

static json bad(const std::string& m) { return { {"error", m} }; }
static void json_res(httplib::Response& res, int status, const json& body) {
    res.status = status;
    res.set_header("Content-Type", "application/json");
    res.body = body.dump();
}

void register_workout_routes(httplib::Server& svr, Database& db) {

    // ── GET /api/exercises ─────────────────────────────────────────────────
    svr.Get("/api/exercises", [&db](const httplib::Request& req, httplib::Response& res) {
        auto payload = require_auth(req, res);
        if (payload.empty()) return;

        sqlite3_stmt* stmt;
        sqlite3_prepare_v2(db.get(),
            "SELECT id,name,description,category,muscle_group FROM exercises ORDER BY category,name;",
            -1, &stmt, nullptr);
        json arr = json::array();
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            arr.push_back({
                {"id",           sqlite3_column_int(stmt, 0)},
                {"name",         sqlite3_column_text(stmt,1) ? (const char*)sqlite3_column_text(stmt,1) : ""},
                {"description",  sqlite3_column_text(stmt,2) ? (const char*)sqlite3_column_text(stmt,2) : ""},
                {"category",     sqlite3_column_text(stmt,3) ? (const char*)sqlite3_column_text(stmt,3) : ""},
                {"muscle_group", sqlite3_column_text(stmt,4) ? (const char*)sqlite3_column_text(stmt,4) : ""}
                });
        }
        sqlite3_finalize(stmt);
        json_res(res, 200, arr);
        });

    // ── POST /api/workouts  (create) ───────────────────────────────────────
    // Body: { "title":"PPL Day 1", "notes":"...", "scheduled_at":"2024-06-25 09:00",
    //         "exercises":[{"exercise_id":1,"sets":4,"reps":8,"weight_kg":80}] }
    svr.Post("/api/workouts", [&db](const httplib::Request& req, httplib::Response& res) {
        auto payload = require_auth(req, res);
        if (payload.empty()) return;
        int user_id = payload["sub"].get<int>();

        json body;
        try { body = json::parse(req.body); }
        catch (...) {
            json_res(res, 400, bad("Invalid JSON")); return;
        }
        if (!body.contains("title")) {
            json_res(res, 400, bad("title required")); return;
        }
        std::string title = body["title"];
        std::string notes = body.value("notes", "");
        std::string scheduled_at = body.value("scheduled_at", "");

        // Insert workout
        sqlite3_stmt* stmt;
        sqlite3_prepare_v2(db.get(),
            "INSERT INTO workouts(user_id,title,notes,scheduled_at) VALUES(?,?,?,?);",
            -1, &stmt, nullptr);
        sqlite3_bind_int(stmt, 1, user_id);
        sqlite3_bind_text(stmt, 2, title.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, notes.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 4, scheduled_at.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        int workout_id = (int)sqlite3_last_insert_rowid(db.get());

        // Insert exercises
        if (body.contains("exercises") && body["exercises"].is_array()) {
            for (auto& ex : body["exercises"]) {
                sqlite3_prepare_v2(db.get(),
                    "INSERT INTO workout_exercises(workout_id,exercise_id,sets,reps,weight_kg,notes) VALUES(?,?,?,?,?,?);",
                    -1, &stmt, nullptr);
                sqlite3_bind_int(stmt, 1, workout_id);
                sqlite3_bind_int(stmt, 2, ex.value("exercise_id", 0));
                sqlite3_bind_int(stmt, 3, ex.value("sets", 1));
                sqlite3_bind_int(stmt, 4, ex.value("reps", 1));
                sqlite3_bind_double(stmt, 5, ex.value("weight_kg", 0.0));
                std::string exnotes = ex.value("notes", "");
                sqlite3_bind_text(stmt, 6, exnotes.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_step(stmt);
                sqlite3_finalize(stmt);
            }
        }
        json_res(res, 201, { {"workout_id", workout_id}, {"message", "Workout created"} });
        });

    // ── GET /api/workouts  (list — active/pending, sorted by schedule) ─────
    svr.Get("/api/workouts", [&db](const httplib::Request& req, httplib::Response& res) {
        auto payload = require_auth(req, res);
        if (payload.empty()) return;
        int user_id = payload["sub"].get<int>();

        // Optional ?status=pending|completed|all
        std::string status_filter = "pending";
        if (req.has_param("status")) status_filter = req.get_param_value("status");

        std::string sql =
            "SELECT id,title,notes,scheduled_at,status,created_at FROM workouts "
            "WHERE user_id=?";
        if (status_filter != "all")
            sql += " AND status='" + status_filter + "'";
        sql += " ORDER BY CASE WHEN scheduled_at='' OR scheduled_at IS NULL THEN 1 ELSE 0 END, scheduled_at;";

        sqlite3_stmt* stmt;
        sqlite3_prepare_v2(db.get(), sql.c_str(), -1, &stmt, nullptr);
        sqlite3_bind_int(stmt, 1, user_id);

        json arr = json::array();
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            arr.push_back({
                {"id",           sqlite3_column_int(stmt,0)},
                {"title",        sqlite3_column_text(stmt,1) ? (const char*)sqlite3_column_text(stmt,1) : ""},
                {"notes",        sqlite3_column_text(stmt,2) ? (const char*)sqlite3_column_text(stmt,2) : ""},
                {"scheduled_at", sqlite3_column_text(stmt,3) ? (const char*)sqlite3_column_text(stmt,3) : ""},
                {"status",       sqlite3_column_text(stmt,4) ? (const char*)sqlite3_column_text(stmt,4) : ""},
                {"created_at",   sqlite3_column_text(stmt,5) ? (const char*)sqlite3_column_text(stmt,5) : ""}
                });
        }
        sqlite3_finalize(stmt);
        json_res(res, 200, arr);
        });

    // ── GET /api/workouts/:id ──────────────────────────────────────────────
    svr.Get(R"(/api/workouts/(\d+))", [&db](const httplib::Request& req, httplib::Response& res) {
        auto payload = require_auth(req, res);
        if (payload.empty()) return;
        int user_id = payload["sub"].get<int>();
        int workout_id = std::stoi(req.matches[1]);

        sqlite3_stmt* stmt;
        sqlite3_prepare_v2(db.get(),
            "SELECT id,title,notes,scheduled_at,status,created_at FROM workouts WHERE id=? AND user_id=?;",
            -1, &stmt, nullptr);
        sqlite3_bind_int(stmt, 1, workout_id);
        sqlite3_bind_int(stmt, 2, user_id);
        if (sqlite3_step(stmt) != SQLITE_ROW) {
            sqlite3_finalize(stmt);
            json_res(res, 404, bad("Workout not found")); return;
        }
        json w = {
            {"id",           sqlite3_column_int(stmt,0)},
            {"title",        sqlite3_column_text(stmt,1) ? (const char*)sqlite3_column_text(stmt,1) : ""},
            {"notes",        sqlite3_column_text(stmt,2) ? (const char*)sqlite3_column_text(stmt,2) : ""},
            {"scheduled_at", sqlite3_column_text(stmt,3) ? (const char*)sqlite3_column_text(stmt,3) : ""},
            {"status",       sqlite3_column_text(stmt,4) ? (const char*)sqlite3_column_text(stmt,4) : ""},
            {"created_at",   sqlite3_column_text(stmt,5) ? (const char*)sqlite3_column_text(stmt,5) : ""}
        };
        sqlite3_finalize(stmt);

        // Fetch exercises for this workout
        sqlite3_prepare_v2(db.get(),
            "SELECT we.id,e.name,e.category,we.sets,we.reps,we.weight_kg,we.notes "
            "FROM workout_exercises we JOIN exercises e ON e.id=we.exercise_id "
            "WHERE we.workout_id=?;",
            -1, &stmt, nullptr);
        sqlite3_bind_int(stmt, 1, workout_id);
        json exarr = json::array();
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            exarr.push_back({
                {"we_id",     sqlite3_column_int(stmt,0)},
                {"name",      sqlite3_column_text(stmt,1) ? (const char*)sqlite3_column_text(stmt,1) : ""},
                {"category",  sqlite3_column_text(stmt,2) ? (const char*)sqlite3_column_text(stmt,2) : ""},
                {"sets",      sqlite3_column_int(stmt,3)},
                {"reps",      sqlite3_column_int(stmt,4)},
                {"weight_kg", sqlite3_column_double(stmt,5)},
                {"notes",     sqlite3_column_text(stmt,6) ? (const char*)sqlite3_column_text(stmt,6) : ""}
                });
        }
        sqlite3_finalize(stmt);
        w["exercises"] = exarr;
        json_res(res, 200, w);
        });

    // ── PUT /api/workouts/:id  (update title/notes/status/schedule) ────────
    svr.Put(R"(/api/workouts/(\d+))", [&db](const httplib::Request& req, httplib::Response& res) {
        auto payload = require_auth(req, res);
        if (payload.empty()) return;
        int user_id = payload["sub"].get<int>();
        int workout_id = std::stoi(req.matches[1]);

        json body;
        try { body = json::parse(req.body); }
        catch (...) {
            json_res(res, 400, bad("Invalid JSON")); return;
        }

        // Only update fields that were sent
        std::string sql = "UPDATE workouts SET updated_at=datetime('now')";
        std::vector<std::string> vals;
        if (body.contains("title")) { sql += ",title=?";        vals.push_back(body["title"]); }
        if (body.contains("notes")) { sql += ",notes=?";        vals.push_back(body["notes"]); }
        if (body.contains("scheduled_at")) { sql += ",scheduled_at=?"; vals.push_back(body["scheduled_at"]); }
        if (body.contains("status")) { sql += ",status=?";       vals.push_back(body["status"]); }
        sql += " WHERE id=? AND user_id=?;";

        sqlite3_stmt* stmt;
        sqlite3_prepare_v2(db.get(), sql.c_str(), -1, &stmt, nullptr);
        int idx = 1;
        for (auto& v : vals) sqlite3_bind_text(stmt, idx++, v.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, idx++, workout_id);
        sqlite3_bind_int(stmt, idx, user_id);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        if (sqlite3_changes(db.get()) == 0) {
            json_res(res, 404, bad("Workout not found")); return;
        }
        json_res(res, 200, { {"message","Workout updated"} });
        });

    // ── DELETE /api/workouts/:id ───────────────────────────────────────────
    svr.Delete(R"(/api/workouts/(\d+))", [&db](const httplib::Request& req, httplib::Response& res) {
        auto payload = require_auth(req, res);
        if (payload.empty()) return;
        int user_id = payload["sub"].get<int>();
        int workout_id = std::stoi(req.matches[1]);

        sqlite3_stmt* stmt;
        sqlite3_prepare_v2(db.get(),
            "DELETE FROM workouts WHERE id=? AND user_id=?;",
            -1, &stmt, nullptr);
        sqlite3_bind_int(stmt, 1, workout_id);
        sqlite3_bind_int(stmt, 2, user_id);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        if (sqlite3_changes(db.get()) == 0) {
            json_res(res, 404, bad("Workout not found")); return;
        }
        json_res(res, 200, { {"message","Workout deleted"} });
        });

    // ── GET /api/workouts/report  (past workouts + volume summary) ─────────
    svr.Get("/api/workouts/report", [&db](const httplib::Request& req, httplib::Response& res) {
        auto payload = require_auth(req, res);
        if (payload.empty()) return;
        int user_id = payload["sub"].get<int>();

        sqlite3_stmt* stmt;
        // Completed workouts with total volume per workout
        sqlite3_prepare_v2(db.get(), R"(
            SELECT w.id, w.title, w.scheduled_at, w.created_at,
                   COUNT(we.id) as exercise_count,
                   COALESCE(SUM(we.sets * we.reps * we.weight_kg), 0) as total_volume_kg
            FROM workouts w
            LEFT JOIN workout_exercises we ON we.workout_id = w.id
            WHERE w.user_id=? AND w.status='completed'
            GROUP BY w.id
            ORDER BY w.scheduled_at DESC;
        )", -1, &stmt, nullptr);
        sqlite3_bind_int(stmt, 1, user_id);

        json workouts = json::array();
        double grand_total = 0;
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            double vol = sqlite3_column_double(stmt, 5);
            grand_total += vol;
            workouts.push_back({
                {"id",             sqlite3_column_int(stmt,0)},
                {"title",          sqlite3_column_text(stmt,1) ? (const char*)sqlite3_column_text(stmt,1) : ""},
                {"scheduled_at",   sqlite3_column_text(stmt,2) ? (const char*)sqlite3_column_text(stmt,2) : ""},
                {"date",           sqlite3_column_text(stmt,3) ? (const char*)sqlite3_column_text(stmt,3) : ""},
                {"exercise_count", sqlite3_column_int(stmt,4)},
                {"total_volume_kg",vol}
                });
        }
        sqlite3_finalize(stmt);

        json_res(res, 200, {
            {"completed_workouts", (int)workouts.size()},
            {"grand_total_volume_kg", grand_total},
            {"workouts", workouts}
            });
        });
}