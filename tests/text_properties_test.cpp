#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_all.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "trysac/property_test_lite/property_test_lite.hpp"

namespace lib = trysac::property_test_lite;

// Property-style tests using Catch2 generators to verify invariants over many random seeds.
TEST_CASE("integer generator always respects bounds", "[gen][property]") {
  const auto min = GENERATE(take(5, random(-100, 100)));
  const auto max = GENERATE(take(5, random(200, 300)));
  REQUIRE(min <= max);
  const auto gen = lib::gen::integer<int>(min, max);
  lib::GenRng rng(static_cast<uint64_t>(GENERATE(take(5, random(1, 100000)))));
  for (int i = 0; i < 1000; ++i) {
    const int x = gen.generate(rng);
    REQUIRE(x >= min);
    REQUIRE(x <= max);
  }
}

TEST_CASE("vector generator sizes within bounds", "[gen][property]") {
  const auto inner = lib::gen::integer<int>(0, 100);
  const auto min_size = GENERATE(take(5, random<std::size_t>(0, 5)));
  const auto max_size = GENERATE(take(5, random<std::size_t>(5, 10)));
  REQUIRE(min_size <= max_size);
  const auto gen = lib::gen::vector(inner, min_size, max_size);
  lib::GenRng rng(static_cast<uint64_t>(GENERATE(take(5, random(1, 100000)))));
  for (int i = 0; i < 100; ++i) {
    const auto v = gen.generate(rng);
    REQUIRE(v.size() >= min_size);
    REQUIRE(v.size() <= max_size);
    for (const int x : v) {
      REQUIRE(x >= 0);
      REQUIRE(x <= 100);
    }
  }
}

TEST_CASE("string generator length and character range", "[gen][property]") {
  const auto min_len = GENERATE(take(5, random<std::size_t>(0, 5)));
  const auto max_len = GENERATE(take(5, random<std::size_t>(5, 10)));
  REQUIRE(min_len <= max_len);
  const auto gen = lib::gen::string(min_len, max_len);
  lib::GenRng rng(static_cast<uint64_t>(GENERATE(take(5, random(1, 100000)))));
  for (int i = 0; i < 100; ++i) {
    const std::string s = gen.generate(rng);
    REQUIRE(s.size() >= min_len);
    REQUIRE(s.size() <= max_len);
    for (const char c : s) {
      REQUIRE(c >= 33);
      REQUIRE(c <= 126);
    }
  }
}
