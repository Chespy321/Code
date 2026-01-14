#pragma once
#include <array>
#include <cstdint>
#include <string>

namespace thudorm::crypto {
// Compute SHA-256 over input string, returning 32-byte digest.
std::array<uint8_t, 32> sha256(const std::string &input);
// Hex encode digest.
std::string to_hex(const std::array<uint8_t, 32> &digest);
} // namespace thudorm::crypto
