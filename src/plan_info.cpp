#include "registry.h"

namespace thudorm {

PlanInfo PlanInfo::from_serialized(const Value &value) {
  PlanInfo info;
  // Deserialize assignment state if present
  if (value.contains("state") && value["state"].is_array()) {
    info.state = AssignmentState::from_serialized(value["state"]);
  }
  // Deserialize constraint results
  if (value.contains("constraints") && value["constraints"].is_array()) {
    for (const auto &item : value["constraints"]) {
      ConstraintResult cr;
      cr.constraint_id = item.value("id", std::string{});
      cr.penalty = item.value("penalty", 0.0);
      if (item.contains("details"))
        cr.details = item["details"];
      // find from registry and validate details
      auto it_constraint =
          Registry::instance().constraint_factories.find(cr.constraint_id);
      if (it_constraint == Registry::instance().constraint_factories.end()) {
        throw std::runtime_error("unknown_constraint_factory: " +
                                 cr.constraint_id);
      }
      const ConstraintFactory &factory = *it_constraint->second;
      const Schema &schema = factory.options_schema();
      auto result = schema.validate(cr.details);
      if (result.has_value()) {
        throw std::runtime_error(
            "constraint schema not passed for: " + cr.constraint_id +
            ", error: " + result.value());
      }
      info.constraint_results.push_back(std::move(cr));
    }
  }
  if (value.contains("cumulative_penalty") &&
      value["cumulative_penalty"].is_number()) {
    info.cumulative_penalty = value["cumulative_penalty"].get<double>();
  } else {
    info.cumulative_penalty = 0.0;
    for (const auto &cr : info.constraint_results) {
      info.cumulative_penalty += cr.penalty;
    }
  }
  return info;
}

Value PlanInfo::serialize() const {
  Value out;
  // Serialize state
  out["state"] = state.serialize();

  // Serialize constraint results under "constraints"
  Value constraints = Value::array();
  for (const auto &cr : constraint_results) {
    constraints.push_back({{"id", cr.constraint_id},
                           {"penalty", cr.penalty},
                           {"details", cr.details}});
  }
  out["constraints"] = std::move(constraints);
  out["cumulative_penalty"] = cumulative_penalty;
  return out;
}

} // namespace thudorm