# Security notes

## Threat model

`property-test-lite` is a library without I/O, network access, or external runtime dependencies.

### Defended

- Invalid generator bounds are rejected: `gen::integer`, `gen::real`, `gen::string`, and `gen::vector` throw `std::invalid_argument` when the lower bound exceeds the upper bound, and `gen::real` also when a bound is not finite; `gen::one_of` and `gen::element_of` throw `std::invalid_argument` when given an empty list.
- Exceptions thrown by a property are reported as failures, with the exception's `what()` placed in `Result::message`. Exceptions of generators and shrink functions do not leave `check` either.
- A filter that rejects 100 generated values in a row does not loop forever: `check` returns `gave_up = true` and the message `filter gave up`.
- Shrinking is bounded by `Config::max_shrinks` (1000 by default), which counts every value tried, so it also bounds the calls to the property.
- Generated strings use printable ASCII characters (33 to 126) and lengths within the configured bounds.

### Not defended

- Property code and custom generator code run in the same process and address space with the caller's privileges; the library does not sandbox them.
- There are no memory or time limits beyond `Config::cases`, `Config::max_shrinks`, and the 100-attempt filter limit. A caller can request very large string or vector bounds and cause large allocations.
- The library provides no thread-safety or parallel-execution guarantees.
- Generated values and seeds are not securely erased from memory.
- The library performs no input parsing, file access, or network access.

## Publishing

The package is not published to a package registry; installation is from the repository. Releases are git tags.
