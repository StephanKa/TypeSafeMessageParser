#pragma once

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <ostream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace FieldRanges
{
    enum class ParseError : std::uint8_t
    {
        ValueNotExist,
        BelowRange,
        AboveRange,
        InvalidSize,
        ChecksumMismatch,
        CustomValidationFailed
    };

    /// Returns a human-readable string for a ParseError value.
    [[nodiscard]] constexpr std::string_view to_string(ParseError error) noexcept
    {
        switch (error)
        {
        case ParseError::ValueNotExist:
            return "ValueNotExist";
        case ParseError::BelowRange:
            return "BelowRange";
        case ParseError::AboveRange:
            return "AboveRange";
        case ParseError::InvalidSize:
            return "InvalidSize";
        case ParseError::ChecksumMismatch:
            return "ChecksumMismatch";
        case ParseError::CustomValidationFailed:
            return "CustomValidationFailed";
        }
        return "Unknown";
    }

    /// Adds the field or byte location associated with a parse error.
    struct ParseFailure
    {
        static constexpr std::size_t noField = std::numeric_limits<std::size_t>::max();

        ParseError code{};
        std::size_t fieldIndex{ noField };
        std::string_view fieldName{};
        std::size_t byteOffset{ noField };

        constexpr bool operator==(const ParseFailure &) const noexcept = default;
    };

    /// Stream insertion for ParseError (placed in FieldRanges for ADL).
    inline std::ostream &operator<<(std::ostream &os, ParseError error)
    {
        return os << to_string(error);
    }

    inline std::ostream &operator<<(std::ostream &os, ParseFailure failure)
    {
        os << to_string(failure.code);
        if (failure.fieldIndex != ParseFailure::noField)
        {
            os << " at field " << failure.fieldIndex;
            if (!failure.fieldName.empty())
            {
                os << " (" << failure.fieldName << ')';
            }
        }
        if (failure.byteOffset != ParseFailure::noField)
        {
            os << " at byte " << failure.byteOffset;
        }
        return os;
    }

    // range definition for defining value with minimum and maximum values
    template<typename T>
    struct MinMaxRange
    {
        T min{};
        T max{};
    };

    // range definition where allowed entries can be specified
    template<typename... Entries>
    struct SpecificRange
    {
        constexpr explicit SpecificRange(Entries &&...entries) : possibleValues{ std::forward<Entries>(entries)... }
        {}

        using type = std::common_type_t<Entries...>;
        std::array<type, sizeof...(Entries)> possibleValues;
    };

    /// Predicate callable with a field value and returning a boolean result.
    template<typename Pred, typename T>
    concept Validator = std::predicate<const Pred &, T>;

    /// Custom validator predicate range - accepts a constexpr-callable predicate
    template<typename T, typename Pred>
        requires Validator<Pred, T>
    struct CustomRange
    {
        Pred predicate;
    };

    // concepts to determine the Range type
    template<typename Type>
    concept IsSpecificRange = requires(Type val) { val.possibleValues; };

    template<typename Type>
    concept IsMinMaxRange = requires(Type val) {
        val.min;
        val.max;
    };

    template<typename Type>
    concept IsCustomRange = requires(Type val) { val.predicate; };

    static_assert(!IsSpecificRange<MinMaxRange<int>>, "MinMaxRange must not satisfy IsSpecificRange");
    static_assert(!IsMinMaxRange<SpecificRange<int>>, "SpecificRange must not satisfy IsMinMaxRange");
}// namespace FieldRanges

template<>
struct std::formatter<FieldRanges::ParseError> : std::formatter<std::string_view>
{
    auto format(const FieldRanges::ParseError error, std::format_context &ctx) const
    {
        return std::formatter<std::string_view>::format(FieldRanges::to_string(error), ctx);
    }
};

template<>
struct std::formatter<FieldRanges::ParseFailure> : std::formatter<std::string_view>
{
    auto format(const FieldRanges::ParseFailure failure, std::format_context &ctx) const
    {
        std::string message{ FieldRanges::to_string(failure.code) };
        if (failure.fieldIndex != FieldRanges::ParseFailure::noField)
        {
            message += std::format(" at field {}", failure.fieldIndex);
            if (!failure.fieldName.empty())
            {
                message += std::format(" ({})", failure.fieldName);
            }
        }
        if (failure.byteOffset != FieldRanges::ParseFailure::noField)
        {
            message += std::format(" at byte {}", failure.byteOffset);
        }
        return std::formatter<std::string_view>::format(message, ctx);
    }
};
