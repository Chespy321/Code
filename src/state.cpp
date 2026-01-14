#include "state.h"

#include <algorithm>

namespace thudorm {

void AssignmentState::register_room(Room room) {
  rooms.emplace(room.id, room);
  room_to_students.emplace(room.id, std::vector<StudentId>{});
}

void AssignmentState::register_student(Student student) {
  students.emplace(student.id, student);
}

void AssignmentState::assign_room_to_student(const StudentId &student,
                                             const RoomId &room) {
  if (rooms.find(room) == rooms.end()) {
    throw std::invalid_argument("Room " + room + " not registered.");
  }
  if (students.find(student) == students.end()) {
    throw std::invalid_argument("Student " + std::to_string(student) +
                                " not registered.");
  }

  // Update student -> room mapping
  student_to_room[student] = room;

  // Update room -> students list, avoid duplicate entries
  auto &vec = room_to_students[room];
  if (std::find(vec.begin(), vec.end(), student) == vec.end()) {
    vec.push_back(student);
  }
}

std::optional<RoomId> AssignmentState::room_of(const StudentId &student) const {
  auto it = student_to_room.find(student);
  if (it == student_to_room.end())
    return std::nullopt;
  return it->second;
}

const std::vector<StudentId> &
AssignmentState::students_in_room(const RoomId &room) const {
  static const std::vector<StudentId> empty;
  auto it = room_to_students.find(room);
  if (it == room_to_students.end())
    return empty;
  return it->second;
}

const std::unordered_map<StudentId, Student> &
AssignmentState::get_students() const {
  return students;
}

const std::unordered_map<RoomId, Room> &AssignmentState::get_rooms() const {
  return rooms;
}

Value AssignmentState::serialize() const {
  // Return an array of objects: [{ "student": <id>, "room": <room_id>,
  // "department": <dept> }, ...]
  Value assigns = Value::array();
  for (const auto &kv : student_to_room) {
    const StudentId sid = kv.first;
    const RoomId &room = kv.second;

    Value obj = Value::object();
    obj["student"] = sid;
    obj["room"] = room;
    // Lookup department from students map if available
    auto sit = students.find(sid);
    if (sit != students.end()) {
      obj["department"] = sit->second.department;
    }
    assigns.push_back(std::move(obj));
  }
  return assigns;
}

AssignmentState AssignmentState::from_serialized(const Value &value) {
  AssignmentState st;

  // Expect value to be an array of objects with keys: student, room,
  // department, year
  if (!value.is_array())
    return st;

  for (const auto &item : value) {
    if (!item.is_object())
      continue;

    // Parse student id (number or string)
    StudentId sid = 0u;
    if (item.contains("student")) {
      const auto &sv = item["student"];
      assert(sv.is_number_unsigned());
      sid = sv.get<unsigned>();
    }

    // Parse room id
    std::string room;
    if (item.contains("room") && item["room"].is_string()) {
      room = item["room"].get<std::string>();
    }

    // Parse department (optional)
    std::string dept;
    if (item.contains("department") && item["department"].is_string()) {
      dept = item["department"].get<std::string>();
    }

    if (sid != 0u && !room.empty()) {
      // Register student with department/year (if provided/inferred)
      if (st.get_students().find(sid) == st.get_students().end()) {
        Student s;
        s.id = sid;
        s.department = dept;
        st.register_student(std::move(s));
      }

      // Register room with inferred building (prefix before '-') if not already
      // present
      if (st.get_rooms().find(room) == st.get_rooms().end()) {
        std::string building;
        auto pos = room.find('-');
        building = room.substr(0, pos);
        st.register_room(Room{room, building});
      }

      st.assign_room_to_student(sid, room);
    }
  }
  return st;
}

} // namespace thudorm
