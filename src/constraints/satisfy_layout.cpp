#include "constraints/satisfy_layout.h"
#include "constants.h"
#include "layout.h"
#include "registry.h"
#include "schema.h"
#include <unordered_set>

namespace thudorm {

static std::unique_ptr<Schema> g_schema = SchemaDict::make(
    "Satisfy Layout",
    "A constraint to ensure that the assignment satisfies the layout "
    "requirements.",
    "penalty",
    std::make_unique<SchemaNumber>(
        "Penalty",
        "The penalty incurred for not satisfying the layout requirements."));

double SatisfyLayoutConstraintFactory::calculate_penalty(
    const Value &options, const AssignmentState &state,
    const std::vector<Constraint> &all_constraints) const {
  auto all_rooms_vec = collect_rooms(Registry::instance().layout);
  std::unordered_set<RoomId> all_rooms_set(all_rooms_vec.begin(),
                                           all_rooms_vec.end());
  all_rooms_vec = {}; // free memory
  const auto penalty = options["penalty"].get<double>();
  for (auto &[room_id, room] : state.get_rooms()) {
    // Invalid room according to layout
    if (all_rooms_set.find(room_id) == all_rooms_set.end()) {
      return penalty;
    }
    const auto &students = state.students_in_room(room_id);
    if (students.size() > STUDENTS_PER_ROOM) {
      return penalty;
    }
  }
  return 0.0;
}

const Schema &SatisfyLayoutConstraintFactory::options_schema() const noexcept {
  return *g_schema;
}

Value SatisfyLayoutConstraintFactory::defaults() const noexcept {
  return {{"penalty", VERY_LARGE_PENALTY}};
}

} // namespace thudorm
