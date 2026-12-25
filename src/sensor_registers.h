#pragma once

#include <MessageParser.h>
#include <cstdint>
#include <limits>

// Bit offsets in these field definitions start at the MSB of the first byte.
namespace SensorRegisters
{
    template<std::size_t Offset, std::size_t Width, typename T = std::uint8_t>
    using Bits = BitFieldConfiguration<0,
      Offset,
      Width,
      T,
      FieldRanges::MinMaxRange<DefaultRangeValueType<T>>{ std::numeric_limits<DefaultRangeValueType<T>>::lowest(), std::numeric_limits<DefaultRangeValueType<T>>::max() }>;
    template<std::size_t Offset, std::size_t Width, typename T, std::uint8_t Max>
    using LimitedBits = BitFieldConfiguration<0, Offset, Width, T, FieldRanges::MinMaxRange<std::uint8_t>{ 0, Max }>;

    namespace Ads114s08b
    {
        enum class Register : std::uint8_t
        {
            Id = 0x00,
            Status = 0x01,
            InputMux = 0x02,
            Pga = 0x03,
            DataRate = 0x04,
            Reference = 0x05,
            IdacMagnitude = 0x06,
            IdacMux = 0x07,
            VoltageBias = 0x08,
            System = 0x09,
            Reserved0A = 0x0A,
            OffsetCalLow = 0x0B,
            OffsetCalHigh = 0x0C,
            Reserved0D = 0x0D,
            GainCalLow = 0x0E,
            GainCalHigh = 0x0F,
            GpioData = 0x10,
            GpioConfig = 0x11
        };
        constexpr std::uint8_t readData = 0x12;
        constexpr std::uint8_t readRegister = 0x20;
        constexpr std::uint8_t writeRegister = 0x40;
        constexpr auto value = FieldConfiguration<0, std::uint8_t>{};
        constexpr auto conversion = FieldConfiguration<0, std::int16_t>{};

        enum class Input : std::uint8_t
        {
            Ain0,
            Ain1,
            Ain2,
            Ain3,
            Ain4,
            Ain5,
            Ain6,
            Ain7,
            Ain8,
            Ain9,
            Ain10,
            Ain11,
            AinCom
        };
        enum class IdacOutput : std::uint8_t
        {
            Ain0,
            Ain1,
            Ain2,
            Ain3,
            Ain4,
            Ain5,
            Ain6,
            Ain7,
            Ain8,
            Ain9,
            Ain10,
            Ain11,
            AinCom,
            Disconnected13,
            Disconnected14,
            Disconnected15
        };
        enum class PgaEnable : std::uint8_t
        {
            Bypassed = 0,
            Enabled = 1
        };
        enum class Gain : std::uint8_t
        {
            X1,
            X2,
            X4,
            X8,
            X16,
            X32,
            X64,
            X128
        };
        enum class Rate : std::uint8_t
        {
            Sps2_5,
            Sps5,
            Sps10,
            Sps16_6,
            Sps20,
            Sps50,
            Sps60,
            Sps100,
            Sps200,
            Sps400,
            Sps800,
            Sps1000,
            Sps2000,
            Sps4000,
            Sps4000Alt
        };
        enum class ReferenceInput : std::uint8_t
        {
            Ref0,
            Ref1,
            Internal
        };
        enum class ReferencePower : std::uint8_t
        {
            Off,
            OnExceptPowerDown,
            AlwaysOn
        };
        enum class IdacCurrent : std::uint8_t
        {
            Off,
            Ua10,
            Ua50,
            Ua100,
            Ua250,
            Ua500,
            Ua750,
            Ua1000,
            Ua1500,
            Ua2000,
            Off10,
            Off11,
            Off12,
            Off13,
            Off14,
            Off15
        };
        enum class SystemMonitor : std::uint8_t
        {
            Disabled,
            InputsShorted,
            Temperature,
            AnalogSupply,
            DigitalSupply,
            Burnout0_2uA,
            Burnout1uA,
            Burnout10uA
        };
        enum class CalibrationSamples : std::uint8_t
        {
            One,
            Four,
            Eight,
            Sixteen
        };
        enum class Device : std::uint8_t
        {
            Ads114s08b = 4,
            Ads114s06b = 5
        };

        namespace Id
        {
            constexpr BitFieldConfiguration<0, 5, 3, Device, FieldRanges::SpecificRange{ Device::Ads114s08b, Device::Ads114s06b }> device{};
        }
        namespace Status
        {
            constexpr Bits<0, 1> powerOnReset{};
            constexpr Bits<1, 1> notReady{};
            constexpr Bits<7, 1> referenceLow{};
        }// namespace Status
        namespace InputMux
        {
            constexpr LimitedBits<0, 4, Input, 12> positive{};
            constexpr LimitedBits<4, 4, Input, 12> negative{};
        }// namespace InputMux
        namespace Pga
        {
            constexpr LimitedBits<3, 2, PgaEnable, 1> enable{};
            constexpr Bits<5, 3, Gain> gain{};
        }// namespace Pga
        namespace DataRate
        {
            constexpr Bits<1, 1> externalClock{};
            constexpr Bits<2, 1> singleShot{};
            constexpr LimitedBits<4, 4, Rate, 14> rate{};
        }// namespace DataRate
        namespace Reference
        {
            constexpr Bits<1, 1> monitorEnable{};
            constexpr Bits<2, 1> positiveBufferBypass{};
            constexpr Bits<3, 1> negativeBufferBypass{};
            constexpr LimitedBits<4, 2, ReferenceInput, 2> input{};
            constexpr LimitedBits<6, 2, ReferencePower, 2> power{};
        }// namespace Reference
        namespace IdacMagnitude
        {
            constexpr Bits<4, 4, IdacCurrent> current{};
        }
        namespace IdacMux
        {
            constexpr Bits<0, 4, IdacOutput> output2{};
            constexpr Bits<4, 4, IdacOutput> output1{};
        }// namespace IdacMux
        namespace VoltageBias
        {
            constexpr Bits<1, 1> ainCom{};
            constexpr Bits<2, 1> ain5{};
            constexpr Bits<3, 1> ain4{};
            constexpr Bits<4, 1> ain3{};
            constexpr Bits<5, 1> ain2{};
            constexpr Bits<6, 1> ain1{};
            constexpr Bits<7, 1> ain0{};
        }// namespace VoltageBias
        namespace System
        {
            constexpr Bits<0, 3, SystemMonitor> monitor{};
            constexpr Bits<3, 2, CalibrationSamples> calibrationSamples{};
            constexpr Bits<5, 1> timeout{};
        }// namespace System
        namespace GpioData
        {
            constexpr Bits<0, 4> direction{};
            constexpr Bits<4, 4> data{};
        }// namespace GpioData
        namespace GpioConfig
        {
            constexpr Bits<4, 4> enabled{};
        }
    }// namespace Ads114s08b

    namespace Tmp117
    {
        enum class Register : std::uint8_t
        {
            Temperature = 0x00,
            Configuration = 0x01,
            HighLimit = 0x02,
            LowLimit = 0x03,
            EepromUnlock = 0x04,
            Eeprom1 = 0x05,
            Eeprom2 = 0x06,
            TemperatureOffset = 0x07,
            Eeprom3 = 0x08,
            DeviceId = 0x0F
        };
        constexpr std::uint8_t address = 0x48;// ADD0 connected to ground.
        constexpr auto rawValue = FieldConfiguration<0, std::uint16_t>{};
        constexpr auto temperature = FieldConfiguration<0, std::int16_t>{};
        constexpr double degreesPerCount = 0.0078125;

        enum class Mode : std::uint8_t
        {
            Continuous = 0,
            Shutdown = 1,
            ContinuousAlt = 2,
            OneShot = 3
        };
        enum class ConversionCycle : std::uint8_t
        {
            Ms15_5,
            Ms125,
            Ms250,
            Ms500,
            S1,
            S4,
            S8,
            S16
        };
        enum class Averaging : std::uint8_t
        {
            None,
            Samples8,
            Samples32,
            Samples64
        };
        namespace Configuration
        {
            constexpr Bits<0, 1> highAlert{};
            constexpr Bits<1, 1> lowAlert{};
            constexpr Bits<2, 1> dataReady{};
            constexpr Bits<3, 1> eepromBusy{};
            constexpr Bits<4, 2, Mode> mode{};
            constexpr Bits<6, 3, ConversionCycle> conversionCycle{};
            constexpr Bits<9, 2, Averaging> averaging{};
            constexpr Bits<11, 1> thermMode{};
            constexpr Bits<12, 1> activeHigh{};
            constexpr Bits<13, 1> dataReadyOnAlert{};
            constexpr Bits<14, 1> softReset{};
        }// namespace Configuration
        namespace EepromUnlock
        {
            constexpr Bits<0, 1> unlock{};
            constexpr Bits<1, 1> busy{};
        }// namespace EepromUnlock
        namespace DeviceId
        {
            constexpr Bits<0, 4> revision{};
            constexpr Bits<4, 12, std::uint16_t> device{};
        }// namespace DeviceId
    }// namespace Tmp117
}// namespace SensorRegisters
