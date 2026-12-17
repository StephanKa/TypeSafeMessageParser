#include <MessageParser.h>

#include <array>
#include <cstdint>

constexpr auto valueField = FieldConfiguration<0, std::uint16_t>{};
constexpr std::array<std::uint8_t, 2> message = { 0x12, 0x34 };
constexpr auto parsed = MessageParser::convertByteType(message, valueField);
static_assert(parsed.has_value());
static_assert(*parsed == 0x1234);

constexpr auto namedField = NamedFieldConfiguration<1, std::uint8_t, FieldRanges::MinMaxRange{ .min = std::uint8_t{ 10 }, .max = std::uint8_t{ 20 } }>{ .name = "value" };
constexpr auto invalidMessage = std::array<std::uint8_t, 2>{ 0x12, 0x01 };
constexpr auto detailed = MessageParser::convertAllDetailed(invalidMessage, valueField, namedField);
static_assert(!detailed.has_value());
static_assert(detailed.error().fieldIndex == 1);
static_assert(detailed.error().fieldName == "value");

constexpr auto validation = MessageParser::validateMessageDetailed(invalidMessage, valueField, namedField);
static_assert(!validation.has_value());
static_assert(validation.error().fieldIndex == 1);

constexpr auto shortSpan = std::span<const std::uint8_t>{ message.data(), 1 };
constexpr auto shortResult = MessageParser::convertAllDetailed(shortSpan, valueField);
static_assert(!shortResult.has_value());
static_assert(shortResult.error().code == FieldRanges::ParseError::InvalidSize);

constexpr auto frame = std::array<std::uint8_t, 4>{ 0xAA, 0x01, 0x42, 0x55 };
constexpr auto frameResult = MessageParser::parseFrameDetailed<MessageParser::FrameDefinition<0xAA, 0x55, 8>>(frame);
static_assert(frameResult.has_value());
constexpr auto invalidFrame = std::array<std::uint8_t, 4>{ 0xAA, 0x01, 0x42, 0x00 };
constexpr auto frameFailure = MessageParser::parseFrameDetailed<MessageParser::FrameDefinition<0xAA, 0x55, 8>>(invalidFrame);
static_assert(!frameFailure.has_value());
static_assert(frameFailure.error().byteOffset == 3);

int main()
{
    if (!MessageParser::validateMessage(message, valueField))
    {
        return 1;
    }
    if (std::format("{}", detailed.error()) != "BelowRange at field 1 (value)")
    {
        return 2;
    }
    return 0;
}
