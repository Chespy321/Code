#pragma once
#include "constraint.h"

namespace thudorm {

class SatisfyLayoutConstraintFactory : public ConstraintFactory {
public:
  std::string identifier() const noexcept override { return "satisfy_layout"; }
  double calculate_penalty(
      const Value &constraint_options, const AssignmentState &state,
      const std::vector<Constraint> &all_constraints) const override;
  const Schema &options_schema() const noexcept override;
  Value defaults() const noexcept override;
};

} // namespace thudorm
