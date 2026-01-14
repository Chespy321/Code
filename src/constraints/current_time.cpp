#include "constraints/current_time.h"

namespace thudorm {

static std::unique_ptr<Schema> g_schema = SchemaDict::make(
    "Current Time", "Provides the current time information", "current_year",
    std::make_unique<SchemaNumber>("Current Year",
                                   "The current year in the simulation"));

double CurrentTimeConstraintFactory::calculate_penalty(
    const Value &, const AssignmentState &,
    const std::vector<Constraint> &) const {
  return 0.0; // This constraint does not impose a penalty itself.
}
const Schema &CurrentTimeConstraintFactory::options_schema() const noexcept {
  return *g_schema;
}

Value CurrentTimeConstraintFactory::defaults() const noexcept {
  return Value{{"current_year", 2023}};
}

std::vector<Constraint> CurrentTimeConstraintFactory::step(
    const Value &options, const AssignmentState &,
    const std::vector<Constraint> &) const noexcept {
  return {
      from_options({{"current_year", options["current_year"].get<int>() + 1}})};
}

std::optional<int>
get_current_time(const std::vector<Constraint> &all_constraints) {
  std::optional<int> current_time;
  visit(all_constraints, [&](const Constraint &constraint) {
    if (dynamic_cast<const CurrentTimeConstraintFactory *>(
            &constraint.factory()) != nullptr) {
      current_time = constraint.options().at("current_year").get<int>();
    }
  });
  return current_time;
}

} // namespace thudorm
