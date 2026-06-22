#pragma once
#include "../third_party/httplib.h"
#include "database.h"

void register_workout_routes(httplib::Server& svr, Database& db);