#pragma once

#include "state.h"
#include <filesystem>
#include <string>

namespace thudorm {

void save_plan(std::string plan_name, PlanInfo info,
               const std::filesystem::path &data_dir);

}
