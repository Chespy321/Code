#include "solvers/example.h"
#include "constants.h"
#include "constraints/current_time.h"

namespace thudorm {
AssignmentState
ExampleSolver::solve(const AssignmentState &prev_state,
                     const std::vector<Constraint> &constraints) const {
  std::vector<Student> students;
  for (auto [student_id, student] : prev_state.get_students()) {
    students.push_back(student);
  }
  auto current_year = get_current_time(constraints);
  if (current_year.has_value()) {
    std::vector<Student> students2;
    for (const auto &student : students) {
      // if not graduated
      if (student.id / 1000000 + DEFAULT_UNDERGRAD_YEARS > current_year) {
        students2.push_back(student);
      }
    }
    students = std::move(students2);
  }
  AssignmentState new_state;
  for (auto student : students) {
    new_state.register_student(student);
  }
  for (auto [room_id, room] : prev_state.get_rooms()) {
    new_state.register_room(room);
  }
  for (auto student : students) {
    // assign to a dummy room "Unassigned"
    auto room = prev_state.room_of(student.id);
    if (room.has_value()) {
      new_state.assign_room_to_student(student.id, room.value());
    }
  }
  return std::move(new_state);
}
} // namespace thudorm
