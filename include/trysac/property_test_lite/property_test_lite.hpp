/// @file
/// @brief Property-based testing library: composable generators, shrinking, and seeds.
#pragma once

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace trysac::property_test_lite {

/// @brief Deterministic pseudo-random generator (xorshift64*) used for reproducible cases.
class GenRng {
 public:
  /// @brief Creates a generator with the given seed.
  /// @param seed Starting state. Zero, which xorshift64* cannot leave, is replaced by a fixed constant.
  explicit GenRng(uint64_t seed);

  /// @brief Returns the next 64-bit pseudo-random value.
  /// @return The next pseudo-random value.
  [[nodiscard]] uint64_t next();

 private:
  uint64_t state_;
};

/// @brief A generated value together with the smaller values it can shrink to.
///
/// Smaller values are computed only when asked for, and each one knows its own smaller values. A sample therefore
/// shrinks through the generator that made it, also after `gen::map`, `gen::filter` or `gen::one_of`.
/// @tparam T The type of the value.
template <typename T>
class Sample {
 public:
  /// @brief Function that receives a smaller sample and returns true to stop the search there.
  using Visitor = std::function<bool(const Sample&)>;
  /// @brief Function that offers smaller samples to a visitor, simplest first, until the visitor returns true. It
  /// returns whether the visitor did.
  using Shrinker = std::function<bool(const Visitor&)>;

  /// @brief Creates a sample.
  /// @param value The generated value.
  /// @param shrinker Function that offers smaller samples (empty if the value cannot shrink).
  explicit Sample(T value, Shrinker shrinker = {}) : value_(std::move(value)) {
    if (shrinker) {
      shrinker_ = std::make_shared<const Shrinker>(std::move(shrinker));
    }
  }

  /// @brief Returns the generated value.
  /// @return The value.
  [[nodiscard]] const T& value() const { return value_; }

  /// @brief Offers the smaller samples to a visitor, simplest first, until it returns true.
  /// @param accept Visitor of the smaller samples.
  /// @return Whether the visitor returned true for one of them.
  [[nodiscard]] bool any_shrink(const Visitor& accept) const { return shrinker_ != nullptr && (*shrinker_)(accept); }

  /// @brief Lists the values that this sample shrinks to in one step.
  /// @return The smaller values, simplest first.
  [[nodiscard]] std::vector<T> shrinks() const {
    std::vector<T> values;
    static_cast<void>(any_shrink([&values](const Sample& smaller) {
      values.push_back(smaller.value());
      return false;
    }));
    return values;
  }

 private:
  T value_;
  // Shared, so that copying a sample does not copy the samples it was built from.
  std::shared_ptr<const Shrinker> shrinker_;
};

namespace detail {
/// @brief Internal exception thrown when a filtered generator exhausts its attempts.
struct FilterExhaustedError : std::runtime_error {
  /// @brief Constructs the error with the standard message.
  FilterExhaustedError();
};

/// @brief Draws a seed from the random device of the system.
/// @return A 64-bit seed.
[[nodiscard]] uint64_t random_seed();

/// @brief Quotes text and escapes the characters that would not be readable in a report.
/// @param text Text to quote.
/// @param quote Quotation mark, which is escaped inside the text.
/// @return The quoted text.
[[nodiscard]] std::string quoted(std::string_view text, char quote);

/// @brief Type trait detecting std::vector instantiations.
/// @tparam T Candidate type.
template <typename T>
struct is_vector : std::false_type {};
/// @brief Specialization for std::vector.
/// @tparam T Element type.
/// @tparam A Allocator type.
template <typename T, typename A>
struct is_vector<std::vector<T, A>> : std::true_type {};

/// @brief Type trait detecting std::pair instantiations.
/// @tparam T Candidate type.
template <typename T>
struct is_pair : std::false_type {};
/// @brief Specialization for std::pair.
/// @tparam A First type.
/// @tparam B Second type.
template <typename A, typename B>
struct is_pair<std::pair<A, B>> : std::true_type {};

/// @brief Types that can be written to an output stream.
/// @tparam T Candidate type.
template <typename T>
concept streamable = requires(std::ostream& out, const T& value) { out << value; };

/// @brief Formats a generated value for counterexample output.
///
/// Floating-point numbers get the fewest digits that read back as the same value. Types of your own are written with
/// their `operator<<`.
/// @tparam T Value type.
/// @param value Value to format.
/// @return Printable representation, or `<unprintable>` for a type without `operator<<`.
template <typename T>
std::string toString(const T& value) {
  if constexpr (std::is_same_v<T, bool>) {
    return value ? "true" : "false";
  } else if constexpr (std::is_same_v<T, char>) {
    return detail::quoted(std::string_view(&value, 1), '\'');
  } else if constexpr (std::is_floating_point_v<T>) {
    std::array<char, 128> digits{};
    const auto written = std::to_chars(digits.data(), std::to_address(digits.end()), value);
    return {digits.data(), written.ptr};
  } else if constexpr (std::is_integral_v<T>) {
    return std::to_string(value);
  } else if constexpr (std::is_convertible_v<const T&, std::string_view>) {
    return detail::quoted(std::string_view(value), '"');
  } else if constexpr (is_vector<T>::value) {
    std::string out = "[";
    bool first = true;
    for (const auto& elem : value) {
      if (!first) {
        out += ", ";
      }
      out += toString<typename T::value_type>(elem);
      first = false;
    }
    out += ']';
    return out;
  } else if constexpr (is_pair<T>::value) {
    return "(" + toString(value.first) + ", " + toString(value.second) + ")";
  } else if constexpr (streamable<T>) {
    std::ostringstream out;
    out << value;
    return out.str();
  } else {
    return "<unprintable>";
  }
}

/// @brief Generates a uniform integral value in an inclusive range.
/// @tparam T Integral type.
/// @param rng Random generator.
/// @param min Lower bound.
/// @param max Upper bound.
/// @return Value in [min, max].
template <typename T>
T uniform_int(GenRng& rng, T min, T max) {
  static_assert(std::is_integral_v<T> && !std::is_same_v<T, bool>, "uniform_int requires integral type");
  using U = std::make_unsigned_t<T>;
  const U umin = static_cast<U>(min);
  const U umax = static_cast<U>(max);
  const U range = static_cast<U>(umax - umin + 1);
  if (range == 0) {
    // The range holds every value of T, so the low bits of the next number are uniform in it.
    return static_cast<T>(rng.next());
  }
  const auto range64 = static_cast<uint64_t>(range);
  const uint64_t threshold = (UINT64_MAX / range64) * range64;
  while (true) {
    const uint64_t x = rng.next();
    if (x < threshold) {
      return static_cast<T>(static_cast<U>(umin + static_cast<U>(x % range64)));
    }
  }
}

/// @brief Lists the integral values between a target and a failing value.
/// @tparam T Integral type.
/// @param value Current failing value.
/// @param target Simplest value.
/// @return The target, then values at decreasing distances from `value`, down to its neighbour.
template <typename T>
std::vector<T> shrink_toward(T value, T target) {
  // Distances are unsigned because the one between two signed values may not fit in T.
  using U = std::make_unsigned_t<T>;
  const bool above = value > target;
  const U from = static_cast<U>(value);
  const U to = static_cast<U>(target);
  std::vector<T> candidates;
  U distance = above ? static_cast<U>(from - to) : static_cast<U>(to - from);
  while (distance > 0) {
    candidates.push_back(static_cast<T>(above ? static_cast<U>(from - distance) : static_cast<U>(from + distance)));
    // The last distances are 3, 2 and 1, so that a filter such as "is even" still finds a neighbour.
    distance = static_cast<U>(distance > 3 ? distance / 2 : distance - 1);
  }
  return candidates;
}

/// @brief Lists the floating-point values between a target and a failing value.
/// @tparam T Floating-point type.
/// @param value Current failing value.
/// @param target Simplest value.
/// @return The target, the value without decimals, and values at decreasing distances from `value`.
template <typename T>
std::vector<T> shrink_real_toward(T value, T target) {
  constexpr int halvings = 16;
  std::vector<T> candidates;
  const auto add = [&candidates, value, target](T candidate) {
    if (candidate != value && candidate >= std::min(value, target) && candidate <= std::max(value, target)) {
      candidates.push_back(candidate);
    }
  };
  add(target);
  add(std::trunc(value));
  T distance = value - target;
  for (int i = 0; i < halvings; ++i) {
    distance /= T{2};
    add(value - distance);
  }
  return candidates;
}

/// @brief Builds the sample of a value whose smaller values come from a function.
/// @tparam T Value type.
/// @param value The value.
/// @param shrink Function that lists the smaller values of a value.
/// @return The sample.
template <typename T>
Sample<T> unfold(T value, const std::shared_ptr<const std::function<std::vector<T>(const T&)>>& shrink) {
  const auto shrinker = [value, shrink](const Sample<T>::Visitor& accept) {
    const std::vector<T> candidates = (*shrink)(value);
    return std::ranges::any_of(candidates, [&](const T& smaller) { return accept(unfold<T>(smaller, shrink)); });
  };
  return Sample<T>(std::move(value), shrinker);
}

template <typename T>
Sample<std::vector<T>> vector_sample(const std::vector<Sample<T>>& elements, std::size_t min_size);

/// @brief Offers the vectors that result from removing elements, larger groups first.
/// @tparam T Element type.
/// @param elements Samples of the elements.
/// @param min_size Smallest size allowed.
/// @param accept Visitor of the smaller vectors.
/// @return Whether the visitor accepted one.
template <typename T>
bool any_shorter(const std::vector<Sample<T>>& elements, std::size_t min_size,
                 const typename Sample<std::vector<T>>::Visitor& accept) {
  for (std::size_t count = elements.size() - min_size; count > 0; count /= 2) {
    for (std::size_t start = 0; start + count <= elements.size(); start += count) {
      auto kept = elements;
      const auto first = std::next(kept.begin(), static_cast<std::ptrdiff_t>(start));
      kept.erase(first, std::next(first, static_cast<std::ptrdiff_t>(count)));
      if (accept(vector_sample(kept, min_size))) {
        return true;
      }
    }
  }
  return false;
}

/// @brief Offers the vectors that result from shrinking one element.
/// @tparam T Element type.
/// @param elements Samples of the elements.
/// @param min_size Smallest size allowed.
/// @param accept Visitor of the simpler vectors.
/// @return Whether the visitor accepted one.
template <typename T>
bool any_simpler(const std::vector<Sample<T>>& elements, std::size_t min_size,
                 const typename Sample<std::vector<T>>::Visitor& accept) {
  for (std::size_t i = 0; i < elements.size(); ++i) {
    const bool accepted = elements.at(i).any_shrink([&elements, &accept, min_size, i](const Sample<T>& smaller) {
      auto changed = elements;
      changed.at(i) = smaller;
      return accept(vector_sample(changed, min_size));
    });
    if (accepted) {
      return true;
    }
  }
  return false;
}

/// @brief Builds the sample of a vector from the samples of its elements.
/// @tparam T Element type.
/// @param elements Samples of the elements.
/// @param min_size Smallest size that the vector may shrink to.
/// @return The sample.
template <typename T>
Sample<std::vector<T>> vector_sample(const std::vector<Sample<T>>& elements, std::size_t min_size) {
  std::vector<T> values;
  values.reserve(elements.size());
  for (const auto& element : elements) {
    values.push_back(element.value());
  }
  return Sample<std::vector<T>>(
      std::move(values), [elements = elements, min_size](const Sample<std::vector<T>>::Visitor& accept) {
        return any_shorter(elements, min_size, accept) || any_simpler(elements, min_size, accept);
      });
}

/// @brief Builds the sample of a pair, which shrinks one side at a time.
/// @tparam A First type.
/// @tparam B Second type.
/// @param first Sample of the first value.
/// @param second Sample of the second value.
/// @return The sample.
template <typename A, typename B>
Sample<std::pair<A, B>> pair_sample(const Sample<A>& first, const Sample<B>& second) {
  return Sample<std::pair<A, B>>(
      std::pair<A, B>(first.value(), second.value()),
      [first = first, second = second](const Sample<std::pair<A, B>>::Visitor& accept) {
        return first.any_shrink([&](const Sample<A>& smaller) { return accept(pair_sample(smaller, second)); }) ||
               second.any_shrink([&](const Sample<B>& smaller) { return accept(pair_sample(first, smaller)); });
      });
}

/// @brief Builds the sample of a mapped value, which shrinks through its source.
/// @tparam U Mapped type.
/// @tparam T Source type.
/// @tparam F Mapping function type.
/// @param source Sample of the source value.
/// @param f Mapping function.
/// @return The sample.
template <typename U, typename T, typename F>
Sample<U> map_sample(const Sample<T>& source, const std::shared_ptr<const F>& f) {
  return Sample<U>(std::invoke(*f, source.value()), [source = source, f](const Sample<U>::Visitor& accept) {
    return source.any_shrink([&](const Sample<T>& smaller) { return accept(map_sample<U>(smaller, f)); });
  });
}

/// @brief Builds the sample of a filtered value, which shrinks only to values that the predicate accepts.
/// @tparam T Value type.
/// @tparam Pred Predicate type.
/// @param source Sample of an accepted value.
/// @param pred Predicate.
/// @return The sample.
template <typename T, typename Pred>
Sample<T> filter_sample(const Sample<T>& source, const std::shared_ptr<const Pred>& pred) {
  return Sample<T>(source.value(), [source = source, pred](const Sample<T>::Visitor& accept) {
    return source.any_shrink([&](const Sample<T>& smaller) {
      return std::invoke(*pred, smaller.value()) && accept(filter_sample(smaller, pred));
    });
  });
}
}  // namespace detail

/// @brief A generator of values of type T that know how to shrink.
/// @tparam T The type of generated values.
template <typename T>
class Gen {
 public:
  /// @brief Function type that generates a value using the provided RNG.
  using GenerateFunc = std::function<T(GenRng&)>;
  /// @brief Function type that returns shrink candidates for a failing value, simplest first.
  using ShrinkFunc = std::function<std::vector<T>(const T&)>;
  /// @brief Function type that generates a value together with its smaller values.
  using SampleFunc = std::function<Sample<T>(GenRng&)>;

  /// @brief Constructs a generator from a generation function and an optional shrink function.
  /// @param generate Function producing a value.
  /// @param shrink Function producing shrink candidates (empty if no shrinking).
  explicit Gen(GenerateFunc generate, ShrinkFunc shrink = {}) {
    if (shrink) {
      *this =
          from_samples([generate = std::move(generate), shrink = std::make_shared<const ShrinkFunc>(std::move(shrink))](
                           GenRng& rng) { return detail::unfold<T>(generate(rng), shrink); });
    } else {
      *this = from_samples([generate = std::move(generate)](GenRng& rng) { return Sample<T>(generate(rng)); });
    }
  }

  /// @brief Constructs a generator from a function that builds whole samples.
  /// @param sample Function producing a sample.
  /// @return The generator.
  [[nodiscard]] static Gen from_samples(SampleFunc sample) {
    Gen result;
    result.sample_ = std::make_shared<const SampleFunc>(std::move(sample));
    return result;
  }

  /// @brief Generates a value using the given RNG.
  /// @param rng Random generator.
  /// @return A generated value.
  [[nodiscard]] T generate(GenRng& rng) const { return sample(rng).value(); }

  /// @brief Generates a value together with the smaller values it can shrink to.
  /// @param rng Random generator.
  /// @return A sample.
  [[nodiscard]] Sample<T> sample(GenRng& rng) const { return (*sample_)(rng); }

 private:
  Gen() = default;

  std::shared_ptr<const SampleFunc> sample_;
};

namespace gen {

/// @brief Creates an integral generator with an inclusive range.
/// @tparam T Integral type (not bool).
/// @param min Lower bound.
/// @param max Upper bound (must be >= min).
/// @return A generator of T within [min, max] that shrinks toward the value of the range closest to zero.
/// @throws std::invalid_argument if min > max.
template <typename T>
Gen<T> integer(T min, T max) {
  static_assert(std::is_integral_v<T> && !std::is_same_v<T, bool>, "integer requires integral type");
  if (max < min) {
    throw std::invalid_argument("gen::integer: min > max");
  }
  return Gen<T>{
      [min, max](GenRng& rng) -> T { return detail::uniform_int<T>(rng, min, max); },
      [target = std::clamp(T{0}, min, max)](const T& v) { return detail::shrink_toward<T>(v, target); },
  };
}

/// @brief Creates an integral generator with the default range [0, 1000].
/// @tparam T Integral type (not bool) that can represent 1000.
/// @return A generator of T in [0, 1000].
template <typename T>
Gen<T> integer() {
  static_assert(static_cast<uint64_t>(std::numeric_limits<T>::max()) >= 1000,
                "integer<T>() generates up to 1000: give a range for a smaller type");
  return integer<T>(T{0}, static_cast<T>(1000));
}

/// @brief Creates a boolean generator with equal probability.
/// @return A generator of bool that shrinks true to false.
[[nodiscard]] Gen<bool> boolean();

/// @brief Creates a floating-point generator with an inclusive range.
/// @tparam T Floating-point type.
/// @param min Lower bound.
/// @param max Upper bound (must be >= min).
/// @return A generator of T in [min, max] that shrinks toward the value of the range closest to zero.
/// @throws std::invalid_argument if min > max or a bound is not finite.
template <typename T>
Gen<T> real(T min, T max) {
  static_assert(std::is_floating_point_v<T>, "real requires floating-point type");
  if (!std::isfinite(min) || !std::isfinite(max)) {
    throw std::invalid_argument("gen::real: the bounds must be finite");
  }
  if (max < min) {
    throw std::invalid_argument("gen::real: min > max");
  }
  return Gen<T>{
      [min, max](GenRng& rng) -> T {
        const T t = static_cast<T>(rng.next()) / static_cast<T>(UINT64_MAX);
        // `max - min` may overflow. Two statements keep compilers from fusing the products, which rounds differently.
        const T low = min * (T{1} - t);
        const T high = max * t;
        return std::clamp(low + high, min, max);
      },
      [target = std::clamp(T{0}, min, max)](const T& v) { return detail::shrink_real_toward<T>(v, target); },
  };
}

/// @brief Creates a floating-point generator with default range [0, 1].
/// @tparam T Floating-point type.
/// @return A generator of T in [0, 1].
template <typename T>
Gen<T> real() {
  return real<T>(T{0}, T{1});
}

/// @brief Creates a string generator with a length range and printable ASCII characters.
/// @param min_length Minimum length (default 0).
/// @param max_length Maximum length (default 10, must be >= min_length).
/// @return A generator of std::string that shrinks to fewer characters and to characters closer to 'a'.
/// @throws std::invalid_argument if min_length > max_length.
[[nodiscard]] Gen<std::string> string(std::size_t min_length = 0, std::size_t max_length = 10);

/// @brief Creates a vector generator with a size range and an inner generator.
/// @tparam T Element type.
/// @param inner Generator for elements.
/// @param min_size Minimum vector length (default 0).
/// @param max_size Maximum vector length (default 10, must be >= min_size).
/// @return A generator of std::vector<T> that shrinks to fewer elements and to smaller elements.
/// @throws std::invalid_argument if min_size > max_size.
template <typename T>
Gen<std::vector<T>> vector(const Gen<T>& inner, std::size_t min_size = 0, std::size_t max_size = 10) {
  if (min_size > max_size) {
    throw std::invalid_argument("gen::vector: min_size > max_size");
  }
  return Gen<std::vector<T>>::from_samples([inner = inner, min_size, max_size](GenRng& rng) {
    const auto len = detail::uniform_int<std::size_t>(rng, min_size, max_size);
    std::vector<Sample<T>> elements;
    elements.reserve(len);
    for (std::size_t i = 0; i < len; ++i) {
      elements.push_back(inner.sample(rng));
    }
    return detail::vector_sample(elements, min_size);
  });
}

/// @brief Creates a pair generator from two generators.
/// @tparam A First element type.
/// @tparam B Second element type.
/// @param a Generator for first.
/// @param b Generator for second.
/// @return A generator of std::pair<A, B>.
template <typename A, typename B>
Gen<std::pair<A, B>> pair(const Gen<A>& a, const Gen<B>& b) {
  return Gen<std::pair<A, B>>::from_samples([a = a, b = b](GenRng& rng) {
    // Two statements, because the order in which function arguments are evaluated is not fixed.
    const auto first = a.sample(rng);
    const auto second = b.sample(rng);
    return detail::pair_sample(first, second);
  });
}

/// @brief Creates a generator that randomly chooses one of several generators.
/// @tparam T Generated type.
/// @param gens Non-empty vector of generators.
/// @return A generator that delegates to a randomly chosen generator. A value shrinks within the generator it came
///         from.
/// @throws std::invalid_argument if gens is empty.
template <typename T>
Gen<T> one_of(const std::vector<Gen<T>>& gens) {
  if (gens.empty()) {
    throw std::invalid_argument("gen::one_of: empty vector");
  }
  return Gen<T>::from_samples([gens = gens](GenRng& rng) {
    return gens.at(detail::uniform_int<std::size_t>(rng, 0, gens.size() - 1)).sample(rng);
  });
}

/// @brief Maps a generator through a function, creating a generator of the result type.
/// @tparam T Source type.
/// @tparam F Callable type (invocable with const T&, returning U).
/// @param g Source generator.
/// @param f Mapping function.
/// @return A generator whose values are `f(g.generate(rng))`.
/// @note A mapped value shrinks by shrinking its source value and mapping the result again.
template <typename T, typename F>
auto map(const Gen<T>& g, const F& f) -> Gen<std::remove_cvref_t<std::invoke_result_t<const F&, const T&>>> {
  using U = std::remove_cvref_t<std::invoke_result_t<const F&, const T&>>;
  return Gen<U>::from_samples(
      [g = g, f = std::make_shared<const F>(f)](GenRng& rng) { return detail::map_sample<U>(g.sample(rng), f); });
}

/// @brief Creates a generator that randomly chooses an element from a vector.
/// @tparam T Value type.
/// @param values Non-empty vector of possible values, simplest first.
/// @return A generator returning one value from `values` uniformly, which shrinks toward the first one.
/// @throws std::invalid_argument if values is empty.
template <typename T>
Gen<T> element_of(const std::vector<T>& values) {
  if (values.empty()) {
    throw std::invalid_argument("gen::element_of: empty vector");
  }
  return map(integer<std::size_t>(0, values.size() - 1),
             [values = values](const std::size_t& index) -> T { return values.at(index); });
}

/// @brief Filters a generator with a predicate, returning only values that satisfy it.
/// @tparam T Generated type.
/// @tparam Pred Predicate callable (invocable with const T&, returning bool).
/// @param g Source generator.
/// @param pred Predicate that must return true for accepted values.
/// @return A generator that retries up to 100 times; if all fail, generation throws
///         `detail::FilterExhaustedError` (caught by `check` as `gave_up`).
/// @note A value shrinks only to values that satisfy the predicate.
template <typename T, typename Pred>
Gen<T> filter(const Gen<T>& g, const Pred& pred) {
  return Gen<T>::from_samples([g = g, pred = std::make_shared<const Pred>(pred)](GenRng& rng) {
    for (int i = 0; i < 100; ++i) {
      const auto sample = g.sample(rng);
      if (std::invoke(*pred, sample.value())) {
        return detail::filter_sample(sample, pred);
      }
    }
    throw detail::FilterExhaustedError();
  });
}

}  // namespace gen

/// @brief Configuration for `check`.
struct Config {
  std::optional<uint64_t> seed;    ///< If set, use this seed; otherwise use a random_device seed.
  std::size_t cases = 100;         ///< Number of test cases to run. With zero, `check` passes without running any.
  std::size_t max_shrinks = 1000;  ///< Maximum number of smaller values tried on failure.
};

/// @brief Result of a property check.
struct Result {
  bool passed = false;         ///< True if the property held for every case.
  bool gave_up = false;        ///< True if a filter refused 100 values in a row.
  std::size_t cases = 0;       ///< Number of cases run, including the one that failed.
  std::size_t shrinks = 0;     ///< Number of smaller values tried on failure, at most `Config::max_shrinks`.
  uint64_t seed = 0;           ///< Seed used for the run (for replay).
  std::string message;         ///< Text of the exception, if the counterexample makes the property throw.
  std::string counterexample;  ///< String representation of the smallest failing value found.
  std::string name;            ///< Name of the property.
};

namespace detail {
/// @brief Runs a property on one value.
/// @tparam T Value type.
/// @tparam Property Property type.
/// @param property Property to run.
/// @param value Value to give to it.
/// @return Nothing if the property holds; otherwise the text of the exception it threw, or an empty text.
template <typename T, typename Property>
std::optional<std::string> failure_of(Property& property, const T& value) {
  try {
    if constexpr (std::is_void_v<std::invoke_result_t<Property&, const T&>>) {
      std::invoke(property, value);
      return std::nullopt;
    } else {
      return std::invoke(property, value) ? std::nullopt : std::optional<std::string>(std::in_place);
    }
  } catch (const std::exception& error) {
    return error.what();
  } catch (...) {
    return "unknown exception";
  }
}

/// @brief Looks for the smallest failing value and writes it to a result.
/// @tparam T Value type.
/// @tparam Property Property type.
/// @param failing Sample of the value that failed.
/// @param property Property that failed.
/// @param max_shrinks Maximum number of smaller values to try.
/// @param result Result that receives the counterexample, its message and the number of values tried.
template <typename T, typename Property>
void minimise(const Sample<T>& failing, Property& property, std::size_t max_shrinks, Result& result) {
  Sample<T> current = failing;
  while (result.shrinks < max_shrinks) {
    std::optional<Sample<T>> smaller;
    const auto still_fails = [&](const Sample<T>& candidate) {
      if (result.shrinks == max_shrinks) {
        return true;
      }
      ++result.shrinks;
      const auto failure = failure_of(property, candidate.value());
      if (failure.has_value()) {
        result.message = *failure;
        smaller = candidate;
      }
      return failure.has_value();
    };
    try {
      static_cast<void>(current.any_shrink(still_fails));
    } catch (...) {
      // A shrink function, a mapping or a predicate threw: the value found so far is the counterexample.
      break;
    }
    if (!smaller.has_value()) {
      break;
    }
    current = *smaller;
  }
  result.counterexample = toString(current.value());
}
}  // namespace detail

/// @brief Runs a property test with shrinking.
/// @tparam T Generated value type.
/// @tparam Property Callable taking const T&, returning bool (true = pass) or void (pass unless it throws).
/// @param name Name of the property, kept in the result.
/// @param gen Generator of T.
/// @param property Property to check.
/// @param config Configuration (seed, cases, max_shrinks).
/// @return A `Result` describing the outcome.
/// @details Values are generated `config.cases` times. If the property returns false or throws, smaller values are
///          tried: the first one that still fails replaces the current one, until none fails or `max_shrinks` values
///          were tried. Filter exhaustion is reported as `gave_up = true` with `passed = false`. An exception from
///          the generator ends the run as a failure without a counterexample, and one from a shrink function ends
///          the shrinking. No exception from the property or the generator leaves this function.
template <typename T, typename Property>
Result check(std::string_view name, const Gen<T>& gen, Property property, Config config = {}) {
  Result result;
  result.name = name;
  result.seed = config.seed.has_value() ? *config.seed : detail::random_seed();
  GenRng rng(result.seed);

  for (std::size_t i = 0; i < config.cases; ++i) {
    std::optional<Sample<T>> sample;
    try {
      sample = gen.sample(rng);
    } catch (const detail::FilterExhaustedError&) {
      result.gave_up = true;
      result.message = "filter gave up";
      return result;
    } catch (const std::exception& error) {
      result.message = std::string("the generator threw: ") + error.what();
      return result;
    } catch (...) {
      result.message = "the generator threw: unknown exception";
      return result;
    }
    ++result.cases;
    const auto failure = detail::failure_of(property, sample->value());
    if (failure.has_value()) {
      result.message = *failure;
      detail::minimise(*sample, property, config.max_shrinks, result);
      return result;
    }
  }

  result.passed = true;
  return result;
}

/// @brief Formats a `Result` as a human-readable string.
/// @param result The result to format.
/// @return A string containing the name, pass/fail, cases, counterexample (if any), and the replay line.
/// @note The last line is exactly `replay with seed=<seed>`.
[[nodiscard]] std::string format(const Result& result);

}  // namespace trysac::property_test_lite
