#pragma once

#include "serialize.h"
#include "state.h"
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace thudorm {

class Schema;
class Constraint;

/**
 * @brief Base class for all constraints creators in the system.
 * How a constraint works:
 * 1. The system will call from_options() to create a Constraint
 *   instance from JSON options.
 * 2. The system calls step() on each Constraint instance to get
 *   new constraints to apply for the next state.
 * 3. The system runs the solver with the set of new constraints,
 *   producing a new AssignmentState.
 * 4. The system calls calculate_penalty() on each Constraint instance
 *   to compute the penalty for the current state.
 * 5. An iteration is completed. Repeat from step 2 if there are more
 * iterations.
 */
class ConstraintFactory {
public:
  virtual ~ConstraintFactory() = default;
  virtual std::string identifier() const noexcept;

  /**
   * @brief Returns the schema defining the options/parameters
   * for this constraint.
   * The returned schema should describe all configurable parameters
   * of the constraint, and be used for validation and UI generation.
   * @return A reference to the Schema object for this constraint's options.
   */
  virtual const Schema &options_schema() const noexcept = 0;
  /**
   * @brief Returns a JSON object representing the default values for
   * the constraint's parameters, according to the schema.
   * This method should return a complete set of default values
   * for all fields defined in the schema.
   * That is, it should pass validation against the schema.
   * @return A JSON object with default parameter values.
   * @see patch_schema()
   */
  virtual Value defaults() const noexcept = 0;

  Constraint from_options(Value options) const;

  /**
   * @param state The assignment state before the solver is run.
   * @return The evolved constraint, or the same constraint if no change is
   * needed.
   */
  virtual std::vector<Constraint>
  step(const Value &constraint_options, const AssignmentState &state,
       const std::vector<Constraint> &all_constraints) const noexcept;
  /**
   * @brief Compute the penalty for this constraint.
   * @param constraint_options The options for this constraint instance.
   * @param state The assignment state produced by the solver
   * @param all_constraints A view of all constraints currently active; useful
   * for coordination.
   */
  virtual double
  calculate_penalty(const Value &constraint_options,
                    const AssignmentState &after,
                    const std::vector<Constraint> &all_constraints) const = 0;
};

class Constraint {
private:
  const ConstraintFactory &factory_;
  Value options_;
  Constraint(const ConstraintFactory &factory, Value options);
  friend Constraint ConstraintFactory::from_options(Value options) const;

public:
  const ConstraintFactory &factory() const noexcept;
  const Value &options() const noexcept;
};

void visit(const std::vector<Constraint> &constraints,
           std::function<void(const Constraint &)> visitor);

} // namespace thudorm
