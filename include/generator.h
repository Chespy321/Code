#pragma once

#include <optional>

#include "layout.h"
#include "state.h"

namespace thudorm {
AssignmentState
generate_assignments(const Value &layout,
                     std::optional<unsigned> seed = std::nullopt);
}
