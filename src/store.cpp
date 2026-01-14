#include "store.h"
#include "registry.h"
#include <fstream>

namespace thudorm {

void save_plan(std::string plan_name, PlanInfo info,
               const std::filesystem::path &data_dir) {
  std::error_code ec;
  auto plans_dir = data_dir / "plans";
  std::filesystem::create_directories(plans_dir, ec);
  auto target_path = plans_dir / (plan_name + ".json");
  std::ofstream ofs(target_path, std::ios::trunc);
  if (!ofs.good()) {
    throw std::runtime_error("failed_to_open_plan_file");
  } else {
    Value serialized = info.serialize();
    ofs << serialized.dump(2);
    ofs.flush();
    if (!ofs.good()) {
      throw std::runtime_error("failed_to_write_plan_file");
    }
  }
  auto &reg = Registry::instance();
  reg.assignments[plan_name] = std::move(info);
}

} // namespace thudorm
