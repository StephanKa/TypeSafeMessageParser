#pragma once

#include "Fields.h"

#include <cstdint>
#include <expected>
#include <span>

namespace MessageParser
{
    namespace detail
    {
        template<typename T, T Polynomial, bool Reflected = false>
        consteval auto makeCrcTable()
        {
            std::array<T, 256> table{};
            for (std::size_t i = 0; i < table.size(); ++i)
            {
                T crc = static_cast<T>(i);
                if constexpr (!Reflected && sizeof(T) > 1)
                    crc = static_cast<T>(crc << ((sizeof(T) - 1) * 8));
                for (int bit = 0; bit < 8; ++bit)
                {
                    if constexpr (Reflected)
                        crc = static_cast<T>((crc >> 1) ^ ((crc & 1) ? Polynomial : 0));
                    else
                        crc = static_cast<T>((crc << 1) ^ ((crc & (T{ 1 } << (sizeof(T) * 8 - 1))) ? Polynomial : 0));
                }
                table[i] = crc;
            }
            return table;
        }

        inline constexpr auto crc8Table = makeCrcTable<std::uint8_t, 0x07>();
        inline constexpr auto crc16Table = makeCrcTable<std::uint16_t, 0x1021>();
        inline constexpr auto crc32Table = makeCrcTable<std::uint32_t, 0xEDB88320, true>();
    }// namespace detail

    // ========================================================================
    // CRC / Checksum verification
    // ========================================================================

    /// CRC-8 (polynomial 0x07, init 0x00)
    [[nodiscard]] constexpr std::uint8_t computeCrc8(std::span<const std::uint8_t> data) noexcept
    {
        std::uint8_t crc = 0x00;
        for (const auto byte : data)
        {
            if consteval
            {
                crc ^= byte;
                for (int i = 0; i < 8; ++i)
                {
                    if (crc & 0x80)
                        crc = static_cast<std::uint8_t>((crc << 1) ^ 0x07);
                    else
                        crc = static_cast<std::uint8_t>(crc << 1);
                }
            }
            else
            {
                crc = detail::crc8Table[crc ^ byte];
            }
        }
        return crc;
    }

    /// CRC-16 (CCITT, polynomial 0x1021, init 0xFFFF)
    [[nodiscard]] constexpr std::uint16_t computeCrc16(std::span<const std::uint8_t> data) noexcept
    {
        std::uint16_t crc = 0xFFFF;
        for (const auto byte : data)
        {
            if consteval
            {
                crc ^= static_cast<std::uint16_t>(byte) << 8;
                for (int i = 0; i < 8; ++i)
                {
                    if (crc & 0x8000)
                        crc = static_cast<std::uint16_t>((crc << 1) ^ 0x1021);
                    else
                        crc = static_cast<std::uint16_t>(crc << 1);
                }
            }
            else
            {
                crc = static_cast<std::uint16_t>((crc << 8) ^ detail::crc16Table[(crc >> 8) ^ byte]);
            }
        }
        return crc;
    }

    /// CRC-32 (polynomial 0xEDB88320, reflected)
    [[nodiscard]] constexpr std::uint32_t computeCrc32(std::span<const std::uint8_t> data) noexcept
    {
        std::uint32_t crc = 0xFFFFFFFF;
        for (auto byte : data)
        {
            if consteval
            {
                crc ^= byte;
                for (int i = 0; i < 8; ++i)
                {
                    if (crc & 1)
                        crc = (crc >> 1) ^ 0xEDB88320;
                    else
                        crc >>= 1;
                }
            }
            else
            {
                crc = (crc >> 8) ^ detail::crc32Table[(crc ^ byte) & 0xFF];
            }
        }
        return ~crc;
    }

    /// Verify CRC-8 at a given position in the message
    template<std::size_t payloadStart, std::size_t payloadLen, std::size_t crcIndex, typename T, std::size_t size>
    [[nodiscard]] constexpr std::expected<void, FieldRanges::ParseError> verifyCrc8(const std::array<T, size> &msg)
    {
        static_assert(payloadStart <= size && payloadLen <= size - payloadStart, "CRC-8 payload range exceeds the message bounds.");
        static_assert(crcIndex < size, "CRC-8 index exceeds the message bounds.");
        const auto payload = std::span<const std::uint8_t>(msg.data() + payloadStart, payloadLen);
        auto expected_crc = msg.at(crcIndex);
        if (computeCrc8(payload) == expected_crc)
        {
            return {};
        }
        return std::unexpected(FieldRanges::ParseError::ChecksumMismatch);
    }

    /// Verify CRC-16 at a given position (big-endian CRC bytes)
    template<std::size_t payloadStart, std::size_t payloadLen, std::size_t crcIndex, ByteOrder CrcOrder = ByteOrder::BigEndian, typename T, std::size_t size>
    [[nodiscard]] constexpr std::expected<void, FieldRanges::ParseError> verifyCrc16(const std::array<T, size> &msg)
    {
        static_assert(payloadStart <= size && payloadLen <= size - payloadStart, "CRC-16 payload range exceeds the message bounds.");
        static_assert(crcIndex <= size && size - crcIndex >= 2, "CRC-16 bytes exceed the message bounds.");
        const auto payload = std::span<const std::uint8_t>(msg.data() + payloadStart, payloadLen);
        std::uint16_t stored_crc{};
        if constexpr (CrcOrder == ByteOrder::BigEndian)
        {
            stored_crc = static_cast<std::uint16_t>((msg.at(crcIndex) << 8) | msg.at(crcIndex + 1));
        }
        else
        {
            stored_crc = static_cast<std::uint16_t>(msg.at(crcIndex) | (msg.at(crcIndex + 1) << 8));
        }
        if (computeCrc16(payload) == stored_crc)
            return {};
        return std::unexpected(FieldRanges::ParseError::ChecksumMismatch);
    }

    /// Simple 8-bit checksum (sum of bytes & 0xFF)
    [[nodiscard]] constexpr std::uint8_t computeChecksum8(std::span<const std::uint8_t> data) noexcept
    {
        std::uint8_t sum = 0;
        for (const auto byte : data)
        {
            sum = static_cast<std::uint8_t>(sum + byte);
        }
        return sum;
    }

}// namespace MessageParser
