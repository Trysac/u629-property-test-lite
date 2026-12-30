#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_exception.hpp>

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "trysac/property_test_lite/property_test_lite.hpp"

namespace lib = trysac::property_test_lite;

TEST_CASE("check passes with all cases", "[check]") {
  const auto gen = lib::gen::integer<int>(0, 100);
  const auto prop = [](int x) { return x >= 0 && x <= 100; };
  const lib::Result r = lib::check("range", gen, prop);
  CHECK(r.passed);
  CHECK_FALSE(r.gave_up);
  CHECK(r.cases == 100);
  CHECK(r.shrinks == 0);
}

TEST_CASE("integer failure shrinks to exactly 100", "[check]") {
  const auto gen = lib::gen::integer<int>();
  const auto prop = [](int x) { return x < 100; };
  lib::Config cfg;
  cfg.seed = 42;
  const lib::Result r = lib::check("under 100", gen, prop, cfg);
  REQUIRE_FALSE(r.passed);
  CHECK(r.counterexample == "100");
}

TEST_CASE("vector failure shrinks to [11]", "[check]") {
  const auto gen = lib::gen::vector(lib::gen::integer<int>());
  const auto prop = [](const std::vector<int>& v) { return std::ranges::all_of(v, [](int x) { return x <= 10; }); };
  lib::Config cfg;
  cfg.seed = 42;
  const lib::Result r = lib::check("no >10", gen, prop, cfg);
  REQUIRE_FALSE(r.passed);
  CHECK(r.counterexample == "[11]");
}

TEST_CASE("exception in property is failure with message", "[check]") {
  const auto gen = lib::gen::integer<int>(0, 10);
  const auto prop = [](int) -> bool { throw std::runtime_error("boom"); };
  const lib::Result r = lib::check("throws", gen, prop);
  REQUIRE_FALSE(r.passed);
  CHECK(r.message == "boom");
  CHECK_FALSE(r.counterexample.empty());
}

TEST_CASE("filter that refuses everything gives gave_up", "[check]") {
  const auto gen = lib::gen::filter(lib::gen::integer<int>(0, 10), [](int) { return false; });
  const auto prop = [](int) { return true; };
  const lib::Result r = lib::check("never", gen, prop);
  CHECK(r.gave_up);
  CHECK_FALSE(r.passed);
  CHECK(r.message == "filter gave up");
  CHECK(r.cases == 0);  // no case was successfully generated
}

TEST_CASE("seed repeats generated cases", "[check]") {
  const auto gen = lib::gen::integer<int>(0, 1000);
  std::vector<int> actual;
  const auto prop = [&actual](int x) {
    actual.push_back(x);
    return true;
  };
  lib::Config cfg;
  cfg.seed = 42;
  const auto result = lib::check("repeat", gen, prop, cfg);
  REQUIRE(result.passed);

  // Computed with an independent implementation of xorshift64*, so every system must produce them.
  const std::vector<int> expected{803, 966, 897, 482, 832, 475, 917, 850, 531, 134};
  REQUIRE(actual.size() == 100);
  actual.resize(expected.size());
  CHECK(actual == expected);
}

TEST_CASE("max_shrinks limits shrink steps", "[check]") {
  // Custom generator: always 100; shrink returns {value-1}, property fails for value > 0.
  const auto gen =
      lib::Gen<int>{[](lib::GenRng&) -> int { return 100; }, [](const int& v) -> std::vector<int> { return {v - 1}; }};
  const auto prop = [](int x) { return x <= 0; };
  lib::Config cfg;
  cfg.seed = 42;
  cfg.cases = 1;
  cfg.max_shrinks = 10;
  const lib::Result r = lib::check("limit", gen, prop, cfg);
  REQUIRE_FALSE(r.passed);
  CHECK(r.shrinks == 10);
  CHECK(r.counterexample == "90");  // 100 - 10 = 90
}

TEST_CASE("format contains counterexample and replay line", "[format]") {
  const auto gen = lib::gen::integer<int>();
  const auto prop = [](int x) { return x < 100; };
  lib::Config cfg;
  cfg.seed = 42;
  const lib::Result r = lib::check("under 100", gen, prop, cfg);
  const std::string formatted = lib::format(r);
  CHECK(formatted.find("100") != std::string::npos);
  CHECK(formatted.find("replay with seed=42") != std::string::npos);
}

TEST_CASE("format of a passing result", "[format]") {
  const auto gen = lib::gen::integer<int>(0, 10);
  const auto prop = [](int x) { return x >= 0; };
  lib::Config cfg;
  cfg.seed = 7;
  const lib::Result r = lib::check("passing", gen, prop, cfg);
  REQUIRE(r.passed);
  const std::string formatted = lib::format(r);
  CHECK(formatted.find("Property passed") != std::string::npos);
  CHECK(formatted.find("replay with seed=7") != std::string::npos);
}

TEST_CASE("format of a gave-up result", "[format]") {
  const auto gen = lib::gen::filter(lib::gen::integer<int>(0, 10), [](int) { return false; });
  const auto prop = [](int) { return true; };
  const lib::Result r = lib::check("gave up", gen, prop, lib::Config{.seed = 11});
  REQUIRE(r.gave_up);
  const std::string formatted = lib::format(r);
  CHECK(formatted.find("Gave up: filter gave up") != std::string::npos);
  CHECK(formatted.find("replay with seed=11") != std::string::npos);
}

TEST_CASE("format includes the failure message", "[format]") {
  const auto gen = lib::gen::integer<int>(0, 10);
  const auto prop = [](int) -> bool { throw std::runtime_error("boom"); };
  const lib::Result r = lib::check("throws", gen, prop, lib::Config{.seed = 13});
  REQUIRE_FALSE(r.passed);
  const std::string formatted = lib::format(r);
  CHECK(formatted.find("Counterexample:") != std::string::npos);
  CHECK(formatted.find("Message: boom") != std::string::npos);
  CHECK(formatted.find("replay with seed=13") != std::string::npos);
}

TEST_CASE("integer(min,max) respects limits", "[gen]") {
  const auto gen = lib::gen::integer<int>(5, 10);
  lib::GenRng rng(123);
  for (int i = 0; i < 1000; ++i) {
    const int x = gen.generate(rng);
    CHECK(x >= 5);
    CHECK(x <= 10);
  }
  CHECK_THROWS_AS(lib::gen::integer<int>(10, 5), std::invalid_argument);
}

TEST_CASE("boolean generates only true/false", "[gen]") {
  const auto gen = lib::gen::boolean();
  lib::GenRng rng(456);
  bool seen_true = false;
  bool seen_false = false;
  for (int i = 0; i < 100; ++i) {
    const bool b = gen.generate(rng);
    if (b) {
      seen_true = true;
    } else {
      seen_false = true;
    }
  }
  CHECK(seen_true);
  CHECK(seen_false);
}

TEST_CASE("real(min,max) respects limits", "[gen]") {
  const auto gen = lib::gen::real<double>(0.0, 1.0);
  lib::GenRng rng(789);
  for (int i = 0; i < 1000; ++i) {
    const double x = gen.generate(rng);
    CHECK(x >= 0.0);
    CHECK(x <= 1.0);
  }
  CHECK_THROWS_AS(lib::gen::real<double>(1.0, 0.0), std::invalid_argument);
}

TEST_CASE("string generator respects length bounds", "[gen]") {
  const auto gen = lib::gen::string(2, 5);
  lib::GenRng rng(101112);
  for (int i = 0; i < 1000; ++i) {
    const std::string s = gen.generate(rng);
    CHECK(s.size() >= 2);
    CHECK(s.size() <= 5);
    for (const char c : s) {
      CHECK(c >= 33);
      CHECK(c <= 126);
    }
  }
  CHECK_THROWS_AS(lib::gen::string(6, 5), std::invalid_argument);
}

TEST_CASE("vector generator respects size and element bounds", "[gen]") {
  const auto inner = lib::gen::integer<int>(1, 3);
  const auto gen = lib::gen::vector(inner, 2, 4);
  lib::GenRng rng(131415);
  for (int i = 0; i < 1000; ++i) {
    const auto v = gen.generate(rng);
    CHECK(v.size() >= 2);
    CHECK(v.size() <= 4);
    for (const int x : v) {
      CHECK(x >= 1);
      CHECK(x <= 3);
    }
  }
  CHECK_THROWS_AS(lib::gen::vector(inner, 5, 4), std::invalid_argument);
}

TEST_CASE("pair generator combines two generators", "[gen]") {
  const auto gen_a = lib::gen::integer<int>(10, 20);
  const auto gen_b = lib::gen::boolean();
  const auto gen = lib::gen::pair(gen_a, gen_b);
  lib::GenRng rng(161718);
  for (int i = 0; i < 100; ++i) {
    const auto p = gen.generate(rng);
    CHECK(p.first >= 10);
    CHECK(p.first <= 20);
    CHECK(p.second == static_cast<bool>(p.second));
  }
}

TEST_CASE("one_of chooses among generators", "[gen]") {
  const auto g1 = lib::gen::integer<int>(1, 5);
  const auto g2 = lib::gen::integer<int>(100, 105);
  const auto gen = lib::gen::one_of<int>({g1, g2});
  lib::GenRng rng(192021);
  bool seen_low = false;
  bool seen_high = false;
  for (int i = 0; i < 1000; ++i) {
    const int x = gen.generate(rng);
    if (x >= 1 && x <= 5) {
      seen_low = true;
    }
    if (x >= 100 && x <= 105) {
      seen_high = true;
    }
  }
  CHECK(seen_low);
  CHECK(seen_high);
  CHECK_THROWS_AS(lib::gen::one_of<int>({}), std::invalid_argument);
}

TEST_CASE("element_of chooses among values", "[gen]") {
  const auto gen = lib::gen::element_of<int>({7, 8, 9});
  lib::GenRng rng(222324);
  for (int i = 0; i < 100; ++i) {
    const int x = gen.generate(rng);
    CHECK((x == 7 || x == 8 || x == 9));
  }
  CHECK_THROWS_AS(lib::gen::element_of<int>({}), std::invalid_argument);
}

TEST_CASE("map transforms generated values", "[gen]") {
  const auto base = lib::gen::integer<int>(0, 10);
  const auto gen = lib::gen::map(base, [](int x) { return x * 2; });
  lib::GenRng rng(252627);
  for (int i = 0; i < 100; ++i) {
    const int x = gen.generate(rng);
    CHECK(x % 2 == 0);
    CHECK(x >= 0);
    CHECK(x <= 20);
  }
}

TEST_CASE("filter selects only matching values", "[gen]") {
  const auto base = lib::gen::integer<int>(0, 10);
  const auto gen = lib::gen::filter(base, [](int x) { return x % 2 == 0; });
  lib::GenRng rng(282930);
  for (int i = 0; i < 100; ++i) {
    const int x = gen.generate(rng);
    CHECK(x % 2 == 0);
  }
}
