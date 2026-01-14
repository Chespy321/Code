#include "constraints/apply_at_time.h"
#include "constraints/constraint_set.h"
#include "constraints/current_time.h"
#include "registry.h"
#include "schema.h"

namespace thudorm {

static const auto g_schema = SchemaDict::make(
    "Time Delayed", "Execute an embedded constraint only at the specified time",
    "execute_at_year",
    std::make_unique<SchemaNumber>("Execute At Year",
                                   "Execute inner constraint at this year"),
    "inner",
    std::make_unique<SchemaConstraint>(
        "Inner Constraint", "Constraint to be executed when time is reached"));

double ApplyAtTimeConstraintFactory::calculate_penalty(
    const Value &options, const AssignmentState &state,
    const std::vector<Constraint> &all_constraints) const {
  int execute_at = options.value("execute_at_year", 0);
  auto current_opt = get_current_time(all_constraints);
  if (!current_opt.has_value())
    return 0.0;
  int current = current_opt.value();
  if (current != execute_at)
    return 0.0;
  const auto &inner = options["inner"];
  auto &reg = Registry::instance();
  auto it = reg.constraint_factories.find(
      inner["constraint_type"].get<std::string>());
  if (it == reg.constraint_factories.end())
    return 0.0;
  return it->second->calculate_penalty(inner["value"], state, all_constraints);
}

const Schema &ApplyAtTimeConstraintFactory::options_schema() const noexcept {
  return *g_schema;
}
Value ApplyAtTimeConstraintFactory::defaults() const noexcept {
  return {{"execute_at_year", 2024},
          {"inner",
           {{"constraint_type", "constraint_set"},
            {"value", ConstraintSetConstraintFactory().defaults()}}}};
}

std::vector<Constraint> ApplyAtTimeConstraintFactory::step(
    const Value &options, const AssignmentState &state,
    const std::vector<Constraint> &all_constraints) const noexcept {
  auto current_opt = get_current_time(all_constraints);
  if (!current_opt.has_value()) {
    return {};
  }
  int current = current_opt.value();
  int execute_at = options["execute_at_year"];
  if (current + 1 == execute_at) {
    auto &factories = Registry::instance().constraint_factories;
    auto constraints = factories[options["inner"]["constraint_type"]]->step(
        options["inner"]["value"], state, all_constraints);
    auto &apply_once_factory = *factories["apply_once"];
    std::vector<Constraint> result;
    for (auto &c : constraints) {
      result.push_back(apply_once_factory.from_options(
          {{"constraint_type", c.factory().identifier()},
           {"value", c.options()}}));
    }
    return result;
  }
  return {from_options(options)};
}

} // namespace thudorm
