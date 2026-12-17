#include <MessageParser.h>

#include <cstddef>
#include <cstdint>
#include <span>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size)
{
    using Frame = MessageParser::FrameDefinition<0xA5, 0x5A, 64, true>;
    const auto bytes = std::span<const std::uint8_t>{ data, size };
    static_cast<void>(MessageParser::parseFrameDetailed<Frame>(bytes));
    return 0;
}
