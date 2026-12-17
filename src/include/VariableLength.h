#pragma once

#include "Ranges.h"

#include <cstdint>
#include <expected>
#include <span>

namespace MessageParser
{
    struct LengthPrefixedView
    {
        std::span<const std::uint8_t> value;
        std::span<const std::uint8_t> remainder;
    };

    /// Parse a one-byte length followed by that many bytes.
    [[nodiscard]] constexpr std::expected<LengthPrefixedView, FieldRanges::ParseFailure> parseLengthPrefixed(std::span<const std::uint8_t> data) noexcept
    {
        if (data.empty())
            return std::unexpected(FieldRanges::ParseFailure{ .code = FieldRanges::ParseError::InvalidSize, .byteOffset = 0 });
        const std::size_t length = data[0];
        if (length > data.size() - 1)
            return std::unexpected(FieldRanges::ParseFailure{ .code = FieldRanges::ParseError::InvalidSize, .byteOffset = data.size() });
        return LengthPrefixedView{ data.subspan(1, length), data.subspan(1 + length) };
    }

    struct TlvView
    {
        std::uint8_t tag;
        std::span<const std::uint8_t> value;
        std::span<const std::uint8_t> remainder;
    };

    /// Parse a one-byte tag, one-byte length, and value.
    [[nodiscard]] constexpr std::expected<TlvView, FieldRanges::ParseFailure> parseTlv(std::span<const std::uint8_t> data) noexcept
    {
        if (data.empty())
            return std::unexpected(FieldRanges::ParseFailure{ .code = FieldRanges::ParseError::InvalidSize, .byteOffset = 0 });
        const auto value = parseLengthPrefixed(data.subspan(1));
        if (!value)
        {
            auto failure = value.error();
            ++failure.byteOffset;
            return std::unexpected(failure);
        }
        return TlvView{ data[0], value->value, value->remainder };
    }
}// namespace MessageParser
