#pragma once

#include "Codec.h"

#include <algorithm>
#include <array>
#include <bit>
#include <expected>
#include <limits>
#include <span>
#include <tuple>
#include <type_traits>
#include <utility>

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

    /// Encode a bit field without changing surrounding bits.
    template<IsBitFieldConfiguration Field, typename T, std::size_t size>
    [[nodiscard]] constexpr std::expected<void, FieldRanges::ParseError> encodeBitFieldChecked(std::array<T, size> &msg, const Field &, const decltype(Field::type) &value)
    {
        static_assert(Field::byteIndex <= size && Field::byteLength <= size - Field::byteIndex, "Bit-field exceeds the message bounds.");
        using Base = DefaultRangeValueType<std::remove_cv_t<decltype(Field::type)>>;
        const auto numeric = static_cast<Base>(value);
        if (auto validated = RangeChecker<Field>(value); !validated)
            return std::unexpected(validated.error());
        if constexpr (Field::bitLen < 64)
        {
            if constexpr (std::is_signed_v<Base>)
            {
                constexpr auto limit = std::int64_t{ 1 } << (Field::bitLen - 1);
                if (numeric < -limit)
                    return std::unexpected(FieldRanges::ParseError::BelowRange);
                if (numeric >= limit)
                    return std::unexpected(FieldRanges::ParseError::AboveRange);
            }
            else if (static_cast<std::uint64_t>(numeric) > ((std::uint64_t{ 1 } << Field::bitLen) - 1))
                return std::unexpected(FieldRanges::ParseError::AboveRange);
        }

        const auto raw = static_cast<std::uint64_t>(numeric);
        std::size_t dbcBit{};
        if constexpr (requires { Field::dbcOrder; })
            dbcBit = Field::startBit;
        for (std::size_t i = 0; i < Field::bitLen; ++i)
        {
            std::size_t byteIndex{};
            std::size_t bitIndex{};
            std::size_t valueBit{};
            if constexpr (requires { Field::dbcOrder; })
            {
                byteIndex = dbcBit / 8;
                bitIndex = dbcBit % 8;
                valueBit = Field::dbcOrder == DbcBitOrder::Intel ? i : Field::bitLen - 1 - i;
                if (i + 1 < Field::bitLen)
                    dbcBit = Field::dbcOrder == DbcBitOrder::Intel ? dbcBit + 1 : (dbcBit % 8 == 0 ? dbcBit + 15 : dbcBit - 1);
            }
            else
            {
                const auto bit = Field::bitOff + i;
                byteIndex = Field::byteIndex + bit / 8;
                bitIndex = 7 - bit % 8;
                valueBit = Field::bitLen - 1 - i;
            }
            const auto mask = static_cast<std::uint8_t>(1U << bitIndex);
            auto byte = static_cast<std::uint8_t>(msg.at(byteIndex));
            byte = static_cast<std::uint8_t>((byte & static_cast<std::uint8_t>(~mask)) | (((raw >> valueBit) & 1U) != 0 ? mask : 0));
            msg.at(byteIndex) = static_cast<T>(byte);
        }
        return {};
    }

    template<IsScaledFieldConfiguration Field, typename T, std::size_t size>
    [[nodiscard]] constexpr std::expected<void, FieldRanges::ParseError> encodeScaledChecked(std::array<T, size> &msg, const Field &field, double physical)
    {
        using RawField = typename Field::raw_field_type;
        using Raw = std::remove_cv_t<decltype(RawField::type)>;
        using Base = DefaultRangeValueType<Raw>;
        static_assert(std::is_integral_v<Base> && !std::is_same_v<Base, bool>, "Scaled fields require an integral raw type.");
        if (!detail::finite(field.factor) || field.factor == 0 || !detail::finite(field.offset) || !detail::finite(physical))
            return std::unexpected(FieldRanges::ParseError::CustomValidationFailed);

        const long double inverse = (static_cast<long double>(physical) - static_cast<long double>(field.offset)) / static_cast<long double>(field.factor);
        long double upper = 1;
        for (int i = 0; i < std::numeric_limits<Base>::digits; ++i)
            upper *= 2;
        const long double lower = std::is_signed_v<Base> ? -upper : 0;
        if (inverse < lower)
            return std::unexpected(FieldRanges::ParseError::BelowRange);
        if (!(inverse < upper))
            return std::unexpected(FieldRanges::ParseError::AboveRange);
        auto numeric = static_cast<Base>(inverse);
        const auto fraction = inverse - static_cast<long double>(numeric);
        if (fraction >= 0.5L)
        {
            if (numeric == std::numeric_limits<Base>::max())
                return std::unexpected(FieldRanges::ParseError::AboveRange);
            ++numeric;
        }
        else if (fraction <= -0.5L)
        {
            if (numeric == std::numeric_limits<Base>::lowest())
                return std::unexpected(FieldRanges::ParseError::BelowRange);
            --numeric;
        }
        if (static_cast<double>(numeric) * field.factor + field.offset != physical)
            return std::unexpected(FieldRanges::ParseError::CustomValidationFailed);

        const auto &rawField = static_cast<const RawField &>(field);
        const auto raw = static_cast<Raw>(numeric);
        if constexpr (IsBitFieldConfiguration<RawField>)
            return encodeBitFieldChecked(msg, rawField, raw);
        else
            return encodeFieldChecked(msg, rawField, raw);
    }

    namespace detail
    {
        template<FieldConfig... Fields>
        [[nodiscard]] consteval std::size_t messageExtent()
        {
            static_assert(((Fields::byteIndex <= std::numeric_limits<std::size_t>::max() - Fields::byteLength) && ...), "Field extent overflows size_t.");
            std::size_t extent{};
            ((extent = std::max(extent, Fields::byteIndex + Fields::byteLength)), ...);
            return extent;
        }

        template<typename Field>
        [[nodiscard]] constexpr FieldRanges::ParseFailure fieldFailure(FieldRanges::ParseError error, std::size_t index, const Field &field)
        {
            if constexpr (IsNamedFieldConfiguration<Field>)
                return { .code = error, .fieldIndex = index, .fieldName = field.name };
            else
                return { .code = error, .fieldIndex = index };
        }

        struct LayoutField
        {
            std::size_t byteIndex;
            std::size_t bitOffset;
            std::size_t bitCount;
            std::size_t startBit;
            int mode;
        };

        template<FieldConfig Field>
        [[nodiscard]] consteval LayoutField layoutField()
        {
            if constexpr (IsBitFieldConfiguration<Field>)
            {
                if constexpr (requires { Field::dbcOrder; })
                {
                    if constexpr (Field::dbcOrder == DbcBitOrder::Intel)
                        return { Field::byteIndex, 0, Field::bitLen, Field::startBit, 2 };
                    else
                        return { Field::byteIndex, 0, Field::bitLen, Field::startBit, 3 };
                }
                else
                    return { Field::byteIndex, Field::bitOff, Field::bitLen, 0, 1 };
            }
            else
            {
                static_assert(Field::byteLength <= std::numeric_limits<std::size_t>::max() / 8, "Field bit count overflows size_t.");
                return { Field::byteIndex, 0, Field::byteLength * 8, 0, 0 };
            }
        }

        [[nodiscard]] constexpr std::pair<std::size_t, std::size_t> layoutBit(const LayoutField &field, std::size_t index)
        {
            if (field.mode == 2 || field.mode == 3)
            {
                auto bit = field.startBit;
                for (std::size_t i = 0; i < index; ++i)
                    bit = field.mode == 2 ? bit + 1 : (bit % 8 == 0 ? bit + 15 : bit - 1);
                return { bit / 8, bit % 8 };
            }
            const auto bit = field.bitOffset + index;
            return { field.byteIndex + bit / 8, field.mode == 1 ? 7 - bit % 8 : bit % 8 };
        }
    }// namespace detail

    struct LayoutReport
    {
        std::size_t coveredBits{};
        std::size_t gapBits{};
        std::size_t firstOverlap{ FieldRanges::ParseFailure::noField };
        std::size_t secondOverlap{ FieldRanges::ParseFailure::noField };
        [[nodiscard]] constexpr bool hasOverlap() const noexcept
        {
            return firstOverlap != FieldRanges::ParseFailure::noField;
        }
    };

    /// Report bit-level coverage and the first pair of overlapping fields.
    template<FieldConfig... Fields>
    [[nodiscard]] consteval LayoutReport inspectLayout()
    {
        constexpr auto extent = detail::messageExtent<Fields...>();
        static_assert(extent <= std::numeric_limits<std::size_t>::max() / 8, "Message bit count overflows size_t.");
        constexpr std::array<detail::LayoutField, sizeof...(Fields)> fields{ detail::layoutField<Fields>()... };
        LayoutReport report;
        for (std::size_t i = 0; i < fields.size(); ++i)
        {
            for (std::size_t bit = 0; bit < fields[i].bitCount; ++bit)
            {
                bool covered = false;
                for (std::size_t previous = 0; previous < i; ++previous)
                    for (std::size_t other = 0; other < fields[previous].bitCount; ++other)
                        if (detail::layoutBit(fields[i], bit) == detail::layoutBit(fields[previous], other))
                        {
                            covered = true;
                            if (!report.hasOverlap() || (report.secondOverlap == i && previous < report.firstOverlap))
                            {
                                report.firstOverlap = previous;
                                report.secondOverlap = i;
                            }
                        }
                if (!covered)
                    ++report.coveredBits;
            }
        }
        report.gapBits = extent * 8 - report.coveredBits;
        return report;
    }

    /// Encode a tuple of values in field order, returning the first validation failure.
    template<FieldConfig... Fields>
    [[nodiscard]] constexpr auto encodeAll(const std::tuple<std::remove_cv_t<decltype(Fields::type)>...> &values, const Fields &...fields)
      -> std::expected<std::array<std::uint8_t, detail::messageExtent<Fields...>()>, FieldRanges::ParseFailure>
    {
        static_assert(!inspectLayout<Fields...>().hasOverlap(), "Message fields overlap; inspectLayout reports the conflicting field indices.");
        std::array<std::uint8_t, detail::messageExtent<Fields...>()> bytes{};
        const auto configuredFields = std::tie(fields...);
        std::expected<void, FieldRanges::ParseFailure> status{};
        [&]<std::size_t... Indices>(std::index_sequence<Indices...>) {
            (
              [&] {
                  if (!status)
                      return;
                  const auto &field = std::get<Indices>(configuredFields);
                  const auto encoded = [&] {
                      if constexpr (IsScaledFieldConfiguration<std::remove_cvref_t<decltype(field)>>)
                          return encodeScaledChecked(bytes, field, std::get<Indices>(values));
                      else if constexpr (IsBitFieldConfiguration<std::remove_cvref_t<decltype(field)>>)
                          return encodeBitFieldChecked(bytes, field, std::get<Indices>(values));
                      else
                          return encodeFieldChecked(bytes, field, std::get<Indices>(values));
                  }();
                  if (!encoded)
                      status = std::unexpected(detail::fieldFailure(encoded.error(), Indices, field));
              }(),
              ...);
        }(std::index_sequence_for<Fields...>{});
        if (!status)
            return std::unexpected(status.error());
        return bytes;
    }

    /// A declarative, checked whole-message interface.
    template<FieldConfig... Fields>
    struct MessageDefinition
    {
        static_assert(!inspectLayout<Fields...>().hasOverlap(), "Message fields overlap; inspectLayout reports the conflicting field indices.");
        using Values = std::tuple<std::remove_cv_t<decltype(Fields::type)>...>;
        std::tuple<Fields...> fields;

        constexpr explicit MessageDefinition(Fields... configuredFields) : fields{ configuredFields... }
        {}

        [[nodiscard]] static consteval std::size_t sizeBytes() noexcept
        {
            return detail::messageExtent<Fields...>();
        }

        template<typename Message>
        [[nodiscard]] constexpr auto parse(const Message &msg) const
        {
            return std::apply([&msg](const auto &...configuredFields) { return convertAllDetailed(msg, configuredFields...); }, fields);
        }

        template<typename Message>
        [[nodiscard]] constexpr bool validate(const Message &msg) const
        {
            return parse(msg).has_value();
        }

        [[nodiscard]] constexpr auto encode(const Values &values) const
        {
            return std::apply([&values](const auto &...configuredFields) { return encodeAll(values, configuredFields...); }, fields);
        }

        [[nodiscard]] constexpr bool roundTrips(const Values &values) const
        {
            const auto encoded = encode(values);
            if (!encoded)
                return false;
            const auto decoded = parse(*encoded);
            return decoded && *decoded == values;
        }
    };

    template<FieldConfig... Fields>
    [[nodiscard]] constexpr auto makeMessage(Fields... fields)
    {
        return MessageDefinition<Fields...>{ fields... };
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
