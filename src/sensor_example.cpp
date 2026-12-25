#include "sensor_registers.h"
#include <array>
#include <cstdint>
#include <expected>
#include <iostream>
#include <span>
#include <string_view>
#include <utility>

namespace
{
    namespace Adc = SensorRegisters::Ads114s08b;
    namespace Temp = SensorRegisters::Tmp117;
    using Bytes2 = std::array<std::uint8_t, 2>;
    using Bytes3 = std::array<std::uint8_t, 3>;
    using Error = std::string_view;

    // Transaction stubs, not device emulators: register side effects are not modelled.
    struct SimulatedSpi
    {
        std::array<std::uint8_t, 18> registers{ 0x04, 0x80, 0x01, 0x00, 0x14, 0x10, 0x00, 0xFF, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00 };
        static constexpr std::array<std::uint8_t, 18> writable{ 0x00, 0x80, 0xFF, 0x1F, 0x6F, 0x7F, 0x0F, 0xFF, 0x7F, 0xFC, 0x00, 0xFF, 0xFF, 0x00, 0xFF, 0xFF, 0xFF, 0x0F };

        constexpr std::expected<Bytes3, Error> transfer(const Bytes3 &tx)
        {
            if (tx == Bytes3{ Adc::readData, 0, 0 })
                return Bytes3{ 0, 0x20, 0x00 };
            const auto address = static_cast<std::uint8_t>(tx[0] & 0x1F);
            if (address >= registers.size() || tx[1] != 0)
                return std::unexpected("invalid ADC register address or count");
            if ((tx[0] & 0xE0) == Adc::readRegister && tx[2] == 0)
                return Bytes3{ 0, 0, registers[address] };
            if ((tx[0] & 0xE0) == Adc::writeRegister)
            {
                if (writable[address] == 0)
                    return std::unexpected("ADC register is read-only");
                if (((tx[2] ^ registers[address]) & static_cast<std::uint8_t>(~writable[address])) != 0)
                    return std::unexpected("ADC write changes read-only or reserved bits");
                registers[address] = tx[2];
                return Bytes3{};
            }
            return std::unexpected("unsupported ADC transaction");
        }
    };

    struct SimulatedI2c
    {
        // EEPROM defaults are device-specific; zero here is only a simulated value.
        std::array<std::uint16_t, 16> registers{ 0x0C80, 0x0220, 0x6000, 0x8000, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x0117 };

        static constexpr bool valid(std::uint8_t device, std::uint8_t reg)
        {
            return device == Temp::address && (reg <= 0x08 || reg == 0x0F);
        }
        constexpr std::expected<Bytes2, Error> writeRead(std::uint8_t device, const std::array<std::uint8_t, 1> &write) const
        {
            if (!valid(device, write[0]))
                return std::unexpected("invalid TMP117 address or register");
            const auto raw = registers[write[0]];
            return Bytes2{ static_cast<std::uint8_t>(raw >> 8), static_cast<std::uint8_t>(raw) };
        }
        constexpr std::expected<void, Error> write(std::uint8_t device, const Bytes3 &bytes)
        {
            const auto reg = bytes[0];
            if (!valid(device, reg))
                return std::unexpected("invalid TMP117 address or register");
            if (reg == 0 || reg == 0x0F)
                return std::unexpected("TMP117 register is read-only");
            const auto value = static_cast<std::uint16_t>((static_cast<std::uint16_t>(bytes[1]) << 8) | bytes[2]);
            const auto writable = static_cast<std::uint16_t>(reg == 1 ? 0x0FFE : reg == 4 ? 0x8000 : 0xFFFF);
            if (((value ^ registers[reg]) & static_cast<std::uint16_t>(~writable)) != 0)
                return std::unexpected("TMP117 write changes read-only or reserved bits");
            registers[reg] = value;
            return {};
        }
    };

    constexpr auto readAdcRegister(SimulatedSpi &spi, Adc::Register reg)
    {
        return spi.transfer({ static_cast<std::uint8_t>(Adc::readRegister | std::to_underlying(reg)), 0, 0 });
    }
    constexpr auto writeAdcRegister(SimulatedSpi &spi, Adc::Register reg, std::uint8_t value)
    {
        return spi.transfer({ static_cast<std::uint8_t>(Adc::writeRegister | std::to_underlying(reg)), 0, value });
    }
    constexpr auto readTempRegister(const SimulatedI2c &i2c, Temp::Register reg)
    {
        return i2c.writeRead(Temp::address, { std::to_underlying(reg) });
    }
    constexpr auto writeTempRegister(SimulatedI2c &i2c, Temp::Register reg, const Bytes2 &value)
    {
        return i2c.write(Temp::address, { std::to_underlying(reg), value[0], value[1] });
    }

    template<typename Field, typename Value, std::size_t Size>
    constexpr bool verifyField(Field field, Value value, const std::array<std::uint8_t, Size> &expected)
    {
        std::array<std::uint8_t, Size> bytes{};
        if (!MessageParser::encodeBitFieldChecked(bytes, field, value) || bytes != expected)
            return false;
        const auto decoded = MessageParser::convertBitField(bytes, field);
        return decoded && *decoded == value;
    }

    constexpr bool verifyExamples()
    {
        SimulatedSpi spi;
        SimulatedI2c i2c;
        const auto adc = spi.transfer({ Adc::readData, 0, 0 });
        const auto temp = readTempRegister(i2c, Temp::Register::Temperature);
        const Bytes2 negative{ 0xF3, 0x80 };
        const Bytes2 minimum{ 0x80, 0x00 };
        const std::array<std::uint8_t, 1> shortData{ 0x0C };
        const auto truncated = MessageParser::convertByteType(std::span<const std::uint8_t>{ shortData }, Temp::temperature);
        const auto neg = MessageParser::convertByteType(negative, Temp::temperature);
        const auto min = MessageParser::convertByteType(minimum, Adc::conversion);
        if (!adc || !temp || !neg || *neg != -3200 || !min || *min != -32768 || truncated || truncated.error() != FieldRanges::ParseError::InvalidSize)
            return false;
        const auto adcValue = MessageParser::convertByteType(std::span<const std::uint8_t>{ *adc }.subspan(1), Adc::conversion);
        const auto tempValue = MessageParser::convertByteType(*temp, Temp::temperature);
        if (!adcValue || *adcValue != 8192 || !tempValue || *tempValue != 3200)
            return false;

        Bytes2 config{ 0x02, 0x20 };
        if (!MessageParser::encodeBitFieldChecked(config, Temp::Configuration::averaging, Temp::Averaging::Samples32) || config != Bytes2{ 0x02, 0x40 }
            || !writeTempRegister(i2c, Temp::Register::Configuration, config))
            return false;
        const auto configRead = readTempRegister(i2c, Temp::Register::Configuration);
        if (!configRead || *configRead != config)
            return false;
        std::array<std::uint8_t, 1> mux{ 0x01 };
        if (!MessageParser::encodeBitFieldChecked(mux, Adc::InputMux::positive, Adc::Input::Ain2)
            || !MessageParser::encodeBitFieldChecked(mux, Adc::InputMux::negative, Adc::Input::Ain3) || mux[0] != 0x23 || !writeAdcRegister(spi, Adc::Register::InputMux, mux[0]))
            return false;
        const auto muxRead = readAdcRegister(spi, Adc::Register::InputMux);
        if (!muxRead || (*muxRead)[2] != 0x23)
            return false;
        const auto parsedAverage = MessageParser::convertBitField(*configRead, Temp::Configuration::averaging);
        const auto parsedCycle = MessageParser::convertBitField(*configRead, Temp::Configuration::conversionCycle);
        if (!parsedAverage || *parsedAverage != Temp::Averaging::Samples32 || !parsedCycle || *parsedCycle != Temp::ConversionCycle::S1)
            return false;
        for (std::uint8_t address = 0; address < 18; ++address)
            if (!readAdcRegister(spi, static_cast<Adc::Register>(address)))
                return false;
        for (std::uint8_t address = 0; address <= 8; ++address)
            if (!readTempRegister(i2c, static_cast<Temp::Register>(address)))
                return false;
        if (!readTempRegister(i2c, Temp::Register::DeviceId))
            return false;
        const std::array<std::uint8_t, 1> invalidMux{ 0xD0 };
        using Byte = std::array<std::uint8_t, 1>;
        return verifyField(Adc::Id::device, Adc::Device::Ads114s08b, Byte{ 0x04 }) && verifyField(Adc::Status::powerOnReset, std::uint8_t{ 1 }, Byte{ 0x80 })
               && verifyField(Adc::Pga::enable, Adc::PgaEnable::Enabled, Byte{ 0x08 }) && verifyField(Adc::Pga::gain, Adc::Gain::X128, Byte{ 0x07 })
               && verifyField(Adc::DataRate::rate, Adc::Rate::Sps4000, Byte{ 0x0D }) && verifyField(Adc::Reference::input, Adc::ReferenceInput::Internal, Byte{ 0x08 })
               && verifyField(Adc::Reference::power, Adc::ReferencePower::AlwaysOn, Byte{ 0x02 }) && verifyField(Adc::IdacMagnitude::current, Adc::IdacCurrent::Ua500, Byte{ 0x05 })
               && verifyField(Adc::IdacMux::output2, Adc::IdacOutput::Ain11, Byte{ 0xB0 }) && verifyField(Adc::VoltageBias::ainCom, std::uint8_t{ 1 }, Byte{ 0x40 })
               && verifyField(Adc::System::monitor, Adc::SystemMonitor::Temperature, Byte{ 0x40 })
               && verifyField(Adc::System::calibrationSamples, Adc::CalibrationSamples::Eight, Byte{ 0x10 })
               && verifyField(Adc::GpioData::direction, std::uint8_t{ 0x0F }, Byte{ 0xF0 }) && verifyField(Adc::GpioConfig::enabled, std::uint8_t{ 0x0F }, Byte{ 0x0F })
               && verifyField(Temp::Configuration::mode, Temp::Mode::OneShot, Bytes2{ 0x0C, 0x00 })
               && verifyField(Temp::Configuration::conversionCycle, Temp::ConversionCycle::S16, Bytes2{ 0x03, 0x80 })
               && verifyField(Temp::Configuration::averaging, Temp::Averaging::Samples32, Bytes2{ 0x00, 0x40 })
               && verifyField(Temp::EepromUnlock::unlock, std::uint8_t{ 1 }, Bytes2{ 0x80, 0x00 })
               && verifyField(Temp::DeviceId::device, std::uint16_t{ 0x117 }, Bytes2{ 0x01, 0x17 }) && !MessageParser::convertBitField(invalidMux, Adc::InputMux::positive)
               && !MessageParser::encodeBitFieldChecked(mux, Adc::InputMux::positive, static_cast<Adc::Input>(13)) && !writeAdcRegister(spi, Adc::Register::Id, 0)
               && !writeAdcRegister(spi, Adc::Register::DataRate, 0) && !writeTempRegister(i2c, Temp::Register::DeviceId, { 0, 0 })
               && !writeTempRegister(i2c, Temp::Register::Configuration, { 0x82, 0x40 }) && !readTempRegister(i2c, static_cast<Temp::Register>(0x09)) && !i2c.writeRead(0x49, { 0 })
               && !spi.transfer({ 0x3F, 0, 0 });
    }
    static_assert(verifyExamples());
}// namespace

int main()
{
    SimulatedSpi spi;
    SimulatedI2c i2c;

    const auto adcResponse = spi.transfer({ Adc::readData, 0, 0 });
    const auto tempResponse = readTempRegister(i2c, Temp::Register::Temperature);
    if (!adcResponse || !tempResponse)
    {
        std::cerr << "Sensor transfer error: " << (!adcResponse ? adcResponse.error() : tempResponse.error()) << '\n';
        return 1;
    }
    const auto adc = MessageParser::convertByteType(std::span<const std::uint8_t>{ *adcResponse }.subspan(1), Adc::conversion);
    const auto temp = MessageParser::convertByteType(*tempResponse, Temp::temperature);
    if (!adc || !temp)
    {
        std::cerr << "Sensor parse error: " << FieldRanges::to_string(!adc ? adc.error() : temp.error()) << '\n';
        return 1;
    }

    const auto muxResponse = readAdcRegister(spi, Adc::Register::InputMux);
    const auto configResponse = readTempRegister(i2c, Temp::Register::Configuration);
    if (!muxResponse || !configResponse)
    {
        std::cerr << "Register read error: " << (!muxResponse ? muxResponse.error() : configResponse.error()) << '\n';
        return 1;
    }
    std::array<std::uint8_t, 1> mux{ (*muxResponse)[2] };
    auto config = *configResponse;
    const auto positive = MessageParser::encodeBitFieldChecked(mux, Adc::InputMux::positive, Adc::Input::Ain2);
    const auto negative = MessageParser::encodeBitFieldChecked(mux, Adc::InputMux::negative, Adc::Input::Ain3);
    const auto averaging = MessageParser::encodeBitFieldChecked(config, Temp::Configuration::averaging, Temp::Averaging::Samples32);
    if (!positive || !negative || !averaging)
    {
        const auto error = !positive ? positive.error() : (!negative ? negative.error() : averaging.error());
        std::cerr << "Register encoding error: " << FieldRanges::to_string(error) << '\n';
        return 1;
    }
    const auto muxWrite = writeAdcRegister(spi, Adc::Register::InputMux, mux[0]);
    const auto configWrite = writeTempRegister(i2c, Temp::Register::Configuration, config);
    if (!muxWrite || !configWrite)
    {
        std::cerr << "Register write error: " << (!muxWrite ? muxWrite.error() : configWrite.error()) << '\n';
        return 1;
    }
    const auto muxReadback = readAdcRegister(spi, Adc::Register::InputMux);
    const auto configReadback = readTempRegister(i2c, Temp::Register::Configuration);
    if (!muxReadback || !configReadback)
    {
        std::cerr << "Register read-back error: " << (!muxReadback ? muxReadback.error() : configReadback.error()) << '\n';
        return 1;
    }
    const std::array<std::uint8_t, 1> muxBytes{ (*muxReadback)[2] };
    const auto posInput = MessageParser::convertBitField(muxBytes, Adc::InputMux::positive);
    const auto negInput = MessageParser::convertBitField(muxBytes, Adc::InputMux::negative);
    const auto avg = MessageParser::convertBitField(*configReadback, Temp::Configuration::averaging);
    if (!posInput || !negInput || !avg)
    {
        const auto error = !posInput ? posInput.error() : (!negInput ? negInput.error() : avg.error());
        std::cerr << "Register parse error: " << FieldRanges::to_string(error) << '\n';
        return 1;
    }
    if (*posInput != Adc::Input::Ain2 || *negInput != Adc::Input::Ain3 || *avg != Temp::Averaging::Samples32)
    {
        std::cerr << "Register read-back did not match the requested configuration\n";
        return 1;
    }

    std::cout << "Simulated ADS114S08B raw code: " << *adc << '\n'
              << "Simulated TMP117 temperature: " << static_cast<double>(*temp) * Temp::degreesPerCount << " C\n"
              << "ADS114S08B INPMUX: AIN2 / AIN3\n"
              << "TMP117 averaging: 32 samples\n";
}
