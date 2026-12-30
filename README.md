# property-test-lite

A small C++20 property-based testing library with composable generators, automatic shrinking, and deterministic seeds that replay a failure.

> Status: early development, not yet published to a package registry. Install directly from the repository.

## Features

- `check(name, generator, property)` runs a configurable number of cases (100 by default) and returns a `Result` with `passed`, `cases`, `seed`, `counterexample`, `shrinks`, `message`, and `gave_up`.
- Generators: `gen::integer`, `gen::boolean`, `gen::real`, `gen::string`, `gen::vector`, `gen::pair`, `gen::one_of`, `gen::element_of`, `gen::map`, and `gen::filter`.
- Automatic shrinking, also through `map` and `filter`, minimises counterexamples. For `x < 100` the integer counterexample is `100`; for a property that rejects vectors containing a value greater than `10` the counterexample is `[11]`.
- Deterministic seeds: `Config{.seed = 42}` repeats the same generated cases. The library uses its own xorshift64* generator (`GenRng`).
- Exceptions thrown by a property are reported as failures, with the exception's `what()` in `Result::message`.
- Shrinking is bounded by `Config::max_shrinks` (1000 by default); `Result::shrinks` reports how many smaller values were tried.
- `format(result)` produces a report containing the counterexample, any failure message, and a `replay with seed=<seed>` line.

## Installation

The library is not published in any package registry. Add its source to a CMake project, from a checkout with `add_subdirectory` or directly with `FetchContent`:

```cmake
include(FetchContent)
FetchContent_Declare(
  property_test_lite
  GIT_REPOSITORY https://github.com/Trysac/u629-property-test-lite.git
  GIT_TAG main)
FetchContent_MakeAvailable(property_test_lite)
target_link_libraries(your_target PRIVATE trysac::property_test_lite)
```

Pin `GIT_TAG` to a commit for builds you want to repeat.

## Usage

This program checks a property that is false:

```cpp
#include <algorithm>
#include <iostream>
#include <vector>

#include <trysac/property_test_lite/property_test_lite.hpp>

int main() {
  namespace lib = trysac::property_test_lite;
  const auto numbers = lib::gen::vector(lib::gen::integer<int>());
  const auto property = [](const std::vector<int>& values) {
    return std::ranges::all_of(values, [](int x) { return x <= 10; });
  };
  const auto result = lib::check("no element over 10", numbers, property, {.seed = 42});
  std::cout << lib::format(result) << '\n';
  return result.passed ? 0 : 1;
}
```

The report starts with `Property failed: no element over 10`, contains `Counterexample: [11]` and ends with `replay with seed=42`. Leave the seed out to try different values in each run, and use the one of the report to repeat a failure.

## Public API

- `check(name, gen, property [, config])` runs the property against generated values. The property takes `const T&` and returns `bool`, or `void` if it fails by throwing. After a failure, the first smaller value that still fails replaces the current one, until none fails or `max_shrinks` values were tried.
- `Config` has `seed` (random by default), `cases` (100) and `max_shrinks` (1000).
- `Result` reports `name`, `passed`, `gave_up`, `cases`, `shrinks` (smaller values tried), `seed`, `counterexample` and `message`.
- `format(result)` returns the report shown above.
- `Gen<T>` is a generator. Build your own with `Gen<T>{generate, shrink}`: `generate` takes a `GenRng&` and returns a value; `shrink`, which is optional, takes a value and returns smaller ones, simplest first. `generate(rng)` produces a value and `sample(rng)` a `Sample<T>`, whose `shrinks()` lists the smaller values.
- `GenRng(seed)` is the xorshift64* random engine. `next()` advances it.

| Generator | Values | Shrinks toward |
| --- | --- | --- |
| `gen::integer<T>(min, max)` | integers in the range, 0 to 1000 by default | the value of the range closest to zero |
| `gen::real<T>(min, max)` | floating-point numbers in the range, 0 to 1 by default | the value of the range closest to zero |
| `gen::boolean()` | `true` or `false` | `false` |
| `gen::string(min_length, max_length)` | printable ASCII without spaces, 0 to 10 characters by default | fewer characters, then `a` |
| `gen::vector(inner, min_size, max_size)` | vectors, 0 to 10 elements by default | fewer elements, then smaller ones |
| `gen::pair(a, b)` | pairs | a smaller first or second value |
| `gen::one_of<T>({a, b})` | values of one of the generators | smaller values of that generator |
| `gen::element_of<T>({x, y})` | one of the values | the first value of the list |
| `gen::map(g, f)` | `f(value)` for the values of `g` | `f` of the smaller values of `g` |
| `gen::filter(g, predicate)` | values of `g` that the predicate accepts | smaller accepted values |

Wrong ranges and empty lists throw `std::invalid_argument` when the generator is created.

## Limits

- If a filter refuses 100 values in a row, `check` stops with `gave_up = true`, `passed = false` and `message = "filter gave up"`; `cases` tells how many cases ran before that.
- The same seed gives the same integers, booleans and strings on every system. Floating-point values also depend on the arithmetic of the platform, for example with `long double`.
- Counterexamples of your own types need an `operator<<`; without one they appear as `<unprintable>`.
- Shrinking finds a small failing value, not always the smallest one.
- Mapping functions, predicates and properties should give the same answer for the same value. Shrinking calls them many times.

## How to verify

Run the full quality gates (requires clang 23, vcpkg, and CMake 3.29+):

```bash
cmake -P scripts/check.cmake
```

Or run only the tests:

```bash
cmake -P scripts/check.cmake -- tests
```

## Documentation

- Security: [docs/SECURITY.md](docs/SECURITY.md)
