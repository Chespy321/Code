#include "register.h"

#include <cassert>
#include <filesystem>
#include <fstream>

#include "constraints/apply_at_time.h"
#include "constraints/apply_once.h"
#include "constraints/constraint_set.h"
#include "constraints/current_time.h"
#include "constraints/less_move.h"
#include "constraints/manual_assign.h"
#include "constraints/satisfy_layout.h"
#include "constraints/standard.h"
#include "constraints/student_settled.h"
#include "constraints/vacancy_target.h"
#include "generator.h"
#include "layout.h"
#include "registry.h"
#include "serialize.h"
#include "solvers/example.h"
#include "solvers/submitted.h"
#include "store.h"

namespace thudorm {

template <class T> static void register_factory();

void register_factories() {
  register_factory<StudentSettledConstraintFactory>();
  register_factory<ApplyAtTimeConstraintFactory>();
  register_factory<VacancyTargetConstraintFactory>();
  register_factory<ManualAssignConstraintFactory>();
  register_factory<ConstraintSetConstraintFactory>();
  register_factory<CurrentTimeConstraintFactory>();
  register_factory<ApplyOnceConstraintFactory>();
  register_factory<SatisfyLayoutConstraintFactory>();
  register_factory<LessMoveConstraintFactory>();
  register_factory<StandardConstraintFactory>();
}

static void register_solvers() {
  auto &solvers = Registry::instance().solvers;
  solvers["ExampleSolver"] = std::make_unique<ExampleSolver>();
  solvers["SubmittedSolver"] = std::make_unique<SubmittedSolver>();
}

template <class T> static void register_factory() {
  auto &registry = Registry::instance();
  auto factory = std::make_unique<T>();
  auto identifier = factory->identifier();
  auto it = registry.constraint_factories.find(identifier);
  if (it != registry.constraint_factories.end()) {
    throw std::runtime_error("Constraint factory with identifier '" +
                             identifier + "' is already registered.");
  }
  registry.constraint_factories.emplace(std::move(identifier),
                                        std::move(factory));
}

static void validate_factories() {
  for (const auto &[id, factory_ptr] :
       Registry::instance().constraint_factories) {
    const auto &factory = *factory_ptr;
    auto err = factory.options_schema().validate(factory.defaults());
    assert(err == std::nullopt &&
           "Factory defaults must be valid against its own schema");
  }
}

static void load_user_plans(std::filesystem::path data_dir) {
  // Load user plans from data_dir/plans/*.json and register as assignments
  std::filesystem::path plans_dir = std::filesystem::path(data_dir) / "plans";
  std::error_code ec;
  std::filesystem::create_directories(
      plans_dir, ec); // ensure directory exists (no-op if already exists)

  auto &assignments = Registry::instance().assignments;

  for (const auto &entry : std::filesystem::directory_iterator(plans_dir)) {
    if (!entry.is_regular_file())
      continue;
    const auto &path = entry.path();
    if (path.extension() != ".json")
      continue;

    std::ifstream ifs(path);
    if (!ifs.good()) {
      continue;
    }

    Value json_data;
    try {
      ifs >> json_data;
    } catch (...) {
      continue; // skip invalid JSON
    }

    // Use file stem as assignment name
    std::string name = path.stem().string();

    // Store the plan JSON under constraint_results tagged with key "plan"
    // and leave the AssignmentState empty for now (could be extended to
    // deserialize if needed)
    assignments[name] = PlanInfo::from_serialized(json_data);
  }
}

void register_all_components(std::string data_dir) {
  // This must come before plan loading because PlanInfo may contain constraints
  register_factories();
  validate_factories();

  register_solvers();

  load_user_plans(data_dir);
  auto &registry = Registry::instance();
  if (registry.assignments.find("Initial") == registry.assignments.end()) {
    registry.assignments["Initial"] =
        PlanInfo{generate_assignments(registry.layout),
                 {{"standard", 0,
                   registry.constraint_factories["standard"]->defaults()}}};
  }
}
} // namespace thudorm
