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
#include "easywsclient/easywsclient.hpp"
#include "message_handler.h"
#include "register.h"
#include "serialize.h"
#include "solver.h"

namespace ds = thudorm;

int main(int argc, char **argv) {
  using easywsclient::WebSocket;
  std::unique_ptr<WebSocket> ws(WebSocket::from_url(ds::WS_URL));
  if (!ws) {
    std::cerr << "Failed to connect to websocket server at " << ds::WS_URL
              << std::endl;
    return 1;
  }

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
  std::cout << "Using data directory: " << data_dir << "\n";

  ds::register_all_components(data_dir.string());

  // Infinite loop: poll and dispatch using external handler
  while (ws->getReadyState() != WebSocket::CLOSED) {
    ws->poll(1000);
    ws->dispatch([&](const std::string &msg) {
      ds::handle_message(*ws, msg, data_dir);
    });
  }

  return 0;
}
