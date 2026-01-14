#pragma once

#include "constraint.h"
#include "schema.h"

#include <memory>
#include <span>
#include <vector>

namespace thudorm {

class AssignmentSolver {
public:
  virtual AssignmentState
  solve(const AssignmentState &prev_state,
        const std::vector<Constraint> &constraints) const = 0;
};

} // namespace thudorm
