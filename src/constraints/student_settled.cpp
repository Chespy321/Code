#include "constraints/student_settled.h"
#include "constants.h"
#include "constraints/current_time.h"
#include "schema.h"
#include "state.h"
#include <map>

namespace thudorm {

static std::unique_ptr<Schema> g_schema = SchemaDict::make(
    "Student Settled",
    "Ensure students must have a dormitory assigned or graduate at the "
    "appropriate year",
    "penalty",
    std::make_unique<SchemaNumber>(
        "Penalty", "The penalty incurred for each student not being settled."),
    "graduate_exceptions",
    std::make_unique<SchemaArray>(
        "Graduate Exceptions",
        "List of student IDs who are expected to graduate this year and thus "
        "not required to be settled",
        SchemaDict::make("Graduate Exception",
                         "Details of a student expected to graduate",
                         "student_id",
                         std::make_unique<SchemaNumber>(
                             "Student ID", "Unique identifier for a student"),
                         "graduation_year",
                         std::make_unique<SchemaNumber>(
                             "Graduation Year",
                             "The year the student is expected to graduate"))),
    "existing_students",
    std::make_unique<SchemaNoEdit>(std::make_unique<SchemaArray>(
        "Existing Students",
        "List of student IDs who are expected to be settled (not move out)",
        std::make_unique<SchemaNumber>("Student ID",
                                       "Unique identifier for a student"))));

const Schema &StudentSettledConstraintFactory::options_schema() const noexcept {
  return *g_schema;
}

Value StudentSettledConstraintFactory::defaults() const noexcept {
  return Value{
      {"penalty", VERY_LARGE_PENALTY},
      {"graduate_exceptions", Value::array()},
      {"existing_students", Value::array()},
  };
}

std::vector<Constraint> StudentSettledConstraintFactory::step(
    const Value &options, const AssignmentState &state,
    const std::vector<Constraint> &all_constraints) const noexcept {
  auto current_time = get_current_time(all_constraints);
  auto students = Value::array();
  for (auto &[student_id, student] : state.get_students()) {
    students.push_back(student_id);
  }
  Value graduate_exceptions = Value::array();
  if (current_time.has_value()) {
    for (auto it : options["graduate_exceptions"]) {
      auto student_id = it["student_id"].get<StudentId>();
      if (state.get_students().find(student_id) == state.get_students().end()) {
        // Student not found; skip
        continue;
      }
      graduate_exceptions.push_back(it);
    }
  } else {
    graduate_exceptions = options["graduate_exceptions"];
  }
  return {from_options({{"penalty", options["penalty"]},
                        {"graduate_exceptions", graduate_exceptions},
                        {"existing_students", students}})};
}

double StudentSettledConstraintFactory::calculate_penalty(
    const Value &options, const AssignmentState &state,
    const std::vector<Constraint> &all_constraints) const {
  int violate_count = 0;
  auto current_time = get_current_time(all_constraints);
  std::unordered_map<StudentId, int> graduate_exceptions;
  for (const auto &exception : options["graduate_exceptions"]) {
    auto student_id = exception["student_id"].get<StudentId>();
    auto graduation_year = exception["graduation_year"].get<int>();
    graduate_exceptions[student_id] = graduation_year;
  }
  for (const auto &student_id_value : options["existing_students"]) {
    auto student_id = student_id_value.get<StudentId>();
    bool should_be_settled = true;
    if (current_time.has_value()) {
      // If the student has graduated, they don't need to be settled.
      auto enrollment_year = student_id / 1000000;
      auto it = graduate_exceptions.find(student_id);
      const auto graduation_year =
          it != graduate_exceptions.end()
              ? it->second
              : (enrollment_year + DEFAULT_UNDERGRAD_YEARS);
      if (current_time.value() >= graduation_year) {
        should_be_settled = false;
      }
    }
    auto room_opt = state.room_of(student_id);
    if (room_opt.has_value() != should_be_settled) {
      violate_count += 1;
    }
  }
  if(violate_count) {
    puts("student settled failed");
  }
  return violate_count * options["penalty"].get<double>();
}

} // namespace thudorm
