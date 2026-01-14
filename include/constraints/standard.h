#pragma once
#include "constraint_set.h"

namespace thudorm {

class StandardConstraintFactory : public ConstraintSetConstraintFactory {
public:
  std::string identifier() const noexcept override { return "standard"; }
  Value defaults() const noexcept override;
};

} // namespace thudorm
