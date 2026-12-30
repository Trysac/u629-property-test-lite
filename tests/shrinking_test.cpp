#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "trysac/property_test_lite/property_test_lite.hpp"

namespace lib = trysac::property_test_lite;

namespace {
// Neither comparable nor printable, to show that generators ask for neither.
struct Opaque {
  int value;
};

// Throws a value that is not a std::exception.
[[noreturn]] void throw_number() { std::rethrow_exception(std::make_exception_ptr(7)); }

template <typename T, typename Property>
std::string smallest(const lib::Gen<T>& gen, const Property& property) {
  const auto result = lib::check("fails", gen, property, lib::Config{.seed = 42});
  CHECK_FALSE(result.passed);
  return result.counterexample;
}

template <typename T>
lib::Gen<T> always(T value, const std::vector<T>& shrinks) {
  return lib::Gen<T>{[value](lib::GenRng&) { return value; }, [shrinks = shrinks](const T&) { return shrinks; }};
}
}  // namespace

TEST_CASE("integers shrink to the failing value closest to zero", "[shrink]") {
  CHECK(smallest(lib::gen::integer<int>(5, 1000), [](int x) { return x < 7; }) == "7");
  CHECK(smallest(lib::gen::integer<int>(5, 1000), [](int) { return false; }) == "5");
  CHECK(smallest(lib::gen::integer<int>(-1000, -5), [](int) { return false; }) == "-5");
  CHECK(smallest(lib::gen::integer<int>(-1000, 0), [](int x) { return x > -100; }) == "-100");
  CHECK(smallest(lib::gen::integer<uint8_t>(0, 255), [](uint8_t x) { return x < 200; }) == "200");
}

TEST_CASE("integers shrink over the whole range of their type", "[shrink]") {
  using Limits = std::numeric_limits<int64_t>;
  const auto gen = lib::gen::integer<int64_t>(Limits::min(), Limits::max());
  CHECK(smallest(gen, [](int64_t x) { return x > -1000; }) == "-1000");
  CHECK(smallest(gen, [](int64_t x) { return x < 1000; }) == "1000");
}

TEST_CASE("reals shrink to the simplest failing value", "[shrink]") {
  CHECK(smallest(lib::gen::real<double>(-10.0, 10.0), [](double) { return false; }) == "0");
  CHECK(smallest(lib::gen::real<double>(2.5, 10.0), [](double) { return false; }) == "2.5");
}

TEST_CASE("booleans shrink to false", "[shrink]") {
  CHECK(smallest(lib::gen::boolean(), [](bool) { return false; }) == "false");
}

TEST_CASE("strings shrink in length and in characters", "[shrink]") {
  CHECK(smallest(lib::gen::string(), [](const std::string& s) { return s.size() < 3; }) == R"("aaa")");
  CHECK(smallest(lib::gen::string(4, 8), [](const std::string&) { return false; }) == R"("aaaa")");
}

TEST_CASE("vectors keep their minimum size while shrinking", "[shrink]") {
  const auto gen = lib::gen::vector(lib::gen::integer<int>(), 2, 6);
  CHECK(smallest(gen, [](const std::vector<int>&) { return false; }) == "[0, 0]");
}

TEST_CASE("vectors drop elements from any position", "[shrink]") {
  const auto gen = lib::gen::vector(lib::gen::integer<int>(0, 100), 8, 10);
  const auto free_gen = lib::gen::map(gen, [](const std::vector<int>& values) { return values; });
  const auto two_large = [](const std::vector<int>& values) {
    return std::ranges::count_if(values, [](int x) { return x > 10; }) < 2;
  };
  CHECK(smallest(lib::gen::vector(lib::gen::integer<int>(0, 100)), two_large) == "[11, 11]");

  // At the minimum size nothing can be dropped: two elements stay at 11, wherever they were, and six become 0.
  const std::string at_minimum = smallest(free_gen, two_large);
  CHECK(std::ranges::count(at_minimum, ',') == 7);
  CHECK(std::ranges::count(at_minimum, '1') == 4);
  CHECK(std::ranges::count(at_minimum, '0') == 6);
}

TEST_CASE("pairs shrink both sides", "[shrink]") {
  const auto gen = lib::gen::pair(lib::gen::integer<int>(), lib::gen::string());
  const auto property = [](const std::pair<int, std::string>& p) { return p.first < 5 || p.second.empty(); };
  CHECK(smallest(gen, property) == R"((5, "a"))");
}

TEST_CASE("one_of shrinks within the generator that was chosen", "[shrink]") {
  const auto gen = lib::gen::one_of<int>({lib::gen::integer<int>(50, 90), lib::gen::integer<int>(200, 300)});
  CHECK(smallest(gen, [](int x) { return x < 100; }) == "200");
}

TEST_CASE("element_of shrinks toward the first element", "[shrink]") {
  CHECK(smallest(lib::gen::element_of<int>({9, 7, 8}), [](int) { return false; }) == "9");
}

TEST_CASE("map and filter shrink with the original generator", "[shrink]") {
  const auto doubled = lib::gen::map(lib::gen::integer<int>(), [](int x) { return x * 2; });
  CHECK(smallest(doubled, [](int x) { return x < 101; }) == "102");
  const auto even = lib::gen::filter(lib::gen::integer<int>(), [](int x) { return x % 2 == 0; });
  CHECK(smallest(even, [](int x) { return x < 101; }) == "102");
  const auto nested = lib::gen::vector(lib::gen::filter(doubled, [](int x) { return x > 4; }));
  CHECK(smallest(nested, [](const std::vector<int>& v) { return v.empty(); }) == "[6]");
}

TEST_CASE("map works with types that cannot be compared or printed", "[shrink]") {
  const auto gen = lib::gen::map(lib::gen::integer<int>(), [](int x) { return Opaque{x}; });
  int last_failure = -1;
  const auto property = [&last_failure](const Opaque& opaque) {
    if (opaque.value >= 30) {
      last_failure = opaque.value;
      return false;
    }
    return true;
  };
  CHECK(smallest(lib::gen::vector(gen, 1, 3), [](const std::vector<Opaque>&) { return false; }) == "[<unprintable>]");
  CHECK(smallest(gen, property) == "<unprintable>");
  CHECK(last_failure == 30);
}

TEST_CASE("samples list the values they shrink to", "[shrink]") {
  lib::GenRng rng(1);
  const auto sample = always<int>(9, {1, 2}).sample(rng);
  CHECK(sample.value() == 9);
  CHECK(sample.shrinks() == std::vector<int>{1, 2});
  CHECK(lib::Sample<int>(3).shrinks().empty());
}

TEST_CASE("max_shrinks counts every value tried", "[shrink]") {
  int calls = 0;
  const auto property = [&calls](int x) {
    ++calls;
    return x != 9;
  };
  const lib::Config config{.seed = 1, .max_shrinks = 3};
  const auto result = lib::check("bounded", always<int>(9, {1, 2, 3, 4, 5}), property, config);
  CHECK(result.shrinks == 3);
  CHECK(calls == 4);
  CHECK(result.counterexample == "9");
  const auto none =
      lib::check("none", lib::gen::integer<int>(), [](int) { return false; }, lib::Config{.seed = 1, .max_shrinks = 0});
  CHECK(none.shrinks == 0);
}

TEST_CASE("the message belongs to the counterexample", "[check]") {
  const auto property = [](int x) {
    if (x > 500) {
      throw std::runtime_error("too large");
    }
    return x < 100;
  };
  const auto result = lib::check("mixed", always<int>(900, {200}), property, lib::Config{.seed = 1, .max_shrinks = 1});
  CHECK(result.counterexample == "200");
  CHECK(result.message.empty());
}

TEST_CASE("void properties fail only by throwing", "[check]") {
  const auto gen = lib::gen::integer<int>();
  CHECK(lib::check("quiet", gen, [](int) {}).passed);
  const auto property = [](int x) {
    if (x >= 100) {
      throw std::runtime_error("large");
    }
  };
  const auto result = lib::check("throws", gen, property, lib::Config{.seed = 42});
  CHECK(result.counterexample == "100");
  CHECK(result.message == "large");
}

TEST_CASE("exceptions of any type are failures", "[check]") {
  const auto property = [](int) -> bool { throw_number(); };
  const auto result = lib::check("throws", lib::gen::integer<int>(), property);
  CHECK_FALSE(result.passed);
  CHECK(result.message == "unknown exception");
  CHECK(result.counterexample == "0");
}

TEST_CASE("exceptions of generators and shrinkers do not escape", "[check]") {
  const lib::Gen<int> broken{[](lib::GenRng&) -> int { throw std::runtime_error("no value"); }};
  const auto result = lib::check("broken", broken, [](int) { return true; });
  CHECK_FALSE(result.passed);
  CHECK_FALSE(result.gave_up);
  CHECK(result.cases == 0);
  CHECK(result.message == "the generator threw: no value");

  const lib::Gen<int> odd{[](lib::GenRng&) -> int { throw_number(); }};
  CHECK(lib::check("odd", odd, [](int) { return true; }).message == "the generator threw: unknown exception");

  const lib::Gen<int> no_shrink{[](lib::GenRng&) { return 5; },
                                [](const int&) -> std::vector<int> { throw std::runtime_error("no shrink"); }};
  CHECK(smallest(no_shrink, [](int) { return false; }) == "5");
}

TEST_CASE("give-up reports the cases that ran before", "[check]") {
  int produced = 0;
  const lib::Gen<int> counter{[&produced](lib::GenRng&) { return produced++; }};
  const auto gen = lib::gen::filter(counter, [](int x) { return x < 3; });
  const auto result = lib::check("dries up", gen, [](int) { return true; });
  CHECK(result.gave_up);
  CHECK(result.cases == 3);
}

TEST_CASE("seed zero generates varied values", "[seed]") {
  lib::GenRng rng(0);
  const auto first = rng.next();
  CHECK(first != 0);
  CHECK(rng.next() != first);
  const auto result = lib::check("zero", lib::gen::integer<int>(), [](int x) { return x < 100; }, {.seed = 0});
  CHECK(result.seed == 0);
  CHECK(result.counterexample == "100");
}

TEST_CASE("real rejects bounds that are not finite and accepts the widest range", "[gen]") {
  using Limits = std::numeric_limits<double>;
  CHECK_THROWS_AS(lib::gen::real<double>(0.0, Limits::infinity()), std::invalid_argument);
  CHECK_THROWS_AS(lib::gen::real<double>(Limits::quiet_NaN(), 1.0), std::invalid_argument);
  const auto gen = lib::gen::real<double>(Limits::lowest(), Limits::max());
  lib::GenRng rng(5);
  for (int i = 0; i < 100; ++i) {
    const double x = gen.generate(rng);
    CHECK(x >= Limits::lowest());
    CHECK(x <= Limits::max());
  }
}

TEST_CASE("counterexamples are readable", "[format]") {
  using lib::detail::toString;
  CHECK(toString(0.1) == "0.1");
  CHECK(toString('x') == "'x'");
  CHECK(toString(std::string("a\"b\\c\n\t\r\x01")) == R"("a\"b\\c\n\t\r\x01")");
  CHECK(toString(std::vector<bool>{true, false}) == "[true, false]");
  CHECK(toString(std::pair<int, char>{1, '\''}) == R"((1, '\''))");
}

TEST_CASE("README example", "[readme]") {
  const auto numbers = lib::gen::vector(lib::gen::integer<int>());
  const auto property = [](const std::vector<int>& values) {
    return std::ranges::all_of(values, [](int x) { return x <= 10; });
  };
  const auto result = lib::check("no element over 10", numbers, property, {.seed = 42});
  const auto report = lib::format(result);
  CHECK(report.starts_with("Property failed: no element over 10\n"));
  CHECK(report.find("\nCounterexample: [11]\n") != std::string::npos);
  CHECK(report.ends_with("\nreplay with seed=42"));
}
