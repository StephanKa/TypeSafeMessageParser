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
    static_assert(bitWidth <= 64, "Bit-field width cannot exceed 64 bits.");
    static_assert(bitOffset <= std::numeric_limits<std::size_t>::max() - bitWidth - 7, "Bit-field extent overflows size_t.");
    static_assert(std::is_integral_v<DefaultRangeValueType<FieldType>> && !std::is_same_v<DefaultRangeValueType<FieldType>, bool>,
      "Bit fields require an integral or enumeration type.");
    static_assert(bitWidth <= std::numeric_limits<std::make_unsigned_t<DefaultRangeValueType<FieldType>>>::digits, "Bit-field width exceeds the value type.");

    static constexpr std::size_t byteIndex{ byteIdx };
    static constexpr std::size_t bitOff{ bitOffset };
    static constexpr std::size_t bitLen{ bitWidth };
    static constexpr std::size_t byteLength{ (bitOffset + bitWidth + 7) / 8 };
    static constexpr FieldType type{};
    static constexpr decltype(Range) range{ Range };
    static constexpr auto byteOrder{ ByteOrder::BigEndian };
};

enum class DbcBitOrder : std::uint8_t
{
    Intel,
    Motorola
};

/// DBC start-bit numbering: Intel starts at the least significant bit, Motorola at the most significant bit.
template<std::size_t StartBit,
  std::size_t Width,
  typename FieldType,
  DbcBitOrder Order,
  auto Range =
    FieldRanges::MinMaxRange{ .min = std::numeric_limits<DefaultRangeValueType<FieldType>>::lowest(), .max = std::numeric_limits<DefaultRangeValueType<FieldType>>::max() }>
struct DbcBitFieldConfiguration
{
    static_assert(Width > 0 && Width <= 64, "DBC bit-field width must be between 1 and 64 bits.");
    static_assert(StartBit <= std::numeric_limits<std::size_t>::max() - 128, "DBC bit-field extent overflows size_t.");
    static_assert(std::is_integral_v<DefaultRangeValueType<FieldType>> && !std::is_same_v<DefaultRangeValueType<FieldType>, bool>,
      "DBC bit fields require an integral or enumeration type.");
    static_assert(Width <= std::numeric_limits<std::make_unsigned_t<DefaultRangeValueType<FieldType>>>::digits, "DBC bit-field width exceeds the value type.");

    [[nodiscard]] static consteval std::size_t lastBit()
    {
        std::size_t bit = StartBit;
        for (std::size_t i = 1; i < Width; ++i)
            bit = Order == DbcBitOrder::Intel ? bit + 1 : (bit % 8 == 0 ? bit + 15 : bit - 1);
        return bit;
    }

    static constexpr std::size_t byteIndex{ StartBit / 8 };
    static constexpr std::size_t bitOff{ StartBit % 8 };
    static constexpr std::size_t bitLen{ Width };
    static constexpr std::size_t byteLength{ lastBit() / 8 - byteIndex + 1 };
    static constexpr std::size_t startBit{ StartBit };
    static constexpr DbcBitOrder dbcOrder{ Order };
    static constexpr FieldType type{};
    static constexpr decltype(Range) range{ Range };
    static constexpr auto byteOrder{ Order == DbcBitOrder::Intel ? ByteOrder::LittleEndian : ByteOrder::BigEndian };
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

/// Interprets an integral raw field as physical = raw * factor + offset.
template<typename RawField>
struct ScaledFieldConfiguration : RawField
{
    using raw_field_type = RawField;
    static constexpr double type{};
    double factor{ 1.0 };
    double offset{};
    std::string_view unit{};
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

    template<typename T>
    concept IsScaledFieldConfiguration = requires(T field) {
        typename T::raw_field_type;
        { field.factor } -> std::convertible_to<double>;
        { field.offset } -> std::convertible_to<double>;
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
