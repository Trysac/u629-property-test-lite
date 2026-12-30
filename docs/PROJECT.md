# Project record

## Objective

A small property-based testing library for C++20 with composable generators, automatic shrinking, and seeds that repeat a failure.

## Scope

- In scope: the public C++20 API `check`, `Gen`, `GenRng`, `Config`, `Result`, `format`, and the generators `gen::integer`, `gen::boolean`, `gen::real`, `gen::string`, `gen::vector`, `gen::pair`, `gen::one_of`, `gen::element_of`, `gen::map`, and `gen::filter`.
- In scope: deterministic seed replay, automatic shrinking bounded by `Config::max_shrinks`, exception capture in `Result::message`, and filter exhaustion reported as `Result::gave_up`.
- Out of scope: state machine tests.
- Out of scope: running properties in parallel.
- Out of scope: adapters for individual test frameworks.
- The library is standard-library only and uses its own generator because standard-library distributions differ between compilers.

## Timeline

| Date | Event               |
| ---- | ------------------- |
| 2026 | Repository created. |

## Effort metrics

Measured values only; a value that has not been measured stays "pending measurement".

| Metric                  | Value               |
| ----------------------- | ------------------- |
| Tokens (input / output) | 4845369 / 175462    |
| Hours (human)           | pending measurement |
| Cost (USD)              | 0.2789              |
