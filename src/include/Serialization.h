#pragma once

#include "Codec.h"

#include <array>
#include <bit>
#include <expected>
#include <span>
#include <type_traits>

namespace MessageParser
{
    // ========================================================================
    // Message serialization (encode)
    // ========================================================================

    /// Encode a single field value into a byte array
    template<typename Field, typename T, std::size_t size>
    constexpr void encodeField(std::array<T, size> &msg, [[maybe_unused]] const Field &field, const decltype(Field::type) &value)
    {
        static_assert(
          Field::byteIndex <= size && Field::byteLength <= size - Field::byteIndex, "Field configuration exceeds the message bounds; check the field index and length.");
        using ValueType = std::remove_cvref_t<decltype(Field::type)>;
        const auto rawValue = [&value]() constexpr {
            if constexpr (std::is_enum_v<ValueType>)
            {
                return std::to_underlying(value);
            }
            else
            {
                return value;
            }
        }();

        if constexpr (Field::byteLength == 1)
        {
            msg.at(Field::byteIndex) = static_cast<std::uint8_t>(rawValue);
        }
        else
        {
            constexpr std::size_t BITS_PER_BYTE{ 8 };
            if constexpr (Field::byteOrder == ByteOrder::BigEndian)
            {
                for (std::size_t i = 0; i < Field::byteLength; ++i)
                {
                    msg.at(Field::byteIndex + i) = static_cast<std::uint8_t>(rawValue >> ((Field::byteLength - 1 - i) * BITS_PER_BYTE));
                }
            }
            else// LittleEndian
            {
                for (std::size_t i = 0; i < Field::byteLength; ++i)
                {
                    msg.at(Field::byteIndex + i) = static_cast<std::uint8_t>(rawValue >> (i * BITS_PER_BYTE));
                }
            }
        }
    }

    /// Encode a single field with range validation, returns expected
    template<typename Field, typename T, std::size_t size>
    [[nodiscard]] constexpr std::expected<void, FieldRanges::ParseError>
      encodeFieldChecked(std::array<T, size> &msg, [[maybe_unused]] const Field &field, const decltype(Field::type) &value)
    {
        static_assert(
          Field::byteIndex <= size && Field::byteLength <= size - Field::byteIndex, "Field configuration exceeds the message bounds; check the field index and length.");
        auto validated = RangeChecker<Field>(value);
        if (!validated.has_value())
        {
            return std::unexpected(validated.error());
        }
        encodeField(msg, field, value);
        return {};
    }

    /// Encode a float value into message bytes
    template<std::size_t index, ByteOrder Order = ByteOrder::BigEndian, typename T, std::size_t size>
    constexpr void encodeFloatField(std::array<T, size> &msg, float value)
    {
        static_assert(index <= size && 4 <= size - index, "Float field exceeds the message bounds; check its index.");
        const auto raw = std::bit_cast<std::uint32_t>(value);
        if constexpr (Order == ByteOrder::BigEndian)
        {
            for (std::size_t i = 0; i < 4; ++i)
            {
                msg.at(index + i) = static_cast<std::uint8_t>(raw >> ((3 - i) * 8));
            }
        }
        else
        {
            for (std::size_t i = 0; i < 4; ++i)
            {
                msg.at(index + i) = static_cast<std::uint8_t>(raw >> (i * 8));
            }
        }
    }

    /// Encode a double value into message bytes
    template<std::size_t index, ByteOrder Order = ByteOrder::BigEndian, typename T, std::size_t size>
    constexpr void encodeDoubleField(std::array<T, size> &msg, double value)
    {
        static_assert(index <= size && 8 <= size - index, "Double field exceeds the message bounds; check its index.");
        const auto raw = std::bit_cast<std::uint64_t>(value);
        if constexpr (Order == ByteOrder::BigEndian)
        {
            for (std::size_t i = 0; i < 8; ++i)
            {
                msg.at(index + i) = static_cast<std::uint8_t>(raw >> ((7 - i) * 8));
            }
        }
        else
        {
            for (std::size_t i = 0; i < 8; ++i)
            {
                msg.at(index + i) = static_cast<std::uint8_t>(raw >> (i * 8));
            }
        }
    }

    // ========================================================================
    // Cross-field validation
    // ========================================================================

    /// Validates a message using a cross-field predicate that receives the full message
    template<typename T, std::size_t size, typename Predicate>
    [[nodiscard]] constexpr bool validateCrossField(const std::array<T, size> &msg, Predicate &&pred)
    {
        return pred(msg);
    }

    /// Validates a message using multiple cross-field predicates (all must pass)
    template<typename T, std::size_t size, typename... Predicates>
    [[nodiscard]] constexpr bool validateCrossFields(const std::array<T, size> &msg, Predicates &&...preds)
    {
        return (preds(msg) && ...);
    }

    // ========================================================================
    // Optional/conditional fields
    // ========================================================================

    /// Parse a field only if a condition is true; returns std::nullopt if condition is false
    template<typename Field>
    [[nodiscard]] constexpr auto convertByteTypeIf(const auto &msg, [[maybe_unused]] const Field &field, bool condition)
      -> std::expected<std::optional<decltype(Field::type)>, FieldRanges::ParseError>
    {
        if (!condition)
        {
            return std::optional<decltype(Field::type)>{ std::nullopt };
        }
        auto result = convertByteType(msg, field);
        if (result.has_value())
        {
            return std::optional<decltype(Field::type)>{ *result };
        }
        return std::unexpected(result.error());
    }

}// namespace MessageParser
