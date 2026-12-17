#pragma once

#include "Codec.h"

#include <array>
#include <bit>
#include <expected>
#include <span>
#include <type_traits>

namespace MessageParser
{
    namespace detail
    {
        template<ByteOrder Order, typename UInt, typename T, std::size_t size>
        constexpr void writeUnsigned(std::array<T, size> &msg, std::size_t index, UInt value)
        {
            std::array<std::uint8_t, sizeof(UInt)> bytes{};
            if constexpr (std::endian::native == std::endian::little || std::endian::native == std::endian::big)
            {
                if constexpr ((Order == ByteOrder::BigEndian && std::endian::native == std::endian::little)
                              || (Order == ByteOrder::LittleEndian && std::endian::native == std::endian::big))
                    value = std::byteswap(value);
                bytes = std::bit_cast<decltype(bytes)>(value);
            }
            else
            {
                for (std::size_t i = 0; i < bytes.size(); ++i)
                {
                    const auto shift = Order == ByteOrder::BigEndian ? (bytes.size() - 1 - i) * 8 : i * 8;
                    bytes[i] = static_cast<std::uint8_t>(value >> shift);
                }
            }
            for (std::size_t i = 0; i < bytes.size(); ++i)
                msg.at(index + i) = bytes[i];
        }
    }// namespace detail

    // ========================================================================
    // Message serialization (encode)
    // ========================================================================

    /// Encode a single field value into a byte array
    template<FieldConfig Field, typename T, std::size_t size>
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
            using RawType = std::make_unsigned_t<decltype(rawValue)>;
            if constexpr (Field::byteLength == sizeof(RawType))
            {
                detail::writeUnsigned<Field::byteOrder>(msg, Field::byteIndex, static_cast<RawType>(rawValue));
            }
            else
            {
                for (std::size_t i = 0; i < Field::byteLength; ++i)
                {
                    const auto shift = Field::byteOrder == ByteOrder::BigEndian ? (Field::byteLength - 1 - i) * 8 : i * 8;
                    msg.at(Field::byteIndex + i) = static_cast<std::uint8_t>(static_cast<RawType>(rawValue) >> shift);
                }
            }
        }
    }

    /// Encode a single field with range validation, returns expected
    template<FieldConfig Field, typename T, std::size_t size>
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
        detail::writeUnsigned<Order>(msg, index, std::bit_cast<std::uint32_t>(value));
    }

    /// Encode a double value into message bytes
    template<std::size_t index, ByteOrder Order = ByteOrder::BigEndian, typename T, std::size_t size>
    constexpr void encodeDoubleField(std::array<T, size> &msg, double value)
    {
        static_assert(index <= size && 8 <= size - index, "Double field exceeds the message bounds; check its index.");
        detail::writeUnsigned<Order>(msg, index, std::bit_cast<std::uint64_t>(value));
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
    template<FieldConfig Field>
    [[nodiscard]] constexpr auto convertByteTypeIf(const auto &msg, [[maybe_unused]] const Field &field, bool condition)
      -> std::expected<std::optional<decltype(Field::type)>, FieldRanges::ParseError>
    {
        if (!condition)
        {
            return std::optional<decltype(Field::type)>{ std::nullopt };
        }
        return convertByteType(msg, field).transform([](const auto &value) { return std::optional<decltype(Field::type)>{ value }; });
    }

}// namespace MessageParser
