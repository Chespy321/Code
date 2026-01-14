#pragma once

#include "constraint.h"
#include "schema.h"

namespace thudorm {

class ConstraintSetConstraintFactory : public ConstraintFactory {
public:
  std::string identifier() const noexcept override { return "constraint_set"; }
  double calculate_penalty(
      const Value &constraint_options, const AssignmentState &state,
      const std::vector<Constraint> &all_constraints) const override;
  const Schema &options_schema() const noexcept override;
  Value defaults() const noexcept override;
  std::vector<Constraint>
  step(const Value &constraint_options, const AssignmentState &state,
       const std::vector<Constraint> &all_constraints) const noexcept override;
};

} // namespace thudorm
