#pragma once

#include "easywsclient/easywsclient.hpp"
#include "serialize.h"
#include "sha256.h"
#include <filesystem>
#include <string>

namespace thudorm {
// Handle a single incoming server message. Parses JSON, builds response Value,
// and sends via websocket.
void handle_message(easywsclient::WebSocket &ws, const std::string &raw_message,
                    const std::filesystem::path &data_dir);
} // namespace thudorm
