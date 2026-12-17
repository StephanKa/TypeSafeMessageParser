#include <MessageParser.h>

#include <cstddef>
#include <cstdint>
#include <span>

namespace
{
    constexpr auto messageId = FieldConfiguration<0, std::uint16_t>{};
    constexpr auto value = FieldConfiguration<2, std::uint32_t>{};
    constexpr auto checksum = NamedFieldConfiguration<6, std::uint8_t>{ .name = "checksum" };
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size)
{
    const auto bytes = std::span<const std::uint8_t>{ data, size };
    static_cast<void>(MessageParser::convertAllDetailed(bytes, messageId, value, checksum));
    return 0;
}
