#include "constraints/apply_once.h"
#include "constraints/constraint_set.h"
#include "registry.h"
#include "schema.h"

namespace thudorm {

static const auto g_schema = std::make_unique<SchemaConstraint>(
    "Apply Once Constraint",
    "Constraint to be executed once. You should probably not add this "
    "manually. Instead, generate it inside step() from other constraints.");

double ApplyOnceConstraintFactory::calculate_penalty(
    const Value &options, const AssignmentState &state,
    const std::vector<Constraint> &all_constraints) const {
  auto &reg = Registry::instance();
  auto it = reg.constraint_factories.find(
      options["constraint_type"].get<std::string>());
  if (it == reg.constraint_factories.end())
    return 0.0;
  return it->second->calculate_penalty(options["value"], state,
                                       all_constraints);
}

const Schema &ApplyOnceConstraintFactory::options_schema() const noexcept {
  return *g_schema;
}
Value ApplyOnceConstraintFactory::defaults() const noexcept {
  return {{"constraint_type", "constraint_set"},
          {"value", ConstraintSetConstraintFactory().defaults()}};
}

std::vector<Constraint> ApplyOnceConstraintFactory::step(
    const Value &options, const AssignmentState &state,
    const std::vector<Constraint> &all_constraints) const noexcept {
  return {};
}

} // namespace thudorm
