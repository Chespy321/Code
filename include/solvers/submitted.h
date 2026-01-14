#pragma once

#include "solver.h"

namespace thudorm {

class SubmittedSolver : public AssignmentSolver {
  AssignmentState
  solve(const AssignmentState &prev_state,
        const std::vector<Constraint> &constraints) const override;
};

} // namespace thudorm
