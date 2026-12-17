#include <MessageParser.h>
#include <catch2/catch_all.hpp>

TEST_CASE("Length-prefixed and TLV views validate boundaries and preserve the remainder")
{
    static constexpr std::array<std::uint8_t, 7> data{ 0xA1, 2, 0x10, 0x20, 0xA2, 0, 0xFF };
    constexpr auto first = MessageParser::parseTlv(data);
    STATIC_REQUIRE(first.has_value());
    STATIC_REQUIRE(first->tag == 0xA1);
    STATIC_REQUIRE(first->value.size() == 2);
    STATIC_REQUIRE(first->value[1] == 0x20);
    constexpr auto second = MessageParser::parseTlv(first->remainder);
    STATIC_REQUIRE(second.has_value());
    STATIC_REQUIRE(second->tag == 0xA2);
    STATIC_REQUIRE(second->value.empty());
    STATIC_REQUIRE(second->remainder.size() == 1);
    STATIC_REQUIRE(MessageParser::parseTlv(second->remainder).error().byteOffset == 1);
    constexpr std::array<std::uint8_t, 2> truncated{ 3, 0x42 };
    STATIC_REQUIRE(MessageParser::parseLengthPrefixed(truncated).error().byteOffset == 2);
    STATIC_REQUIRE(MessageParser::parseTlv(std::span<const std::uint8_t>{}).error().byteOffset == 0);
}
