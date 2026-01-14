#include <algorithm>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <numeric>
#include <optional>
#include <random>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "constants.h"
#include "generator.h"
#include "layout.h"

namespace thudorm {

static std::vector<std::pair<std::string, double>>
normalize_dist(const std::map<std::string, int> &counts) {
  double total = 0.0;
  for (auto &kv : counts)
    total += kv.second;
  std::vector<std::pair<std::string, double>> dist;
  if (total <= 0.0)
    return dist;
  dist.reserve(counts.size());
  for (auto &kv : counts) {
    dist.emplace_back(kv.first, kv.second / total);
  }
  return dist;
}

static std::string
sample_from_dist(std::mt19937 &rng,
                 const std::vector<std::pair<std::string, double>> &dist) {
  if (dist.empty())
    return std::string{};
  std::uniform_real_distribution<double> uni(0.0, 1.0);
  double r = uni(rng);
  double acc = 0.0;
  for (auto &kv : dist) {
    acc += kv.second;
    if (r <= acc)
      return kv.first;
  }
  return dist.back().first;
}

AssignmentState generate_assignments(const Value &layout,
                                     std::optional<unsigned> seed) {
  std::size_t total_students = 11500;
  AssignmentState state;
  for (const auto &rid : collect_rooms(layout)) {
    state.register_room(Room{rid, rid.substr(0, rid.find('-'))});
  }

  // Embedded global distributions (magic numbers) distilled from dataset
  std::map<std::string, int> dept_counts_global = {
      {"电子系", 666 + 123 + 2},
      {"计算机系", 443 + 6 + 59 + 2},
      {"自动化系", 309 + 28 + 63 + 2},
      {"经管学院", 48 + 241 + 18 + 252},
      {"美术学院", 328 + 282 + 27 + 45},
      {"交叉信息院", 114 + 57 + 94 + 23},
      {"电机系", 216 + 36 + 11},
      {"机械系", 293 + 27 + 1},
      {"生命学院", 51 + 12 + 1 + 203},
      {"工物系", 225 + 60 + 18 + 31},
      {"法学院", 94 + 74 + 2 + 21},
      {"车辆学院", 136 + 17 + 4},
      {"行健书院", 149 + 116 + 51 + 4},
      {"未央书院", 109 + 181 + 37 + 60 + 61 + 150},
      {"致理书院", 292 + 225 + 99},
      {"为先书院", 240 + 82 + 45 + 1},
      {"秀钟书院", 68 + 26},
      {"至善书院", 30 + 20},
      {"笃实书院", 132 + 49 + 33},
      {"外文系", 84 + 48},
      {"药学院", 17},
      {"环境学院", 30},
      {"工业工程系", 10 + 68 + 1},
      {"水利系", 2 + 83},
      {"土木系", 79 + 4},
      {"医学院", 25 + 47 + 1}};
  std::map<std::string, int> year_counts_global = {
      {"2024", 3618}, {"2023", 3602}, {"2022", 3351}, {"2021", 611},
      {"2020", 121},  {"2019", 46},   {"2025", 16},   {"2018", 12},
      {"2016", 1},    {"2017", 1},    {"2015", 1},    {"2008", 1},
      {"2003", 1},    {"1999", 1},    {"1997", 1},    {"1980", 1}};

  auto dept_dist = normalize_dist(dept_counts_global);
  auto year_dist = normalize_dist(year_counts_global);

  // Capacity: embedded typical max per room
  std::size_t inferred_max = STUDENTS_PER_ROOM;

  // Clustering targets (embedded): aim for high same-department roommate ratio
  // and moderate to high HHI (department concentration) across rooms.
  const double target_same_dept_roommate_ratio =
      0.95;                                 // align with analysis stats
  const double base_clustering_bias = 0.75; // baseline acceptance

  // Generate students with dept/year
  std::mt19937 rng(seed.value_or(12345));
  // Reuse distributions to avoid re-creating per-iteration
  std::uniform_real_distribution<double> uni01(0.0, 1.0);
  std::vector<StudentId> students;
  students.reserve(total_students);
  for (std::size_t i = 0; i < total_students; ++i) {
    auto yearStr = sample_from_dist(rng, year_dist);
    auto deptStr = sample_from_dist(rng, dept_dist);
    StudentId sid = std::atoi(yearStr.c_str()) * 1000000 + i;
    students.push_back(sid);
    state.register_student({sid, deptStr});
  }

  // Derive building names and cache room->building index to avoid repeated
  // substr
  std::vector<std::string> buildingNames;
  buildingNames.reserve(state.get_rooms().size());
  std::unordered_map<std::string, std::size_t> buildingIndex; // name -> idx
  std::unordered_map<RoomId, std::size_t>
      roomBuildingIdx; // room -> building idx
  {
    std::unordered_set<std::string> seen;
    for (const auto &[rid, room] : state.get_rooms()) {
      // room.building is already available from registration
      const std::string &b = room.building;
      auto it = buildingIndex.find(b);
      std::size_t idx;
      if (it == buildingIndex.end()) {
        idx = buildingNames.size();
        buildingIndex.emplace(b, idx);
        buildingNames.push_back(b);
      } else {
        idx = it->second;
      }
      roomBuildingIdx.emplace(rid, idx);
    }
  }

  // Constrain departments to appear in only a limited number of buildings
  // Rule of thumb: common departments can span up to 4 buildings, niche ones
  // 1-2. We decide span based on their global share.
  // Use a compact flag vector per department for O(1) membership checks by
  // index
  std::unordered_map<std::string, std::vector<uint8_t>> dept_allowed_flags;
  {
    // Build a distribution for selecting buildings uniformly
    std::vector<std::size_t> indices(buildingNames.size());
    std::iota(indices.begin(), indices.end(), 0);
    for (const auto &kv : dept_dist) {
      const std::string &dept = kv.first;
      double share = kv.second; // 0..1
      int maxBuildings = 1;
      if (share > 0.20)
        maxBuildings = 4; // very common
      else if (share > 0.10)
        maxBuildings = 3; // common
      else if (share > 0.05)
        maxBuildings = 2; // less common
      else
        maxBuildings = 1; // niche
      // Sample without replacement
      std::vector<uint8_t> flags(buildingNames.size(), 0);
      if (!buildingNames.empty()) {
        std::vector<std::size_t> pool = indices;
        std::shuffle(pool.begin(), pool.end(), rng);
        for (int i = 0; i < maxBuildings && i < static_cast<int>(pool.size());
             ++i) {
          flags[pool[i]] = 1;
        }
      }
      dept_allowed_flags.emplace(dept, std::move(flags));
    }
  }

  // Assign students, cluster same dept, and restrict department spread across
  // buildings
  std::vector<RoomId> shuffledRooms;
  shuffledRooms.reserve(state.get_rooms().size());
  for (const auto &[rid, room] : state.get_rooms()) {
    shuffledRooms.push_back(rid);
  }
  std::shuffle(shuffledRooms.begin(), shuffledRooms.end(), rng);

  // Shared availability entry; holds backlinks to all lists where it appears
  struct AvailEntry {
    RoomId rid;
    // For fast removal from all lists where this room appears
    using ListType = std::list<std::shared_ptr<AvailEntry>>;
    std::vector<std::pair<std::reference_wrapper<ListType>, ListType::iterator>>
        hooks;
    // Remove this entry from all lists where it appears
    void remove_from_all_lists() {
      for (auto &hk : hooks) {
        hk.first.get().erase(hk.second);
      }
      hooks.clear();
    }
  };
  // Master list of entries in shuffled order
  std::list<std::shared_ptr<AvailEntry>> masterAvail;
  for (const auto &rid : shuffledRooms) {
    masterAvail.emplace_back(std::make_shared<AvailEntry>(AvailEntry{rid, {}}));
  }
  // Per-department lists referencing shared entries and filtered by allowed
  // buildings
  std::unordered_map<std::string, std::list<std::shared_ptr<AvailEntry>>>
      deptAvail;
  for (const auto &kv : dept_allowed_flags) {
    const auto &dept = kv.first;
    const auto &flags = kv.second;
    auto &lst = deptAvail[dept];
    for (auto it = masterAvail.begin(); it != masterAvail.end(); ++it) {
      const auto &entry = *it;
      std::size_t bidx = roomBuildingIdx[entry->rid];
      if (flags.empty() || flags[bidx]) {
        auto insertedIt = lst.emplace(lst.end(), entry);
        entry->hooks.emplace_back(std::ref(lst), insertedIt);
      }
    }
  }
  // Also hook master list to allow global removal
  for (auto it = masterAvail.begin(); it != masterAvail.end(); ++it) {
    auto &entry = *it;
    entry->hooks.emplace_back(std::ref(masterAvail), it);
  }
  std::unordered_map<RoomId, std::string> room_dept_label;
  // Live statistics: track same-department roommate ratio as we assign
  std::uint64_t total_pairs = 0;     // total roommate pairs formed so far
  std::uint64_t same_dept_pairs = 0; // same-dept roommate pairs formed so far
  auto current_same_dept_ratio = [&]() -> double {
    if (total_pairs == 0)
      return 0.0;
    return static_cast<double>(same_dept_pairs) /
           static_cast<double>(total_pairs);
  };
  auto accept_bias = [&](double current_ratio) -> double {
    // Increase bias when below target, decrease slightly when above
    double delta = target_same_dept_roommate_ratio -
                   current_ratio; // positive if we need more clustering
    double bias = base_clustering_bias + 0.2 * delta; // modest adaptation
    if (bias < 0.10)
      bias = 0.10;
    if (bias > 0.95)
      bias = 0.95;
    return bias;
  };
  // Common assign routine: place student, set label if needed, update stats,
  // and remove hooks on full
  auto assign_into_room = [&](const StudentId sid, const std::string &dept,
                              const RoomId &rid,
                              std::shared_ptr<AvailEntry> entry) {
    auto &vec = state.students_in_room(rid);
    if (vec.empty()) {
      room_dept_label[rid] = dept;
    }
    // Stats before assignment: k existing occupants form k pairs
    std::size_t k = vec.size();
    total_pairs += k;
    same_dept_pairs +=
        std::count_if(vec.begin(), vec.end(), [&](const StudentId other) {
          return state.get_students().at(other).department == dept;
        });
    state.assign_room_to_student(sid, rid);
    if (state.students_in_room(rid).size() >= inferred_max && entry) {
      entry->remove_from_all_lists();
    }
  };
  for (const auto &sid : students) {
    const std::string &dept = state.get_students().at(sid).department;
    const auto &allowedFlags = dept_allowed_flags[dept];
    bool placed = false;
    // First pass: biased selection for rooms labeled with same dept
    if (!placed) {
      // Iterate per-dept list and splice front to back for rotation
      auto &lst = deptAvail[dept];
      for (std::size_t attempt = 0; attempt < lst.size(); ++attempt) {
        if (lst.empty())
          break;
        auto it = lst.begin();
        auto entry = *it;
        const auto &rid = entry->rid;
        auto &vec = state.students_in_room(rid);
        if (vec.size() < inferred_max) {
          auto itLabel = room_dept_label.find(rid);
          if (itLabel != room_dept_label.end() && itLabel->second == dept) {
            double bias = accept_bias(current_same_dept_ratio());
            if (uni01(rng) <= bias) {
              assign_into_room(sid, dept, rid, entry);
              placed = true;
              break;
            }
          }
        }
        lst.splice(lst.end(), lst, it);
      }
    }
    // Second pass: start or fill any room (prefer empty to set label)
    if (!placed) {
      auto &lst = deptAvail[dept];
      for (std::size_t attempt = 0; attempt < lst.size(); ++attempt) {
        if (lst.empty())
          break;
        auto it = lst.begin();
        auto entry = *it;
        const auto &rid = entry->rid;
        auto &vec = state.students_in_room(rid);
        if (vec.size() < inferred_max) {
          assign_into_room(sid, dept, rid, entry);
          placed = true;
          break;
        }
        lst.splice(lst.end(), lst, it);
      }
    }
    // Third pass: scan remaining available rooms respecting allowedFlags
    if (!placed) {
      auto &lst = deptAvail[dept];
      for (const auto &entry : lst) {
        const auto &rid = entry->rid;
        auto &vec = state.students_in_room(rid);
        if (vec.size() < inferred_max) {
          std::size_t bidx = roomBuildingIdx[rid];
          if (!allowedFlags.empty() && !allowedFlags[bidx])
            continue;
          assign_into_room(sid, dept, rid, entry);
          placed = true;
          break;
        }
      }
    }
    // Final pass: any available room (should be rare)
    if (!placed) {
      for (auto &entry : masterAvail) {
        const auto &rid = entry->rid;
        auto &vec = state.students_in_room(rid);
        if (vec.size() < inferred_max) {
          assign_into_room(sid, dept, rid, nullptr);
          placed = true;
          break;
        }
      }
    }
    if (!placed) {
      throw std::runtime_error("Failed to place student " +
                               std::to_string(sid));
    }
  }

  return state;
}

} // namespace thudorm
