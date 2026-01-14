#include "message_handler.h"
#include "constants.h"
#include "layout.h"
#include "registry.h"
#include "store.h"

#include <filesystem>
#include <fstream>
#include <iostream>

namespace thudorm {

using crypto::sha256;
using crypto::to_hex;

static std::string load_secret_from(const std::filesystem::path &data_dir) {
  std::string secret;
  std::error_code ec;
  auto secret_path = data_dir / "secret.txt";
  if (std::filesystem::exists(secret_path, ec) && !ec) {
    std::ifstream fin(secret_path);
    if (fin) {
      std::getline(fin, secret);
      while (!secret.empty() &&
             (secret.back() == '\n' || secret.back() == '\r' ||
              secret.back() == ' ' || secret.back() == '\t'))
        secret.pop_back();
    }
  }
  return secret;
}

static void delete_plan(std::string plan_name,
                        const std::filesystem::path &data_dir) {
  std::error_code ec;
  auto plans_dir = data_dir / "plans";
  auto target_path = plans_dir / (plan_name + ".json");
  if (std::filesystem::exists(target_path, ec) && !ec) {
    std::filesystem::remove(target_path, ec);
    if (ec) {
      throw std::runtime_error("failed_to_delete_plan_file");
    }
  }
  auto &reg = Registry::instance();
  reg.assignments.erase(plan_name);
}

static void delete_plan_iterations(std::string start_plan,
                                   const std::filesystem::path &data_dir) {
  auto &reg = Registry::instance();
  std::vector<std::string> to_delete;
  for (auto &[plan_name, info] : reg.assignments) {
    // if plan_name is start_plan#something, delete the plan
    if (plan_name.find(start_plan + "#") == 0) {
      to_delete.push_back(plan_name);
    }
  }
  for (const auto &plan_name : to_delete) {
    delete_plan(plan_name, data_dir);
  }
}

static void run_solver(const Value &req,
                       const std::filesystem::path &data_dir) {
  // expect { solver: string, start_plan: string, num_iterations: int }
  std::string solver_id = req.value("solver", std::string{});
  std::string start_plan = req.value("start_plan", std::string{});
  int num_iterations = req.value("num_iterations", 10);
  if (solver_id.empty()) {
    throw std::runtime_error("missing_solver_id");
  }
  if (start_plan.empty()) {
    throw std::runtime_error("missing_start_plan");
  }
  // delete iterations of start_plan if any
  auto &reg = Registry::instance();
  delete_plan_iterations(start_plan, data_dir);
  auto it_solver = reg.solvers.find(solver_id);
  if (it_solver == reg.solvers.end()) {
    throw std::runtime_error("solver_not_found");
  }
  auto it_plan = reg.assignments.find(start_plan);
  if (it_plan == reg.assignments.end()) {
    throw std::runtime_error("start_plan_not_found");
  }
  // construct list of constraints from constraint results
  AssignmentState current_state = it_plan->second.state;
  std::vector<Constraint> constraint_objs;
  for (const auto &cr : it_plan->second.constraint_results) {
    auto it_constraint = reg.constraint_factories.find(cr.constraint_id);
    if (it_constraint != reg.constraint_factories.end()) {
      constraint_objs.push_back(
          it_constraint->second->from_options(cr.details));
    }
  }
  double cumulative_penalty = 0.0;
  for (int i = 0; i < num_iterations; ++i) {
    reg.register_all_rooms_to(current_state);
    {
      std::vector<Constraint> new_constraints;
      new_constraints.reserve(constraint_objs.size());
      for (const auto &constraint : constraint_objs) {
        for (auto &c : constraint.factory().step(
                 constraint.options(), current_state, constraint_objs)) {
          new_constraints.push_back(std::move(c));
        }
      }
      constraint_objs = std::move(new_constraints);
    }
    PlanInfo new_info;
    new_info.state = it_solver->second->solve(current_state, constraint_objs);
    for (const auto &constraint : constraint_objs) {
      ConstraintResult cr;
      cr.constraint_id = constraint.factory().identifier();
      cr.penalty = constraint.factory().calculate_penalty(
          constraint.options(), new_info.state, constraint_objs);
      cr.details = constraint.options();
      cumulative_penalty += cr.penalty;
      new_info.constraint_results.push_back(std::move(cr));
    }
    new_info.cumulative_penalty = cumulative_penalty;
    save_plan(start_plan + "#" + std::to_string(i + 1), new_info, data_dir);
    current_state = std::move(new_info.state);
  }
}

void handle_message(easywsclient::WebSocket &ws, const std::string &raw_message,
                    const std::filesystem::path &data_dir) {
  Value req;
  req = Value::parse(raw_message);
  if (req.contains("action") && req["action"] == "error") {
    std::string message = req.value("message", std::string{});
    std::cerr << "Received error from server: " << message << std::endl;
    return; // no response needed
  }
  if (!req.contains("req_id") || !req.contains("action")) {
    throw std::runtime_error("Invalid request: missing req_id or action");
  }
  Value resp;
  resp["req_id"] = req["req_id"]; // echo
  std::string action = req["action"].get<std::string>();
  auto &reg = Registry::instance();
  if (action == "auth_challenge" || action == "new_room") {
    std::string salt = req.value("salt", std::string{});
    std::string method = req.value("method", std::string("sha256"));
    std::string secret = action == "auth_challenge"
                             ? load_secret_from(data_dir)
                             : req.value("secret", std::string{});
    if (action == "new_room") {
      // store the new secret for future connections
      auto secret_path = data_dir / "secret.txt";
      std::ofstream fout(secret_path, std::ios::trunc);
      if (!fout) {
        throw std::runtime_error("failed_to_open_secret_file");
      } else {
        fout << secret << std::endl;
      }
    }
    // No methods can counter MITM without TLS.
    // Here we use secret to allow sharing the URL
    // without allowing everyone to connect.
    if (secret.empty()) {
      resp["ok"] = true;
      resp["result"] = "no_secret";
    } else if (method != "sha256") {
      throw std::runtime_error("unsupported_method");
    } else if (salt.empty()) {
      throw std::runtime_error("missing_salt");
    } else {
      // verifying that the client has the ability to compute the hash
      auto digest = sha256(salt + ":" + secret);
      resp["ok"] = true;
      resp["secret"] = secret;
      resp["hash"] = to_hex(digest);
      resp["algo"] = method;
      std::cout << "Connected to server. Visit " << WEB_URL
                << "/?token=" << to_hex(sha256(secret))
                << " to access the UI.\n";
    }
  } else if (action == "ping") {
    resp["ok"] = true;
    resp["pong"] = true;
  } else if (action == "list_assignments") {
    resp["ok"] = true;
    Value names = Value::array();
    for (const auto &kv : Registry::instance().assignments) {
      names.push_back(kv.first);
    }
    resp["assignment_names"] = std::move(names);
  } else if (action == "list_saved_constraints") {
    resp["ok"] = true;
    Value names = Value::array();
    for (const auto &kv : Registry::instance().saved_constraints) {
      names.push_back(kv.first);
    }
    resp["saved_constraint_names"] = std::move(names);
  } else if (action == "list_solvers") {
    // Return the list of available solver identifiers
    resp["ok"] = true;
    Value names = Value::array();
    for (const auto &kv : Registry::instance().solvers) {
      names.push_back(kv.first);
    }
    resp["solver_names"] = std::move(names);
  } else if (action == "duplicate_plan") {
    // Duplicate an assignment plan: copy from old_name to new_name in
    // Registry::assignments
    std::string old_name = req.value("old_name", std::string{});
    std::string new_name = req.value("new_name", std::string{});
    if (old_name.empty()) {
      throw std::runtime_error("missing_old_name");
    }
    if (new_name.empty()) {
      throw std::runtime_error("missing_new_name");
    }
    auto it_old = reg.assignments.find(old_name);
    if (it_old == reg.assignments.end()) {
      resp["ok"] = false;
      resp["error"] = "assignment_not_found";
      resp["message"] = std::string("Source assignment not found: ") + old_name;
    } else if (reg.assignments.find(new_name) != reg.assignments.end()) {
      resp["ok"] = false;
      resp["error"] = "assignment_already_exists";
      resp["message"] =
          std::string("Target assignment already exists: ") + new_name;
    } else {
      // Persist using save_plan helper, handling errors consistently
      try {
        save_plan(new_name, it_old->second, data_dir);
        resp["ok"] = true;
        resp["old_name"] = old_name;
        resp["new_name"] = new_name;
      } catch (const std::exception &e) {
        resp["ok"] = false;
        resp["error"] = "io_error";
        resp["message"] = e.what();
        // Roll back in-memory insert to keep consistency with disk
        reg.assignments.erase(new_name);
      }
    }
  } else if (action == "list_constraint_factories") {
    // Return the list of available constraint factory identifiers
    resp["ok"] = true;
    Value names = Value::array();
    for (const auto &kv : Registry::instance().constraint_factories) {
      names.push_back(kv.first);
    }
    resp["constraint_factory_names"] = std::move(names);
  } else if (action == "get_constraint_schema") {
    // Return the options schema and defaults for a given constraint factory
    // Accept either 'id' or 'name' for the constraint identifier
    std::string id = req.value("id", std::string{});
    if (id.empty()) {
      throw std::runtime_error("missing_id");
    }
    auto it = reg.constraint_factories.find(id);
    if (it == reg.constraint_factories.end()) {
      resp["ok"] = false;
      resp["error"] = "constraint_factory_not_found";
      resp["id"] = id;
    } else {
      const ConstraintFactory &factory = *it->second;
      const Schema &schema = factory.options_schema();
      SerializedSchema serialized = schema.fields();
      resp["ok"] = true;
      resp["id"] = id;
      resp["schema"] = serialized.value();
      resp["defaults"] = factory.defaults();
    }
  } else if (action == "get_plan") {
    // Return serialized assignment info for a given name
    std::string name = req.value("name", std::string{});
    if (name.empty()) {
      throw std::runtime_error("missing_name");
    }
    auto it = reg.assignments.find(name);
    if (it == reg.assignments.end()) {
      resp["ok"] = false;
      resp["error"] = "assignment_not_found: " + name;
    } else {
      resp["ok"] = true;
      resp["assignment"] = it->second.serialize();
    }
  } else if (action == "get_layout") {
    // Return the default THU dorm layout
    resp["ok"] = true;
    resp["layout"] = reg.layout;
  } else if (action == "run_solver") {
    // Run the solver with given parameters (to be implemented)
    try {
      run_solver(req, data_dir);
      resp["ok"] = true;
    } catch (const std::exception &e) {
      resp["ok"] = false;
      resp["error"] = "solver_error";
      resp["message"] = e.what();
    }
  } else if (action == "delete_plan") {
    std::string plan_name = req.value("name", std::string{});
    if (plan_name.empty()) {
      throw std::runtime_error("missing_plan_name");
    }
    delete_plan(plan_name, data_dir);
    delete_plan_iterations(plan_name, data_dir);
    resp["ok"] = true;
  } else if (action == "save_plan") {
    std::string plan_name = req.value("name", std::string{});
    Value assignment_data = req.value("assignment", Value{});
    if (plan_name.empty()) {
      throw std::runtime_error("missing_plan_name");
    }
    if (assignment_data.is_null()) {
      throw std::runtime_error("missing_assignment_data");
    }
    // Deserialize assignment data
    try {
      PlanInfo info = PlanInfo::from_serialized(assignment_data);
      save_plan(plan_name, std::move(info), data_dir);
      resp["ok"] = true;
    } catch (const std::exception &e) {
      resp["ok"] = false;
      resp["error"] = "io_error";
      resp["message"] = e.what();
    }
  } else if (action == "error") {
    std::string message = req.value("message", std::string{});
    std::cerr << "Received error from server: " << message << std::endl;
    resp["ok"] = true;
  } else {
    throw std::runtime_error(std::string("unknown_action: ") + action);
  }
  ws.send(resp.dump());
}

} // namespace thudorm
