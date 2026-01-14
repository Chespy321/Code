#include "solvers/submitted.h"
#include "constants.h"
#include "constraints/current_time.h"
#include "constraints/vacancy_target.h"
#include "constraint.h"
#include "state.h"
#include <vector>
#include <optional>
#include <string>
#include <stdexcept>
#include <queue>
#include <set>
#include <algorithm>
#include <cmath>

namespace thudorm {

// 辅助函数：从学号（字符串）解析入学年份（处理202XXXXXXX格式）
static int get_enroll_year_from_student_id(const std::string& student_id) {
    if (student_id.size() < 4) {
        throw std::invalid_argument("Invalid student ID format: " + student_id);
    }
    return std::stoi(student_id.substr(0, 4));
}

// 新增：建筑容量管理器（基于max_occupied-已占用排序）
class BuildingCapacityManager {
private:
    struct BuildingCapacity {
        std::string name;
        int total_beds = 0;        // 总床位数
        int max_occupied = 0;      // 最大允许占用数（基于target）
        int current_occupied = 0;  // 当前已占用数
        
        // 计算剩余可分配容量
        int get_available_capacity() const {
            return max_occupied - current_occupied;
        }
        
        // 是否还有空位
        bool has_available_capacity() const {
            return get_available_capacity() > 0;
        }
    };
    
    std::unordered_map<std::string, BuildingCapacity> buildings_;
    double bottom_rate_; // 底线空置率（百分比形式）
    
public:
    BuildingCapacityManager(double bottom_rate = 5.2)
        : bottom_rate_(bottom_rate) {}
    
    void initialize(const std::unordered_map<RoomId, Room>& rooms) {
        buildings_.clear();
        
        // 统计每个建筑的总床位数
        for (const auto& [room_id, room] : rooms) {
            auto& building = buildings_[room.building];
            building.name = room.building;
            building.total_beds += STUDENTS_PER_ROOM;
        }
        
        // 计算每个建筑的最大允许占用数
        for (auto& [name, capacity] : buildings_) {
            // max_occupied = floor(总床位 * (100% - 底线空置率%))
            // 例如：底线5.2% -> 占用率上限为94.8%
            double max_occupied_fraction = 1.0 - (bottom_rate_ / 100.0);
            capacity.max_occupied = static_cast<int>(std::floor(capacity.total_beds * max_occupied_fraction));
            capacity.current_occupied = 0;
        }
    }
    
    void update_occupancy(const std::string& building, int delta) {
        auto it = buildings_.find(building);
        if (it != buildings_.end()) {
            it->second.current_occupied += delta;
        }
    }
    
    // 检查是否可以分配一个学生到建筑
    bool can_assign_to_building(const std::string& building) const {
        auto it = buildings_.find(building);
        if (it != buildings_.end()) {
            return (it->second.current_occupied + 1) <= it->second.max_occupied;
        }
        return false;
    }
    
    // 获取建筑的剩余容量（用于排序）
    int get_available_capacity(const std::string& building) const {
        auto it = buildings_.find(building);
        if (it != buildings_.end()) {
            return it->second.get_available_capacity();
        }
        return 0;
    }
    
    // 按照剩余容量排序（从大到小）
    std::vector<std::string> get_buildings_sorted_by_capacity() const {
        std::vector<std::pair<std::string, int>> building_capacities;
        
        for (const auto& [name, capacity] : buildings_) {
            int available = capacity.get_available_capacity();
            if (available > 0) {
                building_capacities.emplace_back(name, available);
            }
        }
        
        // 按照剩余容量从大到小排序
        std::sort(building_capacities.begin(), building_capacities.end(),
                 [](const auto& a, const auto& b) {
                     return a.second > b.second;
                 });
        
        std::vector<std::string> result;
        for (const auto& [name, capacity] : building_capacities) {
            result.push_back(name);
        }
        
        return result;
    }
    
    // 获取所有建筑信息（调试用）
    const std::unordered_map<std::string, BuildingCapacity>& get_buildings() const {
        return buildings_;
    }
};

// 核心solve函数实现（修改空置率判定部分）
AssignmentState SubmittedSolver::solve(const AssignmentState &prev_state,
                     const std::vector<Constraint> &constraints) const {
    // 1. 提取空置率约束参数
    double vacancy_target = 5.2;
    double vacancy_bottom = 1.5;
    double soft_penalty = 10.0;
    double hard_penalty = 50.0;
    
    for (const auto& constraint : constraints) {
        if (constraint.factory().identifier() == "vacancy_target") {
            const Value& options = constraint.options();
            vacancy_target = options.value("target", 5.2);
            vacancy_bottom = options.value("bottom_line", 1.5);
            soft_penalty = options.value("soft_penalty", 10.0);
            hard_penalty = options.value("hard_penalty", 50.0);
            break;
        }
    }
    
    // 2. 初始化容量管理器
    BuildingCapacityManager capacity_manager(vacancy_target);
    capacity_manager.initialize(prev_state.get_rooms());
    
    // 3. 提取所有学生
    std::vector<std::pair<StudentId, Student>> all_students;
    for (const auto& [student_id, student] : prev_state.get_students()) {
        all_students.emplace_back(student_id, student);
    }
    
    // 4. 处理毕业例外
    std::unordered_map<StudentId, int> graduate_exceptions;
    visit(constraints, [&](const Constraint& constraint) {
        const Value &options = constraint.options();
        if (options.find("graduate_exceptions") != options.end()) {
            for (const auto &exception : options["graduate_exceptions"]) {
                auto student_id = exception["student_id"].get<StudentId>();
                auto graduation_year = exception["graduation_year"].get<int>();
                graduate_exceptions[student_id] = graduation_year;
            }
        }
    });
    
    // 5. 过滤毕业学生
    auto current_time = get_current_time(constraints);
    std::vector<std::pair<StudentId, Student>> active_students;
    
    if (current_time.has_value()) {
        for (const auto& [student_id, student] : all_students) {
            int enrollment_year;
            try {
                enrollment_year = student_id / 1000000;
            } catch (const std::exception&) {
                enrollment_year = current_time.value() - 1;
            }
            
            auto it = graduate_exceptions.find(student_id);
            const auto graduation_year = it != graduate_exceptions.end()
                ? it->second
                : (enrollment_year + DEFAULT_UNDERGRAD_YEARS);
            
            if (current_time.value() < graduation_year) {
                active_students.push_back({student_id, student});
            }
        }
    } else {
        active_students = all_students;
    }
    
    // 6. 初始化新状态
    AssignmentState new_state;
    for (const auto& [room_id, room] : prev_state.get_rooms()) {
        new_state.register_room(room);
    }
    
    for (const auto& [student_id, student] : active_students) {
        new_state.register_student(student);
    }
    
    // 7. 处理manual_assign约束（优先处理）
    std::unordered_map<StudentId, RoomId> manual_assign_map;
    std::set<StudentId> manually_assigned_students;
    
    visit(constraints, [&](const Constraint& constraint) {
        const auto &factory = constraint.factory();
        const auto &options = constraint.options();
        
        if (factory.identifier() == "manual_assign") {
            const auto student_id = options["student_id"].get<StudentId>();
            const auto target_room_id = options["room_id"].get<RoomId>();
            
            manual_assign_map[student_id] = target_room_id;
            manually_assigned_students.insert(student_id);
            
            // 检查学生是否活跃
            bool is_active = false;
            for (const auto& [sid, _] : active_students) {
                if (sid == student_id) {
                    is_active = true;
                    break;
                }
            }
            if (!is_active) return;
            
            // 获取目标房间信息
            auto room_it = prev_state.get_rooms().find(target_room_id);
            if (room_it == prev_state.get_rooms().end()) return;
            
            std::string building_name = room_it->second.building;
            
            // 先分配学生到目标房间
            new_state.assign_room_to_student(student_id, target_room_id);
            
            // 更新建筑占用（增加一个学生）
            capacity_manager.update_occupancy(building_name, 1);
        }
    });
    
    // 8. 保留原有分配（但检查容量限制）
    std::vector<StudentId> unassigned_students;
    std::vector<StudentId> students_to_reassign;
    
    for (const auto& [student_id, student] : active_students) {
        // 跳过已手动分配的学生
        if (manually_assigned_students.find(student_id) != manually_assigned_students.end()) {
            continue;
        }
        
        auto prev_room_opt = prev_state.room_of(student_id);
        if (prev_room_opt.has_value()) {
            RoomId prev_room = prev_room_opt.value();
            
            // 检查房间是否仍然可用且未满
            if (new_state.get_rooms().count(prev_room) > 0 &&
                new_state.students_in_room(prev_room).size() < STUDENTS_PER_ROOM) {
                
                // 获取建筑信息
                auto room_it = new_state.get_rooms().find(prev_room);
                if (room_it != new_state.get_rooms().end()) {
                    std::string building = room_it->second.building;
                    
                    // 检查容量限制：是否可以再分配一个学生到这个建筑
                    if (capacity_manager.can_assign_to_building(building)) {
                        // 容量允许，保留原分配
                        new_state.assign_room_to_student(student_id, prev_room);
                        capacity_manager.update_occupancy(building, 1);
                        continue;
                    }
                }
            }
        }
        
        // 需要重新分配
        students_to_reassign.push_back(student_id);
    }
    
    // 9. 第一阶段：尝试优化分配
    for (const auto& student_id : students_to_reassign) {
        bool assigned = false;
        
        // 尝试按照容量限制分配
        auto sorted_buildings = capacity_manager.get_buildings_sorted_by_capacity();
        
        for (const auto& building : sorted_buildings) {
            if (!capacity_manager.can_assign_to_building(building)) {
                continue;
            }
            
            // 在该建筑中找到可用房间
            for (const auto& [room_id, room] : new_state.get_rooms()) {
                if (room.building == building && 
                    new_state.students_in_room(room_id).size() < STUDENTS_PER_ROOM) {
                    
                    new_state.assign_room_to_student(student_id, room_id);
                    capacity_manager.update_occupancy(building, 1);
                    assigned = true;
                    break;
                }
            }
            
            if (assigned) break;
        }
        
        if (!assigned) {
            unassigned_students.push_back(student_id);
        }
    }
    
    // 10. 第二阶段：兜底分配（按剩余容量排序）
    for (const auto& student_id : unassigned_students) {
        bool assigned = false;
        
        // 按剩余容量排序的建筑列表
        auto sorted_buildings = capacity_manager.get_buildings_sorted_by_capacity();
        
        // 尝试每个建筑
        for (const auto& building : sorted_buildings) {
            // 在该建筑中找到可用房间
            for (const auto& [room_id, room] : new_state.get_rooms()) {
                if (room.building == building && 
                    new_state.students_in_room(room_id).size() < STUDENTS_PER_ROOM) {
                    
                    new_state.assign_room_to_student(student_id, room_id);
                    capacity_manager.update_occupancy(building, 1);
                    assigned = true;
                    break;
                }
            }
            
            if (assigned) break;
        }
        
        // 如果所有房间都满了，强制分配到第一个可用房间
        if (!assigned) {
            for (const auto& [room_id, room] : new_state.get_rooms()) {
                if (new_state.students_in_room(room_id).size() < STUDENTS_PER_ROOM) {
                    new_state.assign_room_to_student(student_id, room_id);
                    capacity_manager.update_occupancy(room.building, 1);
                    break;
                }
            }
        }
    }
    
    return new_state;
}

} // namespace thudorm