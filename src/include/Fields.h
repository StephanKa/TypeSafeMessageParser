#pragma once

#include "Ranges.h"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>
#include <type_traits>

/// Byte order specification for multi-byte field parsing.
enum class ByteOrder : std::uint8_t
{
    BigEndian,
    LittleEndian
};

template<typename T>
struct DefaultRangeValueTypeHelper
{
    using type = T;
};

template<typename T>
    requires std::is_enum_v<T>
struct DefaultRangeValueTypeHelper<T>
{
    using type = std::underlying_type_t<T>;
};

template<typename T>
using DefaultRangeValueType = DefaultRangeValueTypeHelper<T>::type;

// definition of a Field
template<std::size_t index,
  typename FieldType,
  auto Range =
    FieldRanges::MinMaxRange{ .min = std::numeric_limits<DefaultRangeValueType<FieldType>>::lowest(), .max = std::numeric_limits<DefaultRangeValueType<FieldType>>::max() },
  ByteOrder Order = ByteOrder::BigEndian>
struct FieldConfiguration
{
    static constexpr std::size_t byteIndex{ index };
    static constexpr std::size_t byteLength{ sizeof(FieldType) };
    static constexpr FieldType type{};
    static constexpr decltype(Range) range{ Range };
    static constexpr ByteOrder byteOrder{ Order };
};

// ============================================================================
// Bit-field support
// ============================================================================

/// Configuration for a field that spans partial bytes (bit-level access)
template<std::size_t byteIdx,
  std::size_t bitOffset,
  std::size_t bitWidth,
  typename FieldType,
  auto Range =
    FieldRanges::MinMaxRange{ .min = std::numeric_limits<DefaultRangeValueType<FieldType>>::lowest(), .max = std::numeric_limits<DefaultRangeValueType<FieldType>>::max() }>
struct BitFieldConfiguration
{
    static_assert(bitWidth > 0, "Bit-field width must be greater than zero.");
    static_assert(bitWidth <= 32, "Bit-field width cannot exceed the 32-bit decoder.");
    static_assert(bitOffset + bitWidth <= 32, "Bit-field offset plus width cannot exceed the 32-bit decoder.");

    static constexpr std::size_t byteIndex{ byteIdx };
    static constexpr std::size_t bitOff{ bitOffset };
    static constexpr std::size_t bitLen{ bitWidth };
    static constexpr std::size_t byteLength{ (bitOffset + bitWidth + 7) / 8 };
    static constexpr FieldType type{};
    static constexpr decltype(Range) range{ Range };
    static constexpr auto byteOrder{ ByteOrder::BigEndian };
};

// ============================================================================
// Named field support
// ============================================================================

/// A FieldConfiguration with an attached compile-time name for debug/logging
template<std::size_t index,
  typename FieldType,
  auto Range =
    FieldRanges::MinMaxRange{ .min = std::numeric_limits<DefaultRangeValueType<FieldType>>::lowest(), .max = std::numeric_limits<DefaultRangeValueType<FieldType>>::max() },
  ByteOrder Order = ByteOrder::BigEndian>
struct NamedFieldConfiguration
{
    static constexpr std::size_t byteIndex{ index };
    static constexpr std::size_t byteLength{ sizeof(FieldType) };
    static constexpr FieldType type{};
    static constexpr decltype(Range) range{ Range };
    static constexpr ByteOrder byteOrder{ Order };
    std::string_view name{};
};

namespace MessageParser
{
    // ========================================================================
    // Concepts
    // ========================================================================

    /// Concept that constrains a type to be a valid FieldConfiguration.
    template<typename T>
    concept IsFieldConfiguration = requires {
        { T::byteIndex } -> std::convertible_to<std::size_t>;
        { T::byteLength } -> std::convertible_to<std::size_t>;
        T::type;
        T::range;
    };

    template<typename T>
    concept FieldConfig = IsFieldConfiguration<T>;

    /// Concept for bit-field configurations
    template<typename T>
    concept IsBitFieldConfiguration = requires {
        { T::byteIndex } -> std::convertible_to<std::size_t>;
        { T::bitOff } -> std::convertible_to<std::size_t>;
        { T::bitLen } -> std::convertible_to<std::size_t>;
        T::type;
        T::range;
    };

    /// Concept for named field configurations
    template<typename T>
    concept IsNamedFieldConfiguration = IsFieldConfiguration<T> && requires(T t) {
        { t.name } -> std::convertible_to<std::string_view>;
    };

    // ========================================================================
    // Compile-time factory helpers
    // ========================================================================

    /// Compile-time factory for creating field configurations.
    template<std::size_t index,
      typename FieldType,
      auto Range = FieldRanges::MinMaxRange{ .min = std::numeric_limits<DefaultRangeValueType<FieldType>>::lowest(),
        .max = std::numeric_limits<DefaultRangeValueType<FieldType>>::max() },
      ByteOrder Order = ByteOrder::BigEndian>
    [[nodiscard]] consteval auto makeField()
    {
        return FieldConfiguration<index, FieldType, Range, Order>{};
    }

    /// Compile-time factory for creating bit-field configurations.
    template<std::size_t byteIdx,
      std::size_t bitOffset,
      std::size_t bitWidth,
      typename FieldType,
      auto Range = FieldRanges::MinMaxRange{ .min = std::numeric_limits<DefaultRangeValueType<FieldType>>::lowest(),
        .max = std::numeric_limits<DefaultRangeValueType<FieldType>>::max() }>
    [[nodiscard]] consteval auto makeBitField()
    {
        return BitFieldConfiguration<byteIdx, bitOffset, bitWidth, FieldType, Range>{};
    }

}// namespace MessageParser
