#include "constraint.h"
#include "constraints/apply_once.h"
#include "constraints/constraint_set.h"
#include "registry.h"
#include "schema.h"
#include <cassert>

namespace thudorm {

std::string ConstraintFactory::identifier() const noexcept {
  return typeid(*this).name();
}

Constraint ConstraintFactory::from_options(Value options) const {
  // do validate
  auto err = options_schema().validate(options);
  if (err.has_value()) {
    throw std::runtime_error("Invalid options for constraint '" + identifier() +
                             "': " + *err);
  }
  return Constraint{*this, std::move(options)};
}

Constraint::Constraint(const ConstraintFactory &factory, Value options)
    : factory_(factory), options_(std::move(options)) {}

const ConstraintFactory &Constraint::factory() const noexcept {
  return factory_;
}

const Value &Constraint::options() const noexcept { return options_; }

std::vector<Constraint>
ConstraintFactory::step(const Value &options, const AssignmentState &,
                        const std::vector<Constraint> &) const noexcept {
  return {from_options(options)};
}

void visit(const std::vector<Constraint> &constraints,
           std::function<void(const Constraint &)> visitor) {
  for (const auto &constraint : constraints) {
    auto constraint_set_ptr =
        dynamic_cast<const ConstraintSetConstraintFactory *>(
            &constraint.factory());
    if (constraint_set_ptr != nullptr) {
      // recursively visit inner constraints
      Value inner_options = constraint.options();
      if (inner_options["combine"].get<std::string>() == "max") {
        visitor(constraint);
        continue;
      }
      assert(inner_options["combine"].get<std::string>() == "sum");
      std::vector<Constraint> inner_constraints;
      for (const auto &item : inner_options["constraints"]) {
        auto contraint_id = item["constraint_type"].get<std::string>();
        const auto &registry = Registry::instance();
        auto it = registry.constraint_factories.find(contraint_id);
        if (it == registry.constraint_factories.end()) {
          continue; // unknown constraint type
        }
        inner_constraints.push_back(it->second->from_options(item["value"]));
      }
      visit(inner_constraints, visitor);
      continue;
    }
    auto apply_once_ptr =
        dynamic_cast<const ApplyOnceConstraintFactory *>(&constraint.factory());
    if (apply_once_ptr != nullptr) {
      Value inner_options = constraint.options();
      auto contraint_id = inner_options["constraint_type"].get<std::string>();
      const auto &registry = Registry::instance();
      auto it = registry.constraint_factories.find(contraint_id);
      if (it == registry.constraint_factories.end()) {
        continue;
      }
      visitor(it->second->from_options(inner_options["value"]));
      continue;
    }
    visitor(constraint);
  }
}

} // namespace thudorm
