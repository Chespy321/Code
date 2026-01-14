#include "layout.h"

namespace thudorm {

static Value full_ab(int floors, int num_rooms_per_floor) {
  Value res = Value::array();
  for (int i = 1; i <= floors; ++i) {
    Value floor = Value::array();
    for (int j = 1; j <= num_rooms_per_floor; ++j) {
      // Format j as two digits with leading zero
      char roomno[3];
      std::snprintf(roomno, sizeof(roomno), "%02d", j);

      floor.push_back(
          {std::to_string(i) + roomno + "A", std::to_string(i) + roomno + "B"});
    }
    res.push_back(floor);
  }
  return res;
}

static Value room_range(int start, int end) {
  Value res = Value::array();
  for (int i = start; i <= end; ++i) {
    res.push_back(std::to_string(i));
  }
  return res;
}

static Value single_room_floors(int floor_from, int floor_to,
                                int num_rooms_per_floor) {
  Value res = Value::array();
  for (int i = floor_from; i <= floor_to; ++i) {
    res.push_back(room_range(i * 100 + 1, i * 100 + num_rooms_per_floor));
  }
  return res;
}

Value array_concat(Value res, const Value &b) {
  for (const auto &item : b) {
    res.push_back(item);
  }
  return res;
}

Value generate_thu_layout() {
  auto data = Value::object();

  data["紫荆学生公寓南区9号楼"] = array_concat(
      {
          room_range(101, 117),
      },
      single_room_floors(2, 6, 23));
  data["紫荆学生公寓南区10号楼"] = array_concat(
      {array_concat(room_range(201, 219), Value::array({{"220A", "220B"}}))},
      single_room_floors(3, 6, 22));
  data["学生公寓南区10北楼"] =
      array_concat({room_range(201, 224)}, single_room_floors(3, 6, 28));
  data["紫荆学生公寓南区11号楼"] = array_concat(
      {
          room_range(101, 117),
      },
      single_room_floors(2, 6, 23));
  data["学生公寓19号楼"] = data["学生公寓20号楼"] = data["学生公寓21号楼"] =
      data["学生公寓22号楼"] = array_concat(
          {
              room_range(101, 110),
          },
          single_room_floors(2, 6, 12));
  data["学生公寓29号楼"] = array_concat(
      {
          room_range(101, 114),
      },
      single_room_floors(2, 6, 17));

  data["紫荆学生公寓1号楼"] =
      array_concat(full_ab(6, 35), {{"701B", {"702A", "702B"}, "703A"},
                                    {"704B", {"705A", "705B"}, "706A"}});
  data["紫荆学生公寓2号楼"] =
      array_concat(full_ab(6, 28), {
                                       {"701B", {"702A", "702B"}, "703A"},
                                   });
  data["紫荆学生公寓3号楼"] =
      array_concat(full_ab(6, 15), {
                                       {"701", {"702A", "702B"}, "703"},
                                   });
  data["紫荆学生公寓4号楼"] =
      array_concat(full_ab(6, 29), {{"701A", {"702A", "702B"}, "703A"},
                                    {"704A", {"705A", "705B"}, "706A"}});
  data["紫荆学生公寓5号楼"] = data["紫荆学生公寓6号楼"] =
      array_concat(full_ab(6, 33), {
                                       {"701A", {"702A", "702B"}, "703A"},
                                   });
  data["紫荆学生公寓7号楼"] = full_ab(6, 12);
  data["紫荆学生公寓8号楼"] =
      array_concat(full_ab(6, 22), {{"701", {"702A", "702B"}, "703"},
                                    {"704", {"705A", "705B"}, "706"}});
  data["紫荆学生公寓9号楼"] =
      array_concat(full_ab(6, 17), {
                                       {"701", {"702A", "702B"}, "703"},
                                   });
  data["紫荆学生公寓10号楼"] =
      array_concat(full_ab(6, 12), {{"701", {"702A", "702B"}, "703"}});
  data["紫荆学生公寓11号楼"] =
      array_concat(full_ab(6, 22), {{"701", {"702A", "702B"}, "703"},
                                    {"704", {"705A", "705B"}, "706"}});
  data["紫荆学生公寓12号楼"] =
      array_concat(full_ab(6, 15), {{"701A", {"702A", "702B"}, "703A"}});
  data["紫荆学生公寓13号楼"] =
      array_concat(full_ab(6, 8), {{"701", {"702A", "702B"}, "703"}});

  return data;
}

// Helper: flatten the layout JSON into list of room ids.
std::vector<RoomId> collect_rooms(const Value &layout) {
  std::vector<RoomId> rooms;
  for (auto it = layout.begin(); it != layout.end(); ++it) {
    const auto &buildingName = it.key();
    const auto &rows = it.value();
    for (const auto &row : rows) {
      if (row.is_array()) {
        for (const auto &cell : row) {
          if (cell.is_string()) {
            rooms.push_back(buildingName + std::string("-") +
                            cell.get<std::string>());
          } else if (cell.is_array()) {
            for (const auto &nested : cell) {
              if (nested.is_string()) {
                rooms.push_back(buildingName + std::string("-") +
                                nested.get<std::string>());
              }
            }
          }
        }
      }
    }
  }
  return rooms;
}

} // namespace thudorm
