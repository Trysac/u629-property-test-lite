// Non-template parts of the library; the templates are defined in the public headers.
#include "trysac/property_test_lite.hpp"  // IWYU pragma: keep

#include <cstddef>
#include <cstdint>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace trysac::property_test_lite {

// The replacement for zero is the 64-bit golden ratio, a usual starting state.
GenRng::GenRng(uint64_t seed) : state_(seed == 0 ? 0x9E3779B97F4A7C15ULL : seed) {}

uint64_t GenRng::next() {
  uint64_t x = state_;
  x ^= x >> 12U;
  x ^= x << 25U;
  x ^= x >> 27U;
  state_ = x;
  return x * 0x2545F4914F6CDD1DULL;
}

namespace detail {
FilterExhaustedError::FilterExhaustedError() : std::runtime_error("filter gave up after 100 attempts") {}

uint64_t random_seed() {
  std::random_device device;
  const uint64_t high = device();
  const uint64_t low = device();
  return (high << 32U) | low;
}

std::string quoted(std::string_view text, char quote) {
  constexpr std::string_view hex = "0123456789abcdef";
  std::string out(1, quote);
  for (const char c : text) {
    const auto byte = static_cast<unsigned char>(c);
    if (c == quote || c == '\\') {
      out += '\\';
      out += c;
    } else if (c == '\n') {
      out += "\\n";
    } else if (c == '\t') {
      out += "\\t";
    } else if (c == '\r') {
      out += "\\r";
    } else if (byte < 0x20U || byte == 0x7FU) {
      out += "\\x";
      out += hex.at(byte / 16U);
      out += hex.at(byte % 16U);
    } else {
      out += c;
    }
  }
  out += quote;
  return out;
}
}  // namespace detail

namespace gen {

Gen<bool> boolean() {
  return Gen<bool>{
      [](GenRng& rng) -> bool { return (rng.next() & 1ULL) != 0; },
      [](const bool& value) { return value ? std::vector<bool>{false} : std::vector<bool>{}; },
  };
}

Gen<std::string> string(std::size_t min_length, std::size_t max_length) {
  if (min_length > max_length) {
    throw std::invalid_argument("gen::string: min_length > max_length");
  }
  const Gen<char> character{
      [](GenRng& rng) { return static_cast<char>(detail::uniform_int<uint8_t>(rng, 33, 126)); },
      [](const char& c) { return detail::shrink_toward<char>(c, 'a'); },
  };
  return map(vector(character, min_length, max_length),
             [](const std::vector<char>& characters) { return std::string(characters.begin(), characters.end()); });
}

}  // namespace gen

std::string format(const Result& result) {
  std::ostringstream oss;
  oss << (result.passed ? "Property passed" : "Property failed");
  if (!result.name.empty()) {
    oss << ": " << result.name;
  }
  oss << '\n';
  if (result.gave_up) {
    oss << "Gave up: " << result.message << '\n';
  }
  oss << "Cases: " << result.cases << '\n';
  if (!result.passed && !result.gave_up) {
    if (!result.counterexample.empty()) {
      oss << "Counterexample: " << result.counterexample << '\n';
    }
    if (!result.message.empty()) {
      oss << "Message: " << result.message << '\n';
    }
  }
  oss << "Shrinks: " << result.shrinks << '\n';
  oss << "replay with seed=" << result.seed;
  return oss.str();
}

}  // namespace trysac::property_test_lite
