#include "constraints/standard.h"
#include "constants.h"
#include "registry.h"

namespace thudorm {

Value StandardConstraintFactory::defaults() const noexcept {
  auto &factories = Registry::instance().constraint_factories;
  return {{"combine", "sum"},
          {"constraints",
           {{{"constraint_type", "current_time"},
             {"value", factories["current_time"]->defaults()}},
            {{"constraint_type", "less_move"},
             {"value", factories["less_move"]->defaults()}},
            {{"constraint_type", "apply_at_time"},
             {"value",
              {{"execute_at_year", 2025},
               {"inner",
                {{"constraint_type", "manual_assign"},
                 {"value",
                  {{"student_id", 2024006519},
                   {"room_id", "紫荆学生公寓8号楼-317B"},
                   {"penalty", VERY_LARGE_PENALTY}}}}}}}},
            {{"constraint_type", "satisfy_layout"},
             {"value", factories["satisfy_layout"]->defaults()}},
            {
                {"constraint_type", "student_settled"},
                {"value",
                 {{"penalty", VERY_LARGE_PENALTY},
                  {"existing_students", Value::array()},
                  {"graduate_exceptions",
                   {{
                        {"student_id", 2021002277},
                        {"graduation_year", 2027},
                    },
                    {
                        {"student_id", 2023001087},
                        {"graduation_year", 2024},
                    }}}}},
            },
            {{"constraint_type", "vacancy_target"},
             {"value", factories["vacancy_target"]->defaults()}}}}};
}

} // namespace thudorm
