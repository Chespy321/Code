#include "constraints/less_move.h"
#include "constants.h"
#include "schema.h"
#include <unordered_map>

namespace thudorm {

static std::unique_ptr<Schema> g_schema = SchemaDict::make(
    "Less Move", "Encourage solutions with fewer student moves.",
    "move_penalty",
    std::make_unique<SchemaNumber>(
        "Move Penalty", "The penalty incurred for each student move."),
    "hard_penalty",
    std::make_unique<SchemaNumber>("Hard Penalty",
                                   "The penalty incurred if the number of "
                                   "moves exceeds the maximum allowed moves."),
    "max_moves",
    std::make_unique<SchemaNumber>(
        "Max Moves",
        "The maximum number of allowed student moves without penalty."),
    "history",
    std::make_unique<SchemaNoEdit>(std::make_unique<SchemaArray>(
        "History", "List of student information",
        SchemaDict::make(
            "Student Move History", "Details of a student's move history",
            "student_id",
            std::make_unique<SchemaNumber>("Student ID",
                                           "Unique identifier for a student"),
            "last_room_id",
            std::make_unique<SchemaString>(
                "Last Room ID",
                "The room ID the student was assigned to in the previous "
                "assignment"),
            "move_count",
            std::make_unique<SchemaNumber>(
                "Move Count", "The number of times the student has moved")))));

const Schema &LessMoveConstraintFactory::options_schema() const noexcept {
  return *g_schema;
}

Value LessMoveConstraintFactory::defaults() const noexcept {
  return Value{
      {"move_penalty", 1.0},
      {"hard_penalty", VERY_LARGE_PENALTY},
      {"max_moves", 2},
      {"history", Value::array()},
  };
}

std::vector<Constraint> LessMoveConstraintFactory::step(
    const Value &options, const AssignmentState &state,
    const std::vector<Constraint> &all_constraints) const noexcept {
  std::unordered_map<StudentId, Value> history;
  for (auto &item : options["history"]) {
    StudentId student_id = item["student_id"].get<StudentId>();
    history[student_id] = item;
  }
  std::unordered_map<StudentId, Value> history2;
  for (auto &[student_id, student] : state.get_students()) {
    auto room_opt = state.room_of(student_id);
    if (!room_opt.has_value()) {
      continue;
    }
    auto it = history.find(student_id);
    if (it == history.end()) {
      history2[student_id] = Value{
          {"student_id", student_id},
          {"last_room_id", room_opt.value()},
          {"move_count", 0},
      };
    } else {
      // Existing student; check for move
      auto record = it->second;
      int move_count = record["move_count"].get<int>();
      if (record["last_room_id"].get<RoomId>() != room_opt.value()) {
        record["last_room_id"] = room_opt.value();
        record["move_count"] = move_count + 1;
      }
      history2[student_id] = record;
    }
  }
  history.clear(); // free memory
  auto updated_history = Value::array();
  for (auto &[_, record] : history2) {
    updated_history.push_back(record);
  }
  return {from_options({
      {"move_penalty", options["move_penalty"]},
      {"hard_penalty", options["hard_penalty"]},
      {"max_moves", options["max_moves"]},
      {"history", updated_history},
  })};
}

double LessMoveConstraintFactory::calculate_penalty(
    const Value &options, const AssignmentState &state,
    const std::vector<Constraint> &all_constraints) const {
  int move_count = 0;
  int exceed_count = 0;
  const auto max_moves = options["max_moves"].get<int>();
  for (auto &item : options["history"]) {
    StudentId student_id = item["student_id"].get<StudentId>();
    auto current_room = state.room_of(student_id);
    if (current_room.has_value() &&
        current_room != item["last_room_id"].get<RoomId>()) {
      int student_move_count = item["move_count"].get<int>();
      if (student_move_count == max_moves) {
        // Exceeded max moves only count once
        exceed_count += 1;
      }
      move_count += 1;
    }
  }
  printf("move penalty: %d\n", move_count);
  return move_count * options["move_penalty"].get<double>() +
         exceed_count * options["hard_penalty"].get<double>();
}

} // namespace thudorm
