#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <stdexcept>
#include <string>
#include <vector>

#include "trysac/property_test_lite/property_test_lite.hpp"

namespace lib = trysac::property_test_lite;

TEST_CASE("reverse twice", "[acceptance]") {
  const auto property = [](const std::vector<int>& values) {
    auto twice = values;
    std::ranges::reverse(twice);
    std::ranges::reverse(twice);
    return twice == values;
  };
  const auto result = lib::check("reverse twice", lib::gen::vector(lib::gen::integer<int>()), property);
  CHECK(result.passed);
  CHECK(result.cases == 100);
  CHECK(result.name == "reverse twice");
  CHECK(lib::format(result).ends_with("replay with seed=" + std::to_string(result.seed)));
}

TEST_CASE("every integer is under 100", "[acceptance]") {
  const auto gen = lib::gen::integer<int>();
  const auto property = [](int x) { return x < 100; };
  const lib::Config config{.seed = 42};
  const auto result = lib::check("every integer is under 100", gen, property, config);
  REQUIRE_FALSE(result.passed);
  CHECK(result.counterexample == "100");
}

TEST_CASE("no vector has an element over 10", "[acceptance]") {
  const auto gen = lib::gen::vector(lib::gen::integer<int>());
  const auto property = [](const std::vector<int>& values) {
    return std::ranges::all_of(values, [](int x) { return x <= 10; });
  };
  const lib::Config config{.seed = 42};
  const auto result = lib::check("no vector has an element over 10", gen, property, config);
  REQUIRE_FALSE(result.passed);
  CHECK(result.counterexample == "[11]");
}

TEST_CASE("Result::gave_up", "[acceptance]") {
  const auto gen = lib::gen::filter(lib::gen::integer<int>(0, 10), [](int value) {
    static_cast<void>(value);
    return false;
  });
  const auto property = [](int value) {
    static_cast<void>(value);
    return true;
  };
  const auto result = lib::check("filter gives up", gen, property);
  CHECK(result.gave_up);
  CHECK_FALSE(result.passed);
  CHECK(result.cases == 0);
}

TEST_CASE("Config{.seed = 42}", "[acceptance]") {
  const auto gen = lib::gen::integer<int>(0, 1000);
  std::vector<int> actual;
  const auto property = [&actual](int x) {
    actual.push_back(x);
    return true;
  };
  const lib::Config config{.seed = 42};
  const auto result = lib::check("Config{.seed = 42}", gen, property, config);
  REQUIRE(result.passed);

  // Computed with an independent implementation of xorshift64*, so every system must produce them.
  const std::vector<int> expected{803, 966, 897, 482, 832, 475, 917, 850, 531, 134};
  REQUIRE(actual.size() == 100);
  actual.resize(expected.size());
  CHECK(actual == expected);
}

TEST_CASE("Result::message", "[acceptance]") {
  const auto gen = lib::gen::integer<int>(0, 10);
  const auto property = [](int value) -> bool {
    static_cast<void>(value);
    throw std::runtime_error("boom");
  };
  const auto result = lib::check("throws", gen, property, lib::Config{.seed = 42});
  REQUIRE_FALSE(result.passed);
  CHECK(result.message == "boom");
}

TEST_CASE("Result::shrinks", "[acceptance]") {
  const auto gen =
      lib::Gen<int>{[](lib::GenRng&) -> int { return 100; }, [](const int& v) -> std::vector<int> { return {v - 1}; }};
  const auto property = [](int x) { return x <= 0; };
  lib::Config config;
  config.seed = 42;
  config.cases = 1;
  config.max_shrinks = 10;
  const auto result = lib::check("limits shrinks", gen, property, config);
  REQUIRE_FALSE(result.passed);
  CHECK(result.shrinks == 10);
}
