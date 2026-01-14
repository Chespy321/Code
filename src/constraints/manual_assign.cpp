#include "constraints/manual_assign.h"
#include "constants.h"
#include "schema.h"

namespace thudorm {

static std::unique_ptr<Schema> g_schema = SchemaDict::make(
    "Manual Assignment", "A constraint to manually assign students to rooms.",
    "student_id",
    std::make_unique<SchemaNumber>("Student ID",
                                   "Unique identifier for a student"),
    "room_id",
    std::make_unique<SchemaString>("Room ID", "Unique identifier for a room"),
    "penalty",
    std::make_unique<SchemaNumber>("Penalty",
                                   "The penalty incurred for not assigning the "
                                   "student to the specified room."));

double ManualAssignConstraintFactory::calculate_penalty(
    const Value &options, const AssignmentState &state,
    const std::vector<Constraint> &all_constraints) const {
  const auto student_id = options["student_id"].get<StudentId>();
  const auto room_id = options["room_id"].get<RoomId>();
  if (state.room_of(student_id) != room_id) {
    puts("manual assign failed");
    return options["penalty"].get<double>();
  }
  return 0.0;
}

const Schema &ManualAssignConstraintFactory::options_schema() const noexcept {
  return *g_schema;
}

Value ManualAssignConstraintFactory::defaults() const noexcept {
  return {{"student_id", 2000000000},
          {"room_id", "xxx room"},
          {"penalty", VERY_LARGE_PENALTY}};
}

} // namespace thudorm
