#include <MessageParser.h>
#include <catch2/catch_all.hpp>
#include <limits>
#include <vector>

TEST_CASE("Scaled fields reject physical values that do not round-trip exactly")
{
    using Raw = DbcBitFieldConfiguration<0, 12, std::int16_t, DbcBitOrder::Intel>;
    constexpr ScaledFieldConfiguration<Raw> temperature{ Raw{}, 0.5, -40.0, "C" };
    constexpr auto message = MessageParser::makeMessage(temperature);
    constexpr auto encoded = message.encode({ 10.0 });
    STATIC_REQUIRE(encoded.has_value());
    STATIC_REQUIRE(*encoded == std::array<std::uint8_t, 2>{ 100, 0 });
    STATIC_REQUIRE(message.roundTrips({ 10.0 }));
    STATIC_REQUIRE(message.roundTrips({ -45.0 }));
    STATIC_REQUIRE(message.encode({ 10.25 }).error().code == FieldRanges::ParseError::CustomValidationFailed);
    STATIC_REQUIRE(message.encode({ 10000.0 }).error().code == FieldRanges::ParseError::AboveRange);
    constexpr ScaledFieldConfiguration<Raw> invalid{ Raw{}, 0.0, 0.0, {} };
    constexpr std::array<std::uint8_t, 2> bytes{};
    STATIC_REQUIRE(MessageParser::convertScaled(bytes, invalid).error() == FieldRanges::ParseError::CustomValidationFailed);
    REQUIRE(message.encode({ std::numeric_limits<double>::infinity() }).error().code == FieldRanges::ParseError::CustomValidationFailed);
}

TEST_CASE("Streaming parser recovers a valid frame inside a malformed candidate")
{
    using Frame = MessageParser::FrameDefinition<0xAA, 0x55, 4, true>;
    constexpr auto nested = MessageParser::buildFrame<Frame>(std::array<std::uint8_t, 1>{ 7 });
    const std::array<std::uint8_t, 8> bytes{ 0xAA, 4, nested[0], nested[1], nested[2], nested[3], nested[4], 0 };
    MessageParser::FrameStreamParser<Frame> parser;
    std::vector<std::uint8_t> received;
    auto callback = [&received](std::span<const std::uint8_t> payload) { received.assign(payload.begin(), payload.end()); };
    const auto result = parser.consume(bytes, callback);
    REQUIRE(result.invalidFrames == 1);
    REQUIRE(result.frames == 1);
    REQUIRE(result.lastFailure->code == FieldRanges::ParseError::ValueNotExist);
    REQUIRE(received == std::vector<std::uint8_t>{ 7 });
    REQUIRE(parser.pendingSize() == 0);
}

TEST_CASE("Scaling checks decimal representability and wide integer limits")
{
    using Raw = FieldConfiguration<0, std::uint64_t>;
    constexpr ScaledFieldConfiguration<Raw> scaled{ Raw{}, 0.1, 0.0, {} };
    constexpr auto message = MessageParser::makeMessage(scaled);
    constexpr std::array<std::uint8_t, 8> raw{ 0, 0, 0, 0, 0, 0, 0, 3 };
    constexpr auto decoded = message.parse(raw);
    STATIC_REQUIRE(decoded.has_value());
    STATIC_REQUIRE(message.roundTrips({ std::get<0>(*decoded) }));
    STATIC_REQUIRE(message.encode({ 0.3 }).error().code == FieldRanges::ParseError::CustomValidationFailed);
    REQUIRE_FALSE(message.encode({ std::numeric_limits<double>::max() }).has_value());
}
