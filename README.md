# property-test-lite

[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![CI](https://github.com/Trysac/u629-property-test-lite/actions/workflows/ci.yml/badge.svg)](https://github.com/Trysac/u629-property-test-lite/actions/workflows/ci.yml)

Small property-based testing library for C++20 with composable generators, automatic shrinking and seeds that repeat a failure

## Problem

Describe in two or three sentences the concrete problem this utility solves, who hits it, and what
they do today without it. Replace this paragraph when the first real feature lands.

## Install

A C++20 library built with CMake. Until it is published to a vcpkg registry, add this repository
at a release tag as a subdirectory (or through `FetchContent`) and link its target:

```cmake
add_subdirectory(u629-property-test-lite)
target_link_libraries(app PRIVATE trysac::property_test_lite)
```

Requires a C++20 compiler and CMake 3.29 or newer. No dependencies outside the C++ standard
library.

## Usage

```cpp
#include <trysac/property_test_lite/text.hpp>

// normalize trims surrounding whitespace and lower-cases the text.
auto name = trysac::property_test_lite::normalize("  Hello World ");  // "hello world"

// Blank input is rejected explicitly instead of returning an empty string.
trysac::property_test_lite::normalize("   ");  // throws BlankInputError ("input is blank")
```

## Documentation

- [Architecture](docs/ARCHITECTURE.md) and [decisions](docs/decisions/)
- [Testing](docs/TESTING.md) and [security](docs/SECURITY.md)
- [Project record](docs/PROJECT.md) and [stack](docs/STACK.md)
- [Changelog](CHANGELOG.md) and [contributing guide](CONTRIBUTING.md)

## How to verify

Run `make ci` from the repository root. It runs the same gate as the factory and CI, and it must pass before a pull request.

## License

[MIT](LICENSE) (c) 2026 Miguel Gomez
