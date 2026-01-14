#pragma once

#include "serialize.h"
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace thudorm {

// Student id style: 202XXXXXXX
using StudentId = std::uint32_t;
// RoomId Style: 紫荆学生公寓X号楼-101A
using RoomId = std::string;

struct Room {
  RoomId id;
  std::string building;
};

struct Student {
  StudentId id;
  std::string department;
};

class AssignmentState {
private:
  // Current mapping: student -> assigned room (if any).
  std::unordered_map<StudentId, RoomId> student_to_room;

  // Inverse mapping: room -> list of assigned students.
  // This is redundant but convenient for constraint checks.
  std::unordered_map<RoomId, std::vector<StudentId>> room_to_students;

  std::unordered_map<RoomId, Room> rooms;
  std::unordered_map<StudentId, Student> students;

public:
  AssignmentState() = default;

  void register_room(Room room);
  void register_student(Student student);
  void assign_room_to_student(const StudentId &student, const RoomId &room);

  std::optional<RoomId> room_of(const StudentId &student) const;
  const std::vector<StudentId> &students_in_room(const RoomId &room) const;

  const std::unordered_map<StudentId, Student> &get_students() const;
  const std::unordered_map<RoomId, Room> &get_rooms() const;

  Value serialize() const;
  static AssignmentState from_serialized(const Value &value);
};

struct ConstraintResult {
  std::string constraint_id;
  double penalty;
  Value details;
};

struct PlanInfo {
  AssignmentState state;
  std::vector<ConstraintResult> constraint_results;
  double cumulative_penalty;

  static PlanInfo from_serialized(const Value &value);
  Value serialize() const;
};

} // namespace thudorm
