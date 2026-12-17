#pragma once

#include "Fields.h"

#include <concepts>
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
            std::size_t i = 0;
            for (auto &entry : table)
            {
                T crc = static_cast<T>(i++);
                if constexpr (!Reflected && sizeof(T) > 1)
                    crc = static_cast<T>(crc << ((sizeof(T) - 1) * 8));
                for (int bit = 0; bit < 8; ++bit)
                {
                    if constexpr (Reflected)
                        crc = static_cast<T>((crc >> 1) ^ ((crc & 1) ? Polynomial : 0));
                    else
                        crc = static_cast<T>((crc << 1) ^ ((crc & (T{ 1 } << (sizeof(T) * 8 - 1))) ? Polynomial : 0));
                }
                entry = crc;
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

    /// CRC parameters use the normal (unreflected) polynomial representation.
    template<std::unsigned_integral T, T Polynomial, T Initial, bool ReflectInput, bool ReflectOutput, T FinalXor>
    struct CrcParameters
    {
        using value_type = T;
        static constexpr T polynomial = Polynomial;
        static constexpr T initial = Initial;
        static constexpr bool reflectInput = ReflectInput;
        static constexpr bool reflectOutput = ReflectOutput;
        static constexpr T finalXor = FinalXor;
    };

    using Crc16Ccitt = CrcParameters<std::uint16_t, 0x1021, 0xFFFF, false, false, 0x0000>;
    using Crc16Modbus = CrcParameters<std::uint16_t, 0x8005, 0xFFFF, true, true, 0x0000>;
    using Crc16X25 = CrcParameters<std::uint16_t, 0x1021, 0xFFFF, true, true, 0xFFFF>;
    using Crc32C = CrcParameters<std::uint32_t, 0x1EDC6F41, 0xFFFFFFFF, true, true, 0xFFFFFFFF>;

    template<typename Parameters>
    [[nodiscard]] constexpr typename Parameters::value_type computeCrc(std::span<const std::uint8_t> data) noexcept
    {
        using T = typename Parameters::value_type;
        constexpr auto width = std::numeric_limits<T>::digits;
        static_assert(width >= 8, "CRC width must be at least eight bits.");
        const auto reflect = [](T value, int bits) {
            T result{};
            for (int i = 0; i < bits; ++i)
            {
                result = static_cast<T>((result << 1) | (value & 1));
                value = static_cast<T>(value >> 1);
            }
            return result;
        };
        T crc = Parameters::initial;
        for (auto byte : data)
        {
            if constexpr (Parameters::reflectInput)
                byte = static_cast<std::uint8_t>(reflect(static_cast<T>(byte), 8));
            crc = static_cast<T>(crc ^ static_cast<T>(static_cast<T>(byte) << (width - 8)));
            for (int i = 0; i < 8; ++i)
            {
                const bool high = (crc & (T{ 1 } << (width - 1))) != 0;
                crc = static_cast<T>(crc << 1);
                if (high)
                    crc = static_cast<T>(crc ^ Parameters::polynomial);
            }
        }
        if constexpr (Parameters::reflectOutput)
            crc = reflect(crc, width);
        return static_cast<T>(crc ^ Parameters::finalXor);
    }

    [[nodiscard]] constexpr std::uint16_t computeFletcher16(std::span<const std::uint8_t> data) noexcept
    {
        std::uint16_t sum1{};
        std::uint16_t sum2{};
        for (auto byte : data)
        {
            sum1 = static_cast<std::uint16_t>((sum1 + byte) % 255);
            sum2 = static_cast<std::uint16_t>((sum2 + sum1) % 255);
        }
        return static_cast<std::uint16_t>((sum2 << 8) | sum1);
    }

    [[nodiscard]] constexpr std::uint8_t computeXorChecksum(std::span<const std::uint8_t> data) noexcept
    {
        std::uint8_t result{};
        for (auto byte : data)
            result ^= byte;
        return result;
    }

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
