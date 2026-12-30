# Property-based testing library for C++20

Status: accepted

## Context

The library has to generate the same cases on every system, reduce failures to small counterexamples and let generators be combined. `gen::map` has no inverse function, so a separate "shrink this value" function cannot tell which source value a mapped value came from.

## Decision

- Use our own xorshift64* generator and range reduction, because the distributions of the standard library differ between implementations. A seed of zero, which xorshift64* cannot leave, is replaced by a constant.
- Generators produce a `Sample`: the value and a function that offers smaller samples when asked. Combinators build samples from samples, so `map`, `filter`, `one_of`, `pair` and `vector` shrink through the original generators.
- `check` tries smaller values in order and moves to the first one that still fails. `max_shrinks` counts every value tried, which bounds the calls to the property.
- Templates live in the header; the generator, the formatting and the non-template generators are compiled in `src/property_test_lite.cpp`.

## Consequences

Mapped types need neither `==` nor an inverse. Each sample keeps copies of the values it came from, which costs memory for large vectors. The search is greedy, so it finds a small counterexample but not always the smallest one.
