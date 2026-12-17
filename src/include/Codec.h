#pragma once

#include "Fields.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <expected>
#include <ranges>
#include <span>
#include <tuple>
#include <type_traits>
#include <utility>

namespace MessageParser
{
    namespace detail
    {
        template<typename T>
        concept HasTupleSize = requires {
            std::tuple_size<std::remove_cvref_t<T>>::value;// NOLINT(modernize-type-traits): tuple_size_v is not SFINAE-friendly.
        };

        template<typename UInt, ByteOrder Order, typename Message>
        [[nodiscard]] constexpr UInt readUnsigned(const Message &msg, std::size_t index)
        {
            const auto element = [&msg](std::size_t position) -> decltype(auto) {
                if constexpr (requires { msg.at(position); })
                    return msg.at(position);
                else
                    return msg[position];
            };
            using Element = std::remove_cvref_t<decltype(element(index))>;
            if constexpr (!std::is_same_v<Element, std::uint8_t>)
            {
                UInt value{};
                for (std::size_t i = 0; i < sizeof(UInt); ++i)
                {
                    const auto shift = Order == ByteOrder::BigEndian ? (sizeof(UInt) - 1 - i) * 8 : i * 8;
                    value |= static_cast<UInt>(static_cast<UInt>(element(index + i)) << shift);
                }
                return value;
            }

            std::array<std::uint8_t, sizeof(UInt)> bytes{};
            for (std::size_t i = 0; i < bytes.size(); ++i)
                bytes[i] = static_cast<std::uint8_t>(element(index + i));

            if constexpr (std::endian::native == std::endian::little || std::endian::native == std::endian::big)
            {
                auto value = std::bit_cast<UInt>(bytes);
                if constexpr ((Order == ByteOrder::BigEndian && std::endian::native == std::endian::little)
                              || (Order == ByteOrder::LittleEndian && std::endian::native == std::endian::big))
                    value = std::byteswap(value);
                return value;
            }
            else
            {
                UInt value = 0;
                for (std::size_t i = 0; i < bytes.size(); ++i)
                {
                    const auto byte = Order == ByteOrder::BigEndian ? bytes[i] : bytes[bytes.size() - 1 - i];
                    value = static_cast<UInt>((value << 8) | byte);
                }
                return value;
            }
        }
    }// namespace detail

    // ========================================================================
    // Core parsing functions
    // ========================================================================

    [[nodiscard]] constexpr auto valueForComparison(const auto &value)
    {
        using Type = std::remove_cvref_t<decltype(value)>;
        if constexpr (std::is_enum_v<Type>)
        {
            return std::to_underlying(value);
        }
        else
        {
            return value;
        }
    }

    template<typename Field>
    [[nodiscard]] constexpr decltype(Field::type) getField(const auto &msg)
    {
        if constexpr (detail::HasTupleSize<decltype(msg)>)
        {
            constexpr std::size_t messageSize = std::tuple_size_v<std::remove_cvref_t<decltype(msg)>>;
            static_assert(Field::byteIndex < messageSize, "Field index exceeds the message bounds.");
        }
        using Type = decltype(Field::type);
        return static_cast<Type>(msg.at(Field::byteIndex));
    }

    template<typename... Fields>
    [[nodiscard]] consteval auto getSize() noexcept
    {
        std::size_t returnValue{ 0 };
        ((returnValue += Fields::byteLength), ...);
        return returnValue;
    }

    template<typename T, std::size_t size>
    [[nodiscard]] consteval auto getMessageSize([[maybe_unused]] const std::array<T, size> &value) noexcept
    {
        return size;
    }

    template<typename T, std::size_t size, typename... Fields>
    constexpr void parseMessage(const std::array<T, size> &msg, [[maybe_unused]] const Fields &...fields)
    {
        static_assert(getSize<Fields...>() == size, "Message size must equal the total configured field size.");
        static_assert(((Fields::byteIndex <= size && Fields::byteLength <= size - Fields::byteIndex) && ...),
          "Field configuration exceeds the message bounds; check the field index and length.");
        (static_cast<void>(getField<Fields>(msg)), ...);
    }

    template<typename Field>
        requires(FieldConfig<Field> || IsBitFieldConfiguration<Field>)
    [[nodiscard]] constexpr std::expected<decltype(Field::type), FieldRanges::ParseError> RangeChecker(const auto &value)
    {
        using RangeType = decltype(Field::range);
        if constexpr (FieldRanges::IsSpecificRange<RangeType>)
        {
            const auto res = std::ranges::find_if(Field::range.possibleValues, [&value](const auto &val) { return val == value; });
            if (res != Field::range.possibleValues.end())
            {
                return value;
            }
            return std::unexpected(FieldRanges::ParseError::ValueNotExist);
        }
        else if constexpr (FieldRanges::IsMinMaxRange<RangeType>)
        {
            const auto cmpValue = valueForComparison(value);
            const auto cmpMin = valueForComparison(Field::range.min);
            const auto cmpMax = valueForComparison(Field::range.max);

            if (cmpValue < cmpMin)
            {
                return std::unexpected(FieldRanges::ParseError::BelowRange);
            }
            if (cmpValue > cmpMax)
            {
                return std::unexpected(FieldRanges::ParseError::AboveRange);
            }
            return value;
        }
        else if constexpr (FieldRanges::IsCustomRange<RangeType>)
        {
            if (Field::range.predicate(value))
            {
                return value;
            }
            return std::unexpected(FieldRanges::ParseError::CustomValidationFailed);
        }
        else
        {
            return std::unexpected(FieldRanges::ParseError::ValueNotExist);
        }
    }

    [[nodiscard]] constexpr auto getType([[maybe_unused]] const auto &field)
    {
        using Type = decltype(field.type);
        if constexpr (std::is_enum_v<decltype(field.type)>)
        {
            using UnderlyingType = std::underlying_type_t<Type>;
            return UnderlyingType{};
        }
        else
        {
            return Type{};
        }
    }

    /// Returns the underlying integral value of an enum, or the value itself for non-enums.
    /// Uses C++23 std::to_underlying for enum types.
    [[nodiscard]] constexpr auto toUnderlying(const auto &value)
    {
        using Type = std::remove_cvref_t<decltype(value)>;
        if constexpr (std::is_enum_v<Type>)
        {
            return std::to_underlying(value);
        }
        else
        {
            return value;
        }
    }

    template<FieldConfig Field>
    [[nodiscard]] constexpr auto convertByteType(const auto &msg, [[maybe_unused]] const Field &field)
    {
        if constexpr (detail::HasTupleSize<decltype(msg)>)
        {
            constexpr std::size_t messageSize = std::tuple_size_v<std::remove_cvref_t<decltype(msg)>>;
            static_assert(Field::byteIndex <= messageSize && Field::byteLength <= messageSize - Field::byteIndex,
              "Field configuration exceeds the message bounds; check the field index and length.");
        }
        using Type = std::remove_cvref_t<decltype(Field::type)>;
        if constexpr (Field::byteLength == 1)
        {
            const auto tempValue = static_cast<Type>(msg.at(Field::byteIndex));
            return RangeChecker<Field>(tempValue);
        }
        else
        {
            using RawType = std::make_unsigned_t<decltype(getType(field))>;
            if constexpr (Field::byteLength == sizeof(RawType))
            {
                const auto value = detail::readUnsigned<RawType, Field::byteOrder>(msg, Field::byteIndex);
                return RangeChecker<Field>(static_cast<Type>(value));
            }
            else
            {
                RawType value{};
                for (std::size_t i = 0; i < Field::byteLength; ++i)
                {
                    const auto shift = Field::byteOrder == ByteOrder::BigEndian ? (Field::byteLength - 1 - i) * 8 : i * 8;
                    value |= static_cast<RawType>(static_cast<RawType>(msg.at(Field::byteIndex + i)) << shift);
                }
                return RangeChecker<Field>(static_cast<Type>(value));
            }
        }
    }

    /// Overload for std::span-based messages
    template<FieldConfig Field>
    [[nodiscard]] constexpr auto convertByteType(std::span<const std::uint8_t> msg, [[maybe_unused]] const Field &field)
    {
        if (Field::byteIndex > msg.size() || Field::byteLength > msg.size() - Field::byteIndex)
        {
            return std::expected<decltype(Field::type), FieldRanges::ParseError>{ std::unexpected(FieldRanges::ParseError::InvalidSize) };
        }
        using Type = std::remove_cvref_t<decltype(Field::type)>;
        if constexpr (Field::byteLength == 1)
        {
            const auto tempValue = static_cast<Type>(msg[Field::byteIndex]);
            return RangeChecker<Field>(tempValue);
        }
        else
        {
            using RawType = std::make_unsigned_t<decltype(getType(field))>;
            if constexpr (Field::byteLength == sizeof(RawType))
            {
                const auto value = detail::readUnsigned<RawType, Field::byteOrder>(msg, Field::byteIndex);
                return RangeChecker<Field>(static_cast<Type>(value));
            }
            else
            {
                RawType value{};
                for (std::size_t i = 0; i < Field::byteLength; ++i)
                {
                    const auto shift = Field::byteOrder == ByteOrder::BigEndian ? (Field::byteLength - 1 - i) * 8 : i * 8;
                    value |= static_cast<RawType>(static_cast<RawType>(msg[Field::byteIndex + i]) << shift);
                }
                return RangeChecker<Field>(static_cast<Type>(value));
            }
        }
    }

    // ========================================================================
    // Bit-field parsing
    // ========================================================================

    /// Parse a bit-field from a message byte array
    template<typename BitField>
        requires IsBitFieldConfiguration<BitField>
    [[nodiscard]] constexpr auto convertBitField(const auto &msg, [[maybe_unused]] const BitField &field)
    {
        using Type = std::remove_cvref_t<decltype(BitField::type)>;

        if constexpr (detail::HasTupleSize<decltype(msg)>)
        {
            constexpr std::size_t messageSize = std::tuple_size_v<std::remove_cvref_t<decltype(msg)>>;
            static_assert(BitField::byteIndex <= messageSize && BitField::byteLength <= messageSize - BitField::byteIndex,
              "Bit-field extends beyond the message bounds; check its byte index and bit width.");
        }
        else if (BitField::byteIndex > msg.size() || BitField::byteLength > msg.size() - BitField::byteIndex)
        {
            return std::expected<decltype(BitField::type), FieldRanges::ParseError>{ std::unexpected(FieldRanges::ParseError::InvalidSize) };
        }

        std::uint64_t raw{};
        std::size_t dbcBit{};
        if constexpr (requires { BitField::dbcOrder; })
            dbcBit = BitField::startBit;
        for (std::size_t i = 0; i < BitField::bitLen; ++i)
        {
            if constexpr (requires { BitField::dbcOrder; })
            {
#ifdef _MSC_VER
                // The field extent is checked above; MSVC cannot infer the DBC traversal bounds.
#pragma warning(suppress : 28020)
#endif
                const auto bit = static_cast<std::uint64_t>((msg[dbcBit / 8] >> (dbcBit % 8)) & 1U);
                if constexpr (BitField::dbcOrder == DbcBitOrder::Intel)
                    raw |= bit << i;
                else
                    raw = (raw << 1) | bit;
                if (i + 1 < BitField::bitLen)
                    dbcBit = BitField::dbcOrder == DbcBitOrder::Intel ? dbcBit + 1 : (dbcBit % 8 == 0 ? dbcBit + 15 : dbcBit - 1);
            }
            else
            {
                const auto bit = BitField::bitOff + i;
                raw = (raw << 1) | static_cast<std::uint64_t>((msg[BitField::byteIndex + bit / 8] >> (7 - bit % 8)) & 1U);
            }
        }

        using Base = DefaultRangeValueType<Type>;
        if constexpr (std::is_signed_v<Base> && BitField::bitLen < 64)
        {
            if ((raw & (std::uint64_t{ 1 } << (BitField::bitLen - 1))) != 0)
                raw |= (~std::uint64_t{ 0 }) << BitField::bitLen;
        }
        const auto value = static_cast<Type>(static_cast<Base>(raw));
        return RangeChecker<BitField>(value);
    }

    namespace detail
    {
        [[nodiscard]] constexpr bool finite(double value) noexcept
        {
            return value >= -std::numeric_limits<double>::max() && value <= std::numeric_limits<double>::max();
        }
    }// namespace detail

    template<IsScaledFieldConfiguration Field>
    [[nodiscard]] constexpr std::expected<double, FieldRanges::ParseError> convertScaled(const auto &msg, const Field &field)
    {
        if (!detail::finite(field.factor) || field.factor == 0 || !detail::finite(field.offset))
            return std::unexpected(FieldRanges::ParseError::CustomValidationFailed);
        const auto &rawField = static_cast<const typename Field::raw_field_type &>(field);
        const auto raw = [&] {
            if constexpr (IsBitFieldConfiguration<typename Field::raw_field_type>)
                return convertBitField(msg, rawField);
            else
                return convertByteType(msg, rawField);
        }();
        if (!raw)
            return std::unexpected(raw.error());
        const double physical = static_cast<double>(valueForComparison(*raw)) * field.factor + field.offset;
        if (!detail::finite(physical))
            return std::unexpected(FieldRanges::ParseError::AboveRange);
        return physical;
    }

    // ========================================================================
    // Floating-point field support
    // ========================================================================

    /// Parse a floating-point field (float or double) from raw bytes
    template<std::size_t index, ByteOrder Order = ByteOrder::BigEndian>
    [[nodiscard]] constexpr auto getFloatField(const auto &msg)
    {
        if constexpr (detail::HasTupleSize<decltype(msg)>)
        {
            constexpr std::size_t messageSize = std::tuple_size_v<std::remove_cvref_t<decltype(msg)>>;
            static_assert(index <= messageSize && 4 <= messageSize - index, "Float field exceeds the message bounds; check its index.");
        }
        const auto raw = detail::readUnsigned<std::uint32_t, Order>(msg, index);
        return std::bit_cast<float>(raw);
    }

    template<std::size_t index, ByteOrder Order = ByteOrder::BigEndian>
    [[nodiscard]] constexpr auto getDoubleField(const auto &msg)
    {
        if constexpr (detail::HasTupleSize<decltype(msg)>)
        {
            constexpr std::size_t messageSize = std::tuple_size_v<std::remove_cvref_t<decltype(msg)>>;
            static_assert(index <= messageSize && 8 <= messageSize - index, "Double field exceeds the message bounds; check its index.");
        }
        const auto raw = detail::readUnsigned<std::uint64_t, Order>(msg, index);
        return std::bit_cast<double>(raw);
    }

    // ========================================================================
    // Signed integer support
    // ========================================================================

    /// Parse a signed integer field - works with int8_t, int16_t, int32_t
    /// Uses the same FieldConfiguration but with signed types
    // (Already supported via FieldConfiguration with signed FieldType;
    //  the bit_cast and range checking work for signed types naturally)

    // ========================================================================
    // Batch operations
    // ========================================================================

    /// Converts all fields from a message at compile time, returning a tuple of results.
    template<typename T, std::size_t size, FieldConfig... Fields>
    [[nodiscard]] constexpr auto convertAll(const std::array<T, size> &msg, const Fields &...fields)
    {
        return std::make_tuple(convertByteType(msg, fields)...);
    }

    /// Overload for std::span
    template<FieldConfig... Fields>
    [[nodiscard]] constexpr auto convertAll(std::span<const std::uint8_t> msg, const Fields &...fields)
    {
        return std::make_tuple(convertByteType(msg, fields)...);
    }

    /// Checks whether all fields in the message have valid values.
    template<typename T, std::size_t size, FieldConfig... Fields>
    [[nodiscard]] constexpr bool validateMessage(const std::array<T, size> &msg, const Fields &...fields)
    {
        return (convertByteType(msg, fields).has_value() && ...);
    }

    /// Overload for std::span
    template<FieldConfig... Fields>
    [[nodiscard]] constexpr bool validateMessage(std::span<const std::uint8_t> msg, const Fields &...fields)
    {
        return (convertByteType(msg, fields).has_value() && ...);
    }

    /// A compile-time message schema that groups field configurations.
    template<IsFieldConfiguration... Fields>
    struct MessageSchema
    {
        std::tuple<Fields...> fields;

        constexpr explicit MessageSchema(Fields... configuredFields) : fields{ configuredFields... }
        {}

        /// Parse all fields in this schema.
        template<typename Message>
        [[nodiscard]] constexpr auto convertAll(const Message &msg) const
        {
            return std::apply([&msg](const auto &...configuredFields) { return MessageParser::convertAll(msg, configuredFields...); }, fields);
        }

        /// Validate all fields in this schema.
        template<typename Message>
        [[nodiscard]] constexpr bool validate(const Message &msg) const
        {
            return std::apply([&msg](const auto &...configuredFields) { return MessageParser::validateMessage(msg, configuredFields...); }, fields);
        }

        /// Parse using parseMessage for the schema fields.
        template<typename Message>
        constexpr void parse(const Message &msg) const
        {
            std::apply([&msg](const auto &...configuredFields) { MessageParser::parseMessage(msg, configuredFields...); }, fields);
        }

        /// Total byte size as defined by configured fields.
        [[nodiscard]] static consteval std::size_t sizeBytes() noexcept
        {
            return getSize<Fields...>();
        }
    };

    /// Factory for creating a compile-time schema from field configurations.
    template<IsFieldConfiguration... Fields>
    [[nodiscard]] constexpr auto makeSchema(Fields... fields)
    {
        return MessageSchema<Fields...>{ fields... };
    }

    template<std::size_t FieldIndex, typename Message>
    [[nodiscard]] constexpr std::expected<std::tuple<>, FieldRanges::ParseFailure> convertAllDetailedImpl(const Message &)
    {
        return std::tuple<>{};
    }

    template<std::size_t FieldIndex, typename Message, typename Field, typename... Fields>
    [[nodiscard]] constexpr auto convertAllDetailedImpl(const Message &msg, const Field &field, const Fields &...fields)
      -> std::expected<std::tuple<decltype(Field::type), decltype(Fields::type)...>, FieldRanges::ParseFailure>
    {
        const auto parsed = [&] {
            if constexpr (IsScaledFieldConfiguration<Field>)
                return convertScaled(msg, field);
            else if constexpr (IsBitFieldConfiguration<Field>)
                return convertBitField(msg, field);
            else
                return convertByteType(msg, field);
        }();
        if (!parsed)
        {
            if constexpr (IsNamedFieldConfiguration<Field>)
            {
                return std::unexpected(FieldRanges::ParseFailure{ parsed.error(), FieldIndex, field.name });
            }
            else
            {
                return std::unexpected(FieldRanges::ParseFailure{ parsed.error(), FieldIndex });
            }
        }

        auto remaining = convertAllDetailedImpl<FieldIndex + 1>(msg, fields...);
        if (!remaining)
        {
            return std::unexpected(remaining.error());
        }
        return std::tuple_cat(std::tuple<decltype(Field::type)>{ *parsed }, std::move(*remaining));
    }

    /// Parses fields in order and reports the first failing field and its name, if available.
    template<typename T, std::size_t size, FieldConfig... Fields>
    [[nodiscard]] constexpr auto convertAllDetailed(const std::array<T, size> &msg, const Fields &...fields)
    {
        return convertAllDetailedImpl<0>(msg, fields...);
    }

    /// Span overload for detailed parsing; short buffers report InvalidSize.
    template<FieldConfig... Fields>
    [[nodiscard]] constexpr auto convertAllDetailed(std::span<const std::uint8_t> msg, const Fields &...fields)
    {
        return convertAllDetailedImpl<0>(msg, fields...);
    }

    /// Returns the first validation failure with its field index and optional name.
    template<typename T, std::size_t size, FieldConfig... Fields>
    [[nodiscard]] constexpr std::expected<void, FieldRanges::ParseFailure> validateMessageDetailed(const std::array<T, size> &msg, const Fields &...fields)
    {
        return convertAllDetailed(msg, fields...).transform([](const auto &) {});
    }

    /// Span overload for detailed validation.
    template<FieldConfig... Fields>
    [[nodiscard]] constexpr std::expected<void, FieldRanges::ParseFailure> validateMessageDetailed(std::span<const std::uint8_t> msg, const Fields &...fields)
    {
        return convertAllDetailed(msg, fields...).transform([](const auto &) {});
    }

}// namespace MessageParser
