#include "constraints/vacancy_target.h"
#include "constants.h"
#include "registry.h"
#include "schema.h"
#include "state.h"
#include <cmath>
#include <iostream>

namespace thudorm {

static const auto g_schema = SchemaDict::make(
    "Vacancy Target", "Vacancy target and bottom line for each building",
    "target",
    std::make_unique<SchemaNumber>("Target %", "Target vacancy rate, e.g. 5.2"),
    "bottom_line",
    std::make_unique<SchemaNumber>("Bottom Line %",
                                   "Bottom line vacancy rate, e.g. 1.5"),
    "soft_penalty",
    std::make_unique<SchemaNumber>("Soft Penalty",
                                   "Penalty per person below target"),
    "hard_penalty",
    std::make_unique<SchemaNumber>("Hard Penalty",
                                   "Penalty per person below bottom line"));

double VacancyTargetConstraintFactory::calculate_penalty(
    const Value &options, const AssignmentState &state,
    const std::vector<Constraint> &) const {
  // Map: building -> (total_beds, vacant_beds)
  std::unordered_map<std::string, std::pair<int, int>> building_stats;
  for (const auto &[room_id, room] : state.get_rooms()) {
    auto &p = building_stats[room.building];
    p.first += STUDENTS_PER_ROOM;
    p.second += state.students_in_room(room_id).size();
  }

  double target = options.value("target", 5.2) / 100;
  double bottom = options.value("bottom_line", 1.5) / 100;
  double soft_penalty = options.value("soft_penalty", 10.0);
  double hard_penalty = options.value("hard_penalty", 50.0);
  double total_penalty = 0.0;

  for (const auto &[building, stats] : building_stats) {
    int total = stats.first;
    int vacant = total - stats.second;
    if (total == 0)
      continue;
    double rate = static_cast<double>(vacant) / total;
    if (rate < target) {
      int below_target = std::ceil(target * total) - vacant;
      total_penalty += below_target * soft_penalty;
    }
    if (rate < bottom) {
      int below_bottom = std::ceil(bottom * total) - vacant;
      total_penalty += below_bottom * hard_penalty;
    }
  }
  return total_penalty;
}

const Schema &VacancyTargetConstraintFactory::options_schema() const noexcept {
  return *g_schema;
}
Value VacancyTargetConstraintFactory::defaults() const noexcept {
  return {{"target", 5.2},
          {"bottom_line", 1.5},
          {"soft_penalty", 10.0},
          {"hard_penalty", 50.0}};
}

} // namespace thudorm
