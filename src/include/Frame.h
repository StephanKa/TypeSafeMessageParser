#pragma once

#include "Crc.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <optional>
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

    /// Fixed-capacity storage with an explicitly checked runtime size.
    template<typename T, std::size_t Capacity>
    class StaticVector
    {
      public:
        [[nodiscard]] constexpr std::size_t size() const noexcept
        {
            return size_;
        }
        [[nodiscard]] static constexpr std::size_t capacity() noexcept
        {
            return Capacity;
        }
        [[nodiscard]] constexpr bool empty() const noexcept
        {
            return size_ == 0;
        }
        [[nodiscard]] constexpr std::span<T> span() noexcept
        {
            return { storage_.data(), size_ };
        }
        [[nodiscard]] constexpr std::span<const T> span() const noexcept
        {
            return { storage_.data(), size_ };
        }

        constexpr void clear() noexcept
        {
            size_ = 0;
        }

        [[nodiscard]] constexpr std::expected<void, FieldRanges::ParseError> push_back(const T &value)
        {
            if (size_ == Capacity)
                return std::unexpected(FieldRanges::ParseError::InvalidSize);
            storage_[size_] = value;
            ++size_;
            return {};
        }

        [[nodiscard]] constexpr std::expected<void, FieldRanges::ParseError> resize(std::size_t size)
        {
            if (size > Capacity)
                return std::unexpected(FieldRanges::ParseError::InvalidSize);
            for (std::size_t i = size_; i < size; ++i)
                storage_[i] = T{};
            size_ = size;
            return {};
        }

      private:
        std::array<T, Capacity> storage_{};
        std::size_t size_{};
    };

    /// Validate a frame and report the byte offset associated with a framing failure.
    template<typename Frame>
    [[nodiscard]] constexpr std::expected<std::span<const std::uint8_t>, FieldRanges::ParseFailure> parseFrameDetailed(std::span<const std::uint8_t> data) noexcept
    {
        if (data.size() < Frame::overhead)
        {
            return std::unexpected(FieldRanges::ParseFailure{ .code = FieldRanges::ParseError::InvalidSize, .byteOffset = data.size() });
        }

        if (data[0] != Frame::header)
        {
            return std::unexpected(FieldRanges::ParseFailure{ .code = FieldRanges::ParseError::ValueNotExist, .byteOffset = 0 });
        }

        const std::size_t payloadLen = data[1];
        if (payloadLen > Frame::maxPayload)
        {
            return std::unexpected(FieldRanges::ParseFailure{ .code = FieldRanges::ParseError::InvalidSize, .byteOffset = 1 });
        }
        const std::size_t expectedSize = Frame::overhead + payloadLen;

        if (data.size() < expectedSize)
        {
            return std::unexpected(FieldRanges::ParseFailure{ .code = FieldRanges::ParseError::InvalidSize, .byteOffset = data.size() });
        }

        if (data[expectedSize - 1] != Frame::trailer)
        {
            return std::unexpected(FieldRanges::ParseFailure{ .code = FieldRanges::ParseError::ValueNotExist, .byteOffset = expectedSize - 1 });
        }

        auto payload = data.subspan(2, payloadLen);

        if constexpr (Frame::hasCrc)
        {
            auto storedCrc = data[2 + payloadLen];
            if (computeCrc8(payload) != storedCrc)
            {
                return std::unexpected(FieldRanges::ParseFailure{ .code = FieldRanges::ParseError::ChecksumMismatch, .byteOffset = 2 + payloadLen });
            }
        }

        return payload;
    }

    /// Backward-compatible frame validation returning the original error enum.
    template<typename Frame>
    [[nodiscard]] constexpr std::expected<std::span<const std::uint8_t>, FieldRanges::ParseError> parseFrame(std::span<const std::uint8_t> data) noexcept
    {
        return parseFrameDetailed<Frame>(data).transform_error([](const auto &failure) { return failure.code; });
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
        std::ranges::copy(payload, frame.begin() + 2);
        if constexpr (Frame::hasCrc)
        {
            auto payloadSpan = std::span<const std::uint8_t>(frame.data() + 2, PayloadSize);
            frame[2 + PayloadSize] = computeCrc8(payloadSpan);
        }
        frame[frameSize - 1] = Frame::trailer;
        return frame;
    }

    /// Build a frame from a runtime-sized payload without allocating.
    template<typename Frame>
    [[nodiscard]] constexpr std::expected<StaticVector<std::uint8_t, Frame::maxFrameSize>, FieldRanges::ParseError> buildFrame(std::span<const std::uint8_t> payload) noexcept
    {
        if (payload.size() > Frame::maxPayload)
            return std::unexpected(FieldRanges::ParseError::InvalidSize);

        StaticVector<std::uint8_t, Frame::maxFrameSize> frame;
        if (auto result = frame.resize(Frame::overhead + payload.size()); !result)
            return std::unexpected(result.error());
        auto bytes = frame.span();
        bytes[0] = Frame::header;
        bytes[1] = static_cast<std::uint8_t>(payload.size());
        std::ranges::copy(payload, bytes.begin() + 2);
        if constexpr (Frame::hasCrc)
            bytes[2 + payload.size()] = computeCrc8(payload);
        bytes.back() = Frame::trailer;
        return frame;
    }

    struct StreamResult
    {
        std::size_t frames{};
        std::size_t discardedBytes{};
        std::size_t invalidFrames{};
        std::optional<FieldRanges::ParseFailure> lastFailure{};
    };

    /// Incrementally parse frames; callback payloads are valid only during the call.
    template<typename Frame>
    class FrameStreamParser
    {
      public:
        [[nodiscard]] constexpr std::size_t pendingSize() const noexcept
        {
            return size_;
        }
        constexpr void reset() noexcept
        {
            size_ = 0;
        }

        template<typename Callback>
            requires std::invocable<Callback &, std::span<const std::uint8_t>>
        [[nodiscard]] constexpr StreamResult consume(std::span<const std::uint8_t> input, Callback &&callback)
        {
            StreamResult result;
            for (auto byte : input)
            {
                buffer_[size_++] = byte;
                while (size_ != 0)
                {
                    if (buffer_[0] != Frame::header)
                    {
                        discard(1);
                        ++result.discardedBytes;
                        continue;
                    }
                    if (size_ < 2)
                        break;
                    if (buffer_[1] > Frame::maxPayload)
                    {
                        result.lastFailure = FieldRanges::ParseFailure{ .code = FieldRanges::ParseError::InvalidSize, .byteOffset = 1 };
                        ++result.invalidFrames;
                        discard(1);
                        ++result.discardedBytes;
                        continue;
                    }
                    const auto frameSize = Frame::overhead + buffer_[1];
                    if (size_ < frameSize)
                        break;
                    auto parsed = parseFrameDetailed<Frame>(std::span<const std::uint8_t>{ buffer_.data(), frameSize });
                    if (!parsed)
                    {
                        result.lastFailure = parsed.error();
                        ++result.invalidFrames;
                        discard(1);
                        ++result.discardedBytes;
                        continue;
                    }
                    std::invoke(callback, *parsed);
                    ++result.frames;
                    discard(frameSize);
                }
            }
            return result;
        }

      private:
        constexpr void discard(std::size_t count) noexcept
        {
            for (std::size_t i = count; i < size_; ++i)
                buffer_[i - count] = buffer_[i];
            size_ -= count;
        }

        std::array<std::uint8_t, Frame::maxFrameSize> buffer_{};
        std::size_t size_{};
    };

}// namespace MessageParser
