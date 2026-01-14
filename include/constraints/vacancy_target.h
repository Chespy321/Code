#pragma once
#include "constraint.h"
#include <string>

namespace thudorm {

class VacancyTargetConstraintFactory : public ConstraintFactory {
public:
  std::string identifier() const noexcept override { return "vacancy_target"; }
  double calculate_penalty(
      const Value &options, const AssignmentState &state,
      const std::vector<Constraint> &all_constraints) const override;
  const Schema &options_schema() const noexcept override;
  Value defaults() const noexcept override;
};

} // namespace thudorm
