# Testing

## Running

```sh
cmake -P scripts/check.cmake -- tests   # Catch2 tests under llvm-cov
cmake -P scripts/check.cmake            # every gate, as CI and the factory run it
```

## Policy

- Line coverage of the library (`include/` and `src/`, measured by llvm-cov) must stay at or above 80 %; the gate fails below it.
- Tests exercise the public API and check returned values, exceptions, and messages.
- Property-style tests use Catch2 generators (`GENERATE(take(5, random(...)))`) and loops over generated values to check generator invariants.
- Tests are deterministic and use no network or remote service.

## Tiers

All tests run in the same local Catch2 executable. There is no separate CI-only or conformance tier.

## Layout

Tests live in `tests/`:

- `tests/acceptance_test.cpp`: the acceptance criteria of the project, including the first 10 values of seed 42, which were computed with an independent implementation.
- `tests/text_test.cpp`: `check`, `format`, and the bounds and errors of each generator.
- `tests/shrinking_test.cpp`: the smallest counterexample of each generator, the limits of the search, exceptions, readable values, and the README example.
- `tests/text_properties_test.cpp`: invariants of the bounds of integers, vectors and strings over many seeds.
