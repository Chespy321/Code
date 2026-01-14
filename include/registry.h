#pragma once

#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "constraint.h"
#include "serialize.h"
#include "solver.h"
#include "state.h"

namespace thudorm {

// Unified registry with public maps for compact access
class Registry {
private:
  Registry();

public:
  // Singleton Pattern: get the global instance
  static Registry &instance();

  const Value layout;
  // Public maps for direct access
  std::unordered_map<std::string, PlanInfo> assignments;
  std::unordered_map<std::string, std::unique_ptr<ConstraintFactory>>
      constraint_factories;
  std::unordered_map<std::string, Constraint> saved_constraints;
  std::unordered_map<std::string, std::unique_ptr<AssignmentSolver>> solvers;

  void register_all_rooms_to(AssignmentState &) const;
};

} // namespace thudorm
