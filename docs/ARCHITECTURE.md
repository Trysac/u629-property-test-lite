# Architecture

## Overview

`property-test-lite` is a C++20 library for property-based testing: composable generators, a deterministic random engine, automatic shrinking, and a `check` function that runs a property and reports a result.

## File layout

- `include/trysac/property_test_lite/property_test_lite.hpp`: the public API and the templates.
- `include/trysac/property_test_lite.hpp`: convenience include.
- `src/property_test_lite.cpp`: the compiled part (random engine, `format`, `gen::boolean`, `gen::string`, text escaping).
- `tests/`: Catch2 tests, described in [TESTING.md](TESTING.md).

## How it works

1. **Random engine.** `GenRng` is xorshift64*. The distributions of the standard library differ between implementations, so the library also reduces numbers to a range itself, by rejection. Seed zero would stay at zero for ever and is replaced by a constant.
2. **Samples.** A generator turns the random engine into a `Sample<T>`: a value and a function that offers smaller samples when asked. Together the samples form a tree that is computed only where the search goes.
3. **Combinators.** `gen::vector`, `gen::pair`, `gen::one_of`, `gen::map` and `gen::filter` build samples from the samples of their sources. A mapped value shrinks by shrinking its source and mapping again, so no inverse is needed.
4. **Shrink order.** Numbers offer the simplest value first and then values at half the remaining distance each time. Vectors offer removals of large groups, then of single elements, then smaller elements.
5. **Search.** `check` moves to the first smaller sample that still fails and starts again from there. It stops when none fails or when `max_shrinks` values were tried.
6. **Failures of the parts.** `gen::filter` throws an internal `FilterExhaustedError` after 100 refused values, which `check` reports as `gave_up`. Other exceptions of a generator end the run as a failure; exceptions while shrinking end the search and keep the counterexample found so far.

The reasons are in [ADR 0002](decisions/0002-property-based-testing-library-for-c-20.md).
