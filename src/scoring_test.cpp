#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "constants.h"
#include "message_handler.h"
#include "register.h"
#include "registry.h"
#include "serialize.h"

namespace ds = thudorm;

int main(int argc, char **argv) {
  // Determine data directory and show user
  namespace fs = std::filesystem;
  fs::path cwd = fs::current_path();
  fs::path data_dir = cwd / "thudorm_data";
  // make dir if not exists
  std::error_code ec;
  fs::create_directories(data_dir, ec);
  if (ec) {
    std::cerr << "Failed to create data directory at " << data_dir << ": "
              << ec.message() << std::endl;
    return 1;
  }
  ds::register_all_components(data_dir.string());

  auto &reg = ds::Registry::instance();

  // Check if SubmittedSolver exists
  auto it_solver = reg.solvers.find("SubmittedSolver");
  if (it_solver == reg.solvers.end()) {
    std::cerr << "SubmittedSolver not found in registry. Available solvers:"
              << std::endl;
    for (const auto &[name, _] : reg.solvers) {
      std::cerr << "  - " << name << std::endl;
    }
    return 1;
  }

  // Get initial plan
  auto it_plan = reg.assignments.find("Initial");
  if (it_plan == reg.assignments.end()) {
    std::cerr << "Initial plan not found in registry" << std::endl;
    return 1;
  }

  // Extract initial state and constraints
  ds::AssignmentState current_state = it_plan->second.state;
  std::vector<ds::Constraint> constraint_objs;
  for (const auto &cr : it_plan->second.constraint_results) {
    auto it_constraint = reg.constraint_factories.find(cr.constraint_id);
    if (it_constraint != reg.constraint_factories.end()) {
      constraint_objs.push_back(
          it_constraint->second->from_options(cr.details));
    }
  }

  std::cout << "Starting scoring test with SubmittedSolver" << std::endl;
  std::cout << "Initial state: " << current_state.get_students().size()
            << " students, " << current_state.get_rooms().size() << " rooms"
            << std::endl;
  std::cout << std::endl;

  // Run solver for multiple iterations
  int num_iterations = 5;
  double cumulative_penalty = 0.0;

  for (int i = 0; i < num_iterations; ++i) {
    reg.register_all_rooms_to(current_state);
    // Step constraints forward
    std::vector<ds::Constraint> new_constraints;
    new_constraints.reserve(constraint_objs.size());
    for (const auto &constraint : constraint_objs) {
      for (auto &c : constraint.factory().step(
               constraint.options(), current_state, constraint_objs)) {
        new_constraints.push_back(std::move(c));
      }
    }
    constraint_objs = std::move(new_constraints);

    // Solve to get new state
    ds::AssignmentState new_state =
        it_solver->second->solve(current_state, constraint_objs);

    // Calculate penalties for this iteration
    double iteration_penalty = 0.0;
    ds::visit(constraint_objs, [&](const ds::Constraint &constraint) {
      double penalty = constraint.factory().calculate_penalty(
          constraint.options(), new_state, constraint_objs);
      iteration_penalty += penalty;
      cumulative_penalty += penalty;
    });

    std::cout << "Iteration " << (i + 1) << ": " << iteration_penalty
              << " penalty" << std::endl;

    // Update state for next iteration
    current_state = std::move(new_state);
  }

  std::cout << std::endl;
  std::cout << "=== Final Results ===" << std::endl;
  std::cout << "Total iterations: " << num_iterations << std::endl;
  std::cout << "Cumulative penalty: " << cumulative_penalty << std::endl;
  std::cout << "Average penalty per iteration: "
            << (cumulative_penalty / num_iterations) << std::endl;
  std::cout << std::endl;

  // Scoring logic: Two-tier system
  std::cout << "=== Scoring ===" << std::endl;

  double score = 0.0;
  const double FULL_MARK_THRESHOLD =
      500.0; // Requires cost-benefit optimization
  const double MILESTONE_THRESHOLD = 5000.0;  // Proper constraint handling
  const double ZERO_MARK_THRESHOLD = 50000.0; // Basic working solver
  const double MAX_SCORE = 80.0;

  if (cumulative_penalty < FULL_MARK_THRESHOLD) {
    // Full marks: 80 points
    // Requires cost-benefit analysis and smart vacancy optimization
    score = MAX_SCORE;
  } else if (cumulative_penalty < MILESTONE_THRESHOLD) {
    // First tier: 40-80 points (linear from 500 to 5,000)
    // Requires proper constraint handling with optimization
    score = 40.0 + 40.0 * (MILESTONE_THRESHOLD - cumulative_penalty) /
                       (MILESTONE_THRESHOLD - FULL_MARK_THRESHOLD);
  } else if (cumulative_penalty < ZERO_MARK_THRESHOLD) {
    // Second tier: 0-40 points (linear from 5,000 to 200,000)
    // Basic working solver with all constraints
    score = 40.0 * (ZERO_MARK_THRESHOLD - cumulative_penalty) /
            (ZERO_MARK_THRESHOLD - MILESTONE_THRESHOLD);
  } else {
    // Zero marks
    score = 0.0;
  }

  std::cout << "Score: " << score << " / " << MAX_SCORE << std::endl;
  std::cout << std::endl;

  // Reference points
  std::cout << "Reference milestones:" << std::endl;
  std::cout
      << "  penalty < 500: Full marks (80 pts) - Cost-benefit optimization"
      << std::endl;
  std::cout << "  penalty < 1,000: Excellent (75+ pts) - Smart vacancy handling"
            << std::endl;
  std::cout << "  penalty < 5,000: Good (40+ pts) - Proper constraints & "
               "graduate exceptions"
            << std::endl;
  std::cout << "  penalty < 10,000: Pass (35+ pts) - Basic solver correctness"
            << std::endl;
  std::cout << "  penalty < 50,000: Minimal (>0 pts) - Working implementation"
            << std::endl;
  std::cout << "  penalty >= 50,000: Fail (0 pts)" << std::endl;
  std::cout << "  ExampleSolver baseline: ~502,870 penalty" << std::endl;

  return 0;
}
