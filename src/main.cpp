#include <iostream>
#include "../third_party/httplib.h"
#include "database.h"
#include "auth.h"
#include "workouts.h"

int main() {
    Database db("workout_tracker.db");
    db.initSchema();
    db.seedExercises();
    std::cout << "[DB] Schema ready, exercises seeded.\n";

    httplib::Server svr;

    svr.Get("/ping", [](const httplib::Request&, httplib::Response& res) {
        res.set_content("pong", "text/plain");
        });

    register_auth_routes(svr, db);
    register_workout_routes(svr, db);

    std::cout << "[Server] Listening on http://localhost:8080\n";
    svr.listen("0.0.0.0", 8080);
}