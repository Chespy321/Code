#include "constraints/constraint_set.h"
#include "registry.h"
#include "schema.h"
#include <map>

namespace thudorm {

class CombineMode : public SchemaString {
public:
  CombineMode()
      : SchemaString("Combine Mode",
                     "Aggregation mode: sum or max (default sum)") {}
  std::optional<std::string> validate(const Value &data) const override {
    auto base_err = SchemaString::validate(data);
    if (base_err.has_value()) {
      return base_err;
    }
    if (data.get<std::string>() != "sum" && data.get<std::string>() != "max") {
      return "Combine mode must be 'sum' or 'max'";
    }
    return std::nullopt;
  }
};

static std::unique_ptr<Schema> g_schema = SchemaDict::make(
    "Constraint Set", "Composite constraint aggregating a list of constraints",
    "constraints",
    std::make_unique<SchemaArray>(
        "Constraints", "List of constraints to evaluate",
        std::make_unique<SchemaConstraint>(
            "Constraint", "Embedded constraint with optional params")),
    "combine", std::make_unique<CombineMode>());

double ConstraintSetConstraintFactory::calculate_penalty(
    const Value &options, const AssignmentState &state,
    const std::vector<Constraint> &all_constraints) const {
  const Value &arr = options["constraints"];
  auto mode = options["combine"].get<std::string>();
  auto &reg = Registry::instance();
  double agg = 0.0;
  if (arr.is_array()) {
    for (const auto &inner : arr) {
      if (!inner.is_object())
        continue;
      std::string id = inner["constraint_type"].get<std::string>();
      auto it = reg.constraint_factories.find(id);
      if (it == reg.constraint_factories.end())
        continue;
      double p =
          it->second->calculate_penalty(inner["value"], state, all_constraints);
      if (mode == "max") {
        agg = std::max(agg, p);
      } else { // sum
        agg += p;
      }
    }
  }
  return agg;
}

const Schema &ConstraintSetConstraintFactory::options_schema() const noexcept {
  return *g_schema;
}
Value ConstraintSetConstraintFactory::defaults() const noexcept {
  return Value{{"constraints", Value::array()}, {"combine", "sum"}};
}

std::vector<Constraint> ConstraintSetConstraintFactory::step(
    const Value &options, const AssignmentState &state,
    const std::vector<Constraint> &all_constraints) const noexcept {
  auto results = Value::array();
  for (auto &inner : options["constraints"]) {
    std::string id = inner["constraint_type"].get<std::string>();
    auto &reg = Registry::instance();
    auto it = reg.constraint_factories.find(id);
    if (it == reg.constraint_factories.end())
      continue;
    for (const auto &c :
         it->second->step(inner["value"], state, all_constraints)) {
      results.push_back({{"constraint_type", c.factory().identifier()},
                         {"value", c.options()}});
    }
  }
  return {from_options(
      {{"constraints", results}, {"combine", options["combine"]}})};
}

} // namespace thudorm
