#pragma once

#include "Crc.h"

#include <array>
#include <cstdint>
#include <expected>
#include <limits>
#include <span>

namespace MessageParser
{
    // ========================================================================
    // Message framing
    // ========================================================================

    /// A framed message definition: header marker, length field, payload, optional CRC, trailer
    template<std::uint8_t HeaderByte, std::uint8_t TrailerByte, std::size_t MaxPayloadSize, bool HasCrc8 = false>
    struct FrameDefinition
    {
        static_assert(MaxPayloadSize <= std::numeric_limits<std::uint8_t>::max(), "Frame payload size must fit in the one-byte length field.");

        static constexpr std::uint8_t header{ HeaderByte };
        static constexpr std::uint8_t trailer{ TrailerByte };
        static constexpr std::size_t maxPayload{ MaxPayloadSize };
        static constexpr bool hasCrc{ HasCrc8 };
        // Frame layout: [header(1)] [length(1)] [payload(N)] [crc8(0 or 1)] [trailer(1)]
        static constexpr std::size_t overhead{ 2 + (hasCrc ? 1 : 0) + 1 };
        static constexpr std::size_t maxFrameSize{ overhead + maxPayload };
    };

    /// Validate a frame and report the byte offset associated with a framing failure.
    template<typename Frame>
    [[nodiscard]] constexpr std::expected<std::span<const std::uint8_t>, FieldRanges::ParseFailure> parseFrameDetailed(std::span<const std::uint8_t> data) noexcept
    {
        if (data.size() < Frame::overhead)
        {
            return std::unexpected(FieldRanges::ParseFailure{ FieldRanges::ParseError::InvalidSize, FieldRanges::ParseFailure::noField, {}, data.size() });
        }

        if (data[0] != Frame::header)
        {
            return std::unexpected(FieldRanges::ParseFailure{ FieldRanges::ParseError::ValueNotExist, FieldRanges::ParseFailure::noField, {}, 0 });
        }

        const std::size_t payloadLen = data[1];
        if (payloadLen > Frame::maxPayload)
        {
            return std::unexpected(FieldRanges::ParseFailure{ FieldRanges::ParseError::InvalidSize, FieldRanges::ParseFailure::noField, {}, 1 });
        }
        const std::size_t expectedSize = Frame::overhead + payloadLen;

        if (data.size() < expectedSize)
        {
            return std::unexpected(FieldRanges::ParseFailure{ FieldRanges::ParseError::InvalidSize, FieldRanges::ParseFailure::noField, {}, data.size() });
        }

        if (data[expectedSize - 1] != Frame::trailer)
        {
            return std::unexpected(FieldRanges::ParseFailure{ FieldRanges::ParseError::ValueNotExist, FieldRanges::ParseFailure::noField, {}, expectedSize - 1 });
        }

        auto payload = data.subspan(2, payloadLen);

        if constexpr (Frame::hasCrc)
        {
            auto storedCrc = data[2 + payloadLen];
            if (computeCrc8(payload) != storedCrc)
            {
                return std::unexpected(FieldRanges::ParseFailure{ FieldRanges::ParseError::ChecksumMismatch, FieldRanges::ParseFailure::noField, {}, 2 + payloadLen });
            }
        }

        return payload;
    }

    /// Backward-compatible frame validation returning the original error enum.
    template<typename Frame>
    [[nodiscard]] constexpr std::expected<std::span<const std::uint8_t>, FieldRanges::ParseError> parseFrame(std::span<const std::uint8_t> data) noexcept
    {
        const auto result = parseFrameDetailed<Frame>(data);
        if (!result)
        {
            return std::unexpected(result.error().code);
        }
        return *result;
    }

    /// Build a framed message from payload bytes
    template<typename Frame, std::size_t PayloadSize>
    [[nodiscard]] constexpr auto buildFrame(const std::array<std::uint8_t, PayloadSize> &payload) noexcept
    {
        static_assert(PayloadSize <= Frame::maxPayload, "Payload exceeds the maximum size for this frame.");
        static_assert(PayloadSize <= std::numeric_limits<std::uint8_t>::max(), "Payload size must fit in the one-byte frame length field.");
        constexpr std::size_t frameSize = Frame::overhead + PayloadSize;
        std::array<std::uint8_t, frameSize> frame{};
        frame[0] = Frame::header;
        frame[1] = static_cast<std::uint8_t>(PayloadSize);
        for (std::size_t i = 0; i < PayloadSize; ++i)
        {
            frame[2 + i] = payload[i];
        }
        if constexpr (Frame::hasCrc)
        {
            auto payloadSpan = std::span<const std::uint8_t>(frame.data() + 2, PayloadSize);
            frame[2 + PayloadSize] = computeCrc8(payloadSpan);
            frame[frameSize - 1] = Frame::trailer;
        }
        else
        {
            frame[frameSize - 1] = Frame::trailer;
        }
        return frame;
    }

}// namespace MessageParser
