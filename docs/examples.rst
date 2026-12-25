Examples
========

This page shows practical examples of using TypeSafeMessageParser in real-world scenarios.

Simulated SPI and I2C sensor application
----------------------------------------

The repository includes a runnable ``sensor_example`` demonstrating an
ADS114S08B ADC over SPI and a TMP117 temperature sensor over I2C. The TMP117
does not support SPI. Both transports are simulated; no hardware is accessed.

With ``BUILD_EXAMPLE`` enabled, build and run it using:

.. code-block:: console

   cmake --build <build-directory> --target sensor_example
   <build-directory>/src/sensor_example

On Windows, run the generated ``sensor_example.exe`` from its configuration
directory if using a multi-configuration generator. The expected output is::

   Simulated ADS114S08B raw code: 8192
   Simulated TMP117 temperature: 25 C
   ADS114S08B INPMUX: AIN2 / AIN3
   TMP117 averaging: 32 samples

The example sends ADS114S08B ``RDATA`` (``0x12``) followed by two zero bytes
and ignores the byte received while sending the command. It interprets the
two data bytes as a signed, big-endian conversion code. It assumes the ADC
has already been configured and a conversion is ready. The raw code is not a
voltage: conversion requires the configured reference voltage and gain.

For the TMP117, it writes temperature-register pointer ``0x00`` to the 7-bit
address ``0x48`` and reads two big-endian, signed bytes. Each count is
0.0078125 degrees Celsius. The address depends on the ADD0 connection.

``src/sensor_registers.h`` maps the complete register addresses and named
non-reserved bit fields for both devices. Bit-field offsets start at the most
significant bit of the register's first byte. Enumerations name configurable
multi-bit values; full-width registers use ``Adc::value``, ``Temp::rawValue``
or, for signed temperatures and limits, ``Temp::temperature``. ADC offset and
gain calibration registers are individual low and high bytes.

The ADC map is:

* ``00`` ID, ``01`` STATUS, ``02`` INPMUX, ``03`` PGA, ``04`` DATARATE,
  ``05`` REF, ``06`` IDACMAG, ``07`` IDACMUX, ``08`` VBIAS, ``09`` SYS.
* ``0A`` reserved, ``0B`` OFCAL0, ``0C`` OFCAL1, ``0D`` reserved,
  ``0E`` FSCAL0, ``0F`` FSCAL1, ``10`` GPIODAT, ``11`` GPIOCON.

The TMP117 map is:

* ``00`` temperature, ``01`` configuration, ``02`` high limit, ``03`` low
  limit, ``04`` EEPROM unlock, ``05`` EEPROM1, ``06`` EEPROM2, ``07``
  temperature offset, ``08`` EEPROM3 and ``0F`` device ID.

The example reads, modifies, writes and reads back ADC INPMUX and TMP117
configuration. ADC register transfers use single-register RREG/WREG commands;
TMP117 writes send the register pointer followed by the high and low bytes.
The stubs reject unknown addresses, writes to read-only registers and changes
to read-only or reserved bits, but they are **not device emulators**: they
do not model conversion timing, read-to-clear flags, reset, EEPROM programming
or all invalid field combinations. Some reserved encodings are rejected by
typed fields, but callers must check the datasheet for cross-field constraints.
EEPROM register contents in the stub are arbitrary, not factory values.

On actual TMP117 hardware, reading configuration can clear status flags, and
unlocking EEPROM can make writes permanent; in particular, preserve EEPROM1
for NIST traceability. Do not copy the simulated read/modify/write flow into a
driver without handling those effects and the datasheet's timing requirements.

To adapt the example to hardware, replace the simulated transports with the
platform's SPI and I2C APIs and propagate transfer errors. Use ADS114S08B SPI
mode 1 and keep chip select asserted for the whole command and data transfer;
configure the ADC and wait for data ready first. For the TMP117, implement a
combined write/read transaction with a repeated start and handle readiness and
I2C errors. Consult the
`ADS114S08B datasheet <https://www.ti.com/lit/ds/symlink/ads114s08b.pdf>`_
and `TMP117 datasheet <https://www.ti.com/lit/ds/symlink/tmp117.pdf>`_ for
electrical requirements, timing, configuration and transaction details.

CAN Bus Message Parsing
------------------------

A typical CAN bus message has an 8-byte data payload. Here's how to define and parse one:

.. code-block:: cpp

   #include "MessageParser.h"
   #include <array>
   #include <cstdint>

   // Engine status message (CAN ID 0x100)
   enum class EngineState : uint8_t {
       Off = 0, Cranking = 1, Running = 2, Stalling = 3
   };

   struct EngineMsg {
       static constexpr auto state = FieldConfiguration<0, EngineState,
           FieldRanges::MinMaxRange{.min = EngineState::Off, .max = EngineState::Stalling}>{};
       static constexpr auto rpm = FieldConfiguration<1, uint16_t,
           FieldRanges::MinMaxRange{.min = uint16_t{0}, .max = uint16_t{8000}}>{};
       static constexpr auto temp = FieldConfiguration<3, uint8_t,
           FieldRanges::MinMaxRange{.min = uint8_t{0}, .max = uint8_t{150}}>{};
       static constexpr auto load = FieldConfiguration<4, uint8_t,
           FieldRanges::MinMaxRange{.min = uint8_t{0}, .max = uint8_t{100}}>{};
       static constexpr auto throttle = FieldConfiguration<5, uint8_t>{};
       static constexpr auto fuelPressure = FieldConfiguration<6, uint16_t,
           FieldRanges::MinMaxRange{.min = uint16_t{200}, .max = uint16_t{5000}}>{};
   };

   void processEngineMessage(const std::array<uint8_t, 8>& data) {
       // Validate all fields at once
       MessageParser::parseMessage(data, EngineMsg::state, EngineMsg::rpm,
           EngineMsg::temp, EngineMsg::load, EngineMsg::throttle, EngineMsg::fuelPressure);

       auto engineState = MessageParser::convertByteType(data, EngineMsg::state);
       auto rpmValue = MessageParser::convertByteType(data, EngineMsg::rpm);

       if (engineState && rpmValue) {
           // Both parsed successfully with valid ranges
       }
   }

Sensor Protocol with Little-Endian
-----------------------------------

Some sensor protocols use little-endian byte order:

.. code-block:: cpp

   #include "MessageParser.h"

   // Sensor data packet (little-endian protocol)
   struct SensorPacket {
       // Temperature in 0.01°C units, LE
       static constexpr auto temperature = FieldConfiguration<0, uint16_t,
           FieldRanges::MinMaxRange{.min = uint16_t{0}, .max = uint16_t{12000}},
           ByteOrder::LittleEndian>{};

       // Humidity in 0.1% units, LE
       static constexpr auto humidity = FieldConfiguration<2, uint16_t,
           FieldRanges::MinMaxRange{.min = uint16_t{0}, .max = uint16_t{1000}},
           ByteOrder::LittleEndian>{};

       // Pressure in Pa, LE 32-bit
       static constexpr auto pressure = FieldConfiguration<4, uint32_t,
           FieldRanges::MinMaxRange{.min = uint32_t{80000}, .max = uint32_t{120000}},
           ByteOrder::LittleEndian>{};
   };

   void readSensor(const std::array<uint8_t, 8>& raw) {
       auto [temp, hum, pres] = MessageParser::convertAll(raw,
           SensorPacket::temperature, SensorPacket::humidity, SensorPacket::pressure);

       if (MessageParser::validateMessage(raw,
           SensorPacket::temperature, SensorPacket::humidity, SensorPacket::pressure)) {
           // All readings are within expected ranges
       }
   }

Command/Response Protocol
-------------------------

Define both command and response message formats:

.. code-block:: cpp

   #include "MessageParser.h"

   enum class CommandId : uint8_t {
       Ping = 0x01, SetMode = 0x02, GetStatus = 0x03, Reset = 0xFF
   };

   enum class ResponseCode : uint8_t {
       Ok = 0x00, InvalidCmd = 0x01, Busy = 0x02, Error = 0xFF
   };

   // Command message format
   struct CommandMsg {
       static constexpr auto cmdId = FieldConfiguration<0, CommandId,
           FieldRanges::SpecificRange{CommandId::Ping, CommandId::SetMode,
                                      CommandId::GetStatus, CommandId::Reset}>{};
       static constexpr auto payload = FieldConfiguration<1, uint8_t>{};
   };

   // Response message format
   struct ResponseMsg {
       static constexpr auto code = FieldConfiguration<0, ResponseCode,
           FieldRanges::MinMaxRange{.min = ResponseCode::Ok, .max = ResponseCode::Error}>{};
       static constexpr auto data = FieldConfiguration<1, uint16_t>{};
   };

Compile-Time Validation
-----------------------

Leverage ``constexpr`` to validate protocol definitions at compile time:

.. code-block:: cpp

   #include "MessageParser.h"

   struct Protocol {
       static constexpr auto header = FieldConfiguration<0, uint8_t,
           FieldRanges::SpecificRange{uint8_t{0xAA}, uint8_t{0x55}}>{};
       static constexpr auto length = FieldConfiguration<1, uint8_t,
           FieldRanges::MinMaxRange{.min = uint8_t{1}, .max = uint8_t{64}}>{};
       static constexpr auto payload = FieldConfiguration<2, uint16_t>{};
       static constexpr auto checksum = FieldConfiguration<4, uint8_t>{};
   };

   // Verify message structure at compile time
   constexpr std::array<uint8_t, 5> validMsg = {0xAA, 0x03, 0x01, 0x02, 0xA6};
   static_assert(MessageParser::getSize<
       decltype(Protocol::header),
       decltype(Protocol::length),
       decltype(Protocol::payload),
       decltype(Protocol::checksum)>() == 5);

   // Verify a known-good message parses correctly at compile time
   static_assert(MessageParser::convertByteType(validMsg, Protocol::header).has_value());
   static_assert(*MessageParser::convertByteType(validMsg, Protocol::header) == 0xAA);

Error Handling
--------------

Properly handle all error cases:

.. code-block:: cpp

   #include "MessageParser.h"
   #include <print>

   void handleField(const std::array<uint8_t, 2>& msg) {
       static constexpr auto field = FieldConfiguration<0, uint16_t,
           FieldRanges::MinMaxRange{.min = uint16_t{100}, .max = uint16_t{5000}}>{};

       auto result = MessageParser::convertByteType(msg, field);
       if (result.has_value()) {
           std::println("Value: {}", *result);
       } else {
           std::println("Error: {}", result.error());

           switch (result.error()) {
               case FieldRanges::ParseError::BelowRange:
                   std::println("Value too low"); break;
               case FieldRanges::ParseError::AboveRange:
                   std::println("Value too high"); break;
               case FieldRanges::ParseError::ValueNotExist:
                   std::println("Value not in allowed set"); break;
               case FieldRanges::ParseError::InvalidSize:
                   std::println("Message size mismatch"); break;
               case FieldRanges::ParseError::ChecksumMismatch:
                   std::println("CRC/checksum failed"); break;
               case FieldRanges::ParseError::CustomValidationFailed:
                   std::println("Custom predicate failed"); break;
           }
       }
   }

These examples require a standard library with ``<print>`` support. The
repository's executable falls back to formatted streams when it is unavailable.

Custom Validator Predicates
---------------------------

Use lambda predicates for complex validation rules:

.. code-block:: cpp

   #include "MessageParser.h"

   // Only accept values that are multiples of 4 (alignment constraint)
   constexpr auto isAligned = [](auto val) constexpr { return val % 4 == 0; };

   // Only accept power-of-two values
   constexpr auto isPowerOf2 = [](auto val) constexpr {
       return val > 0 && (val & (val - 1)) == 0;
   };

   struct AlignedFields {
       static constexpr auto offset = FieldConfiguration<0, uint16_t,
           FieldRanges::CustomRange<uint16_t, decltype(isAligned)>{isAligned}>{};
       static constexpr auto blockSize = FieldConfiguration<2, uint8_t,
           FieldRanges::CustomRange<uint8_t, decltype(isPowerOf2)>{isPowerOf2}>{};
   };

   void validatePacket(const std::array<uint8_t, 3>& data) {
       auto offset = MessageParser::convertByteType(data, AlignedFields::offset);
       // offset succeeds only if the uint16_t value is divisible by 4

       auto block = MessageParser::convertByteType(data, AlignedFields::blockSize);
       // block succeeds only if it's a power of 2 (1, 2, 4, 8, 16, ...)
   }

Bit-Field Parsing (CAN Bus)
----------------------------

CAN bus protocols often pack multiple fields into single bytes:

.. code-block:: cpp

   #include "MessageParser.h"

   // CAN message with bit-level fields:
   // Byte 0: [priority:3][reserved:1][direction:2][mode:2]
   struct CanControlMsg {
       static constexpr auto priority = BitFieldConfiguration<0, 0, 3, uint8_t,
           FieldRanges::MinMaxRange{.min = uint8_t{0}, .max = uint8_t{7}}>{};
       static constexpr auto direction = BitFieldConfiguration<0, 4, 2, uint8_t,
           FieldRanges::SpecificRange{uint8_t{0}, uint8_t{1}, uint8_t{2}}>{};
       static constexpr auto mode = BitFieldConfiguration<0, 6, 2, uint8_t>{};
   };

   void processCanFrame(const std::array<uint8_t, 8>& data) {
       auto prio = MessageParser::convertBitField(data, CanControlMsg::priority);
       auto dir  = MessageParser::convertBitField(data, CanControlMsg::direction);
       auto mode = MessageParser::convertBitField(data, CanControlMsg::mode);

       if (prio && dir && mode) {
           // All bit-fields parsed and validated
       }
   }

Signed Integer and Float Parsing
---------------------------------

Parse signed integers and IEEE 754 floating-point values:

.. code-block:: cpp

   #include "MessageParser.h"

   struct SensorData {
       // Signed temperature: -40°C to +125°C
       static constexpr auto temperature = FieldConfiguration<0, int16_t,
           FieldRanges::MinMaxRange{.min = int16_t{-4000}, .max = int16_t{12500}},
           ByteOrder::LittleEndian>{};

       // Signed acceleration: -2g to +2g (in milli-g)
       static constexpr auto accelX = FieldConfiguration<2, int16_t,
           FieldRanges::MinMaxRange{.min = int16_t{-2000}, .max = int16_t{2000}},
           ByteOrder::LittleEndian>{};
   };

   void readImuData(const std::array<uint8_t, 8>& raw) {
       // Parse signed integers
       auto temp = MessageParser::convertByteType(raw, SensorData::temperature);

       // Parse IEEE 754 float (bytes 4-7)
       auto pressure = MessageParser::getFloatField<4, ByteOrder::LittleEndian>(raw);
   }

Message Serialization (Encode)
------------------------------

Build messages from typed values:

.. code-block:: cpp

   #include "MessageParser.h"

   enum class Command : uint8_t { Start = 1, Stop = 2, Reset = 3 };

   struct CmdMsg {
       static constexpr auto cmd = FieldConfiguration<0, Command,
           FieldRanges::MinMaxRange{.min = Command::Start, .max = Command::Reset}>{};
       static constexpr auto param = FieldConfiguration<1, uint16_t,
           FieldRanges::MinMaxRange{.min = uint16_t{0}, .max = uint16_t{10000}}>{};
       static constexpr auto flags = FieldConfiguration<3, uint8_t>{};
   };

   auto buildCommand(Command cmd, uint16_t param, uint8_t flags) {
       std::array<uint8_t, 4> msg{};

       // Encode with validation
       auto r1 = MessageParser::encodeFieldChecked(msg, CmdMsg::cmd, cmd);
       auto r2 = MessageParser::encodeFieldChecked(msg, CmdMsg::param, param);
       if (!r1 || !r2) {
           // Handle validation error
       }

       // Encode without validation (when you trust the input)
       MessageParser::encodeField(msg, CmdMsg::flags, flags);

       return msg;
   }

   // Roundtrip: encode then decode
   void roundtrip() {
       auto msg = buildCommand(Command::Start, 5000, 0xFF);
       auto cmd = MessageParser::convertByteType(msg, CmdMsg::cmd);
       // *cmd == Command::Start
   }

Cross-Field Validation
----------------------

Validate constraints spanning multiple fields:

.. code-block:: cpp

   #include "MessageParser.h"

   struct MotorMsg {
       static constexpr auto status = FieldConfiguration<0, uint8_t>{};
       static constexpr auto rpm = FieldConfiguration<1, uint16_t>{};
       static constexpr auto current = FieldConfiguration<3, uint16_t>{};
   };

   void validateMotorMessage(const std::array<uint8_t, 5>& msg) {
       // Single cross-field rule: if motor is off (status=0), rpm must be 0
       bool valid = MessageParser::validateCrossField(msg, [](const auto& m) {
           auto status = MessageParser::convertByteType(m, MotorMsg::status);
           auto rpm = MessageParser::convertByteType(m, MotorMsg::rpm);
           if (status.has_value() && *status == 0)
               return rpm.has_value() && *rpm == 0;
           return true;
       });

       // Multiple rules: all must pass
       bool allValid = MessageParser::validateCrossFields(msg,
           // Rule 1: if off, rpm must be 0
           [](const auto& m) {
               auto s = MessageParser::convertByteType(m, MotorMsg::status);
               auto r = MessageParser::convertByteType(m, MotorMsg::rpm);
               return !(s && *s == 0) || (r && *r == 0);
           },
           // Rule 2: current must be less than rpm
           [](const auto& m) {
               auto r = MessageParser::convertByteType(m, MotorMsg::rpm);
               auto c = MessageParser::convertByteType(m, MotorMsg::current);
               return !(r && c) || *c <= *r;
           }
       );
   }

CRC-Protected Protocol
----------------------

Parse messages with integrity verification:

.. code-block:: cpp

   #include "MessageParser.h"

   // Message format: [data: 4 bytes] [crc8: 1 byte]
   void parseWithCrc(const std::array<uint8_t, 5>& msg) {
       // Verify CRC-8 of bytes [0..3] against byte[4]
       auto crcOk = MessageParser::verifyCrc8<0, 4, 4>(msg);
       if (!crcOk) {
           // CRC mismatch - corrupted message
           return;
       }
       // Now safe to parse the data fields
       static constexpr auto value = FieldConfiguration<0, uint32_t>{};
       auto result = MessageParser::convertByteType(msg, value);
   }

   // Build a CRC-protected message
   void buildWithCrc() {
       std::array<uint8_t, 5> msg{};
       static constexpr auto value = FieldConfiguration<0, uint32_t>{};
       MessageParser::encodeField(msg, value, uint32_t{0x12345678});

       // Compute and append CRC
       auto crc = MessageParser::computeCrc8(std::span<const uint8_t>(msg.data(), 4));
       msg[4] = crc;
   }

Message Framing
---------------

Use the framing system for serial/UART protocols:

.. code-block:: cpp

   #include "MessageParser.h"

   // Define frame format: header=0xAA, trailer=0x55, max 32 bytes, CRC enabled
   using MyFrame = MessageParser::FrameDefinition<0xAA, 0x55, 32, true>;

   // Build a framed message
   void sendMessage(const std::array<uint8_t, 4>& payload) {
       auto frame = MessageParser::buildFrame<MyFrame>(payload);
       // frame = [0xAA][0x04][payload...][CRC-8][0x55]
       // transmit(frame);
   }

   // Parse a received frame
   void receiveMessage(std::span<const uint8_t> rawData) {
       auto result = MessageParser::parseFrame<MyFrame>(rawData);
       if (result.has_value()) {
           std::span<const uint8_t> payload = *result;
           // Parse fields from payload
           static constexpr auto cmd = FieldConfiguration<0, uint8_t>{};
           auto command = MessageParser::convertByteType(payload, cmd);
       } else {
           // Frame error: wrong header, bad CRC, size mismatch, etc.
       }
   }

Message ID Dispatch
-------------------

Route messages to type-safe handlers based on ID:

.. code-block:: cpp

   #include "MessageParser.h"
   #include <functional>
   #include <span>

   // Define message handlers
   void handlePing(std::span<const uint8_t> payload) {
       // Process ping message
   }

   void handleStatus(std::span<const uint8_t> payload) {
       static constexpr auto temp = FieldConfiguration<0, uint16_t>{};
       auto temperature = MessageParser::convertByteType(payload, temp);
   }

   // Build the registry
   auto registry = MessageParser::makeRegistry<uint8_t>(
       MessageParser::MessageEntry<uint8_t, 0x01,
           std::function<void(std::span<const uint8_t>)>>{.parser = handlePing},
       MessageParser::MessageEntry<uint8_t, 0x02,
           std::function<void(std::span<const uint8_t>)>>{.parser = handleStatus}
   );

   // Dispatch incoming messages
   void onMessageReceived(uint8_t id, std::span<const uint8_t> payload) {
       if (!registry.dispatch(id, payload)) {
           // Unknown message ID
       }
   }

Using std::span
---------------

All parsing functions work with runtime-sized buffers via ``std::span``:

.. code-block:: cpp

   #include "MessageParser.h"
   #include <span>
   #include <vector>

   struct Fields {
       static constexpr auto header = FieldConfiguration<0, uint8_t>{};
       static constexpr auto value = FieldConfiguration<1, uint16_t,
           FieldRanges::MinMaxRange{.min = uint16_t{0}, .max = uint16_t{10000}}>{};
   };

   void processBuffer(const std::vector<uint8_t>& buffer) {
       std::span<const uint8_t> msg(buffer.data(), buffer.size());

       auto hdr = MessageParser::convertByteType(msg, Fields::header);
       auto val = MessageParser::convertByteType(msg, Fields::value);

       // Batch operations also work
       auto all = MessageParser::convertAll(msg, Fields::header, Fields::value);
       bool valid = MessageParser::validateMessage(msg, Fields::header, Fields::value);
   }

Named Fields and Reflection
----------------------------

Use named fields and iteration for debugging/logging:

.. code-block:: cpp

   #include "MessageParser.h"
   #include <print>

   static constexpr auto tempField = NamedFieldConfiguration<0, uint16_t,
       FieldRanges::MinMaxRange{.min = uint16_t{0}, .max = uint16_t{1000}}>{.name = "temperature"};
   static constexpr auto pressField = NamedFieldConfiguration<2, uint16_t,
       FieldRanges::MinMaxRange{.min = uint16_t{900}, .max = uint16_t{1100}}>{.name = "pressure"};

   void logFields() {
       // Access field names at compile time
       std::println("Field: {}, offset: {}", tempField.name, tempField.byteIndex);

       // Iterate over fields
       MessageParser::forEachFieldIndexed([](std::size_t idx, const auto& field) {
           std::println("  [{}] byteIndex={}, size={}",
               idx, field.byteIndex, field.byteLength);
       }, tempField, pressField);

       std::println("Total fields: {}",
           MessageParser::fieldCount<decltype(tempField), decltype(pressField)>());
   }

Conditional/Optional Fields
----------------------------

Parse fields that may or may not be present:

.. code-block:: cpp

   #include "MessageParser.h"

   struct VariableMsg {
       static constexpr auto header = FieldConfiguration<0, uint8_t>{};
       static constexpr auto length = FieldConfiguration<1, uint8_t>{};
       static constexpr auto payload1 = FieldConfiguration<2, uint16_t>{};
       static constexpr auto payload2 = FieldConfiguration<4, uint16_t>{}; // optional
   };

   void parseVariable(const std::array<uint8_t, 6>& msg) {
       auto len = MessageParser::convertByteType(msg, VariableMsg::length);
       bool hasSecondPayload = len.has_value() && *len > 2;

       // Parse only if the message indicates this field is present
       auto opt = MessageParser::convertByteTypeIf(msg, VariableMsg::payload2, hasSecondPayload);
       if (opt.has_value() && opt->has_value()) {
           uint16_t value = **opt; // The optional field was present and valid
       }
   }

Versioned Variable-Length Messages
----------------------------------

Select a payload schema by version while using a length prefix to delimit its data.
This example accepts version 1 packets with temperature and status, and version 2
packets with temperature, humidity, and status. Trailing bytes and unexpected
payload lengths are rejected.

.. code-block:: cpp

   #include "MessageParser.h"

   #include <cstdint>
   #include <expected>
   #include <optional>
   #include <span>

   struct Reading {
       int16_t temperature;
       uint8_t status;
       std::optional<uint16_t> humidity;
   };

   struct Version1Payload {
       static constexpr auto temperature = FieldConfiguration<0, int16_t,
           FieldRanges::MinMaxRange{.min = int16_t{-4000}, .max = int16_t{12500}},
           ByteOrder::LittleEndian>{};
       static constexpr auto status = FieldConfiguration<2, uint8_t>{};
   };

   struct Version2Payload {
       static constexpr auto temperature = Version1Payload::temperature;
       static constexpr auto humidity = FieldConfiguration<2, uint16_t,
           FieldRanges::MinMaxRange{.min = uint16_t{0}, .max = uint16_t{1000}},
           ByteOrder::LittleEndian>{};
       static constexpr auto status = FieldConfiguration<4, uint8_t>{};
   };

   std::expected<Reading, FieldRanges::ParseFailure>
   parseVersionedPacket(std::span<const uint8_t> packet) {
       if (packet.empty()) {
           return std::unexpected(FieldRanges::ParseFailure{
               .code = FieldRanges::ParseError::InvalidSize, .byteOffset = 0});
       }

       const uint8_t version = packet[0];
       auto lengthPrefixed = MessageParser::parseLengthPrefixed(packet.subspan(1));
       if (!lengthPrefixed) {
           return std::unexpected(lengthPrefixed.error());
       }
       if (!lengthPrefixed->remainder.empty()) {
           return std::unexpected(FieldRanges::ParseFailure{
               .code = FieldRanges::ParseError::InvalidSize,
               .byteOffset = packet.size() - lengthPrefixed->remainder.size()});
       }

       const auto payload = lengthPrefixed->value;
       if (version == 1) {
           if (payload.size() != 3) {
               return std::unexpected(FieldRanges::ParseFailure{
                   .code = FieldRanges::ParseError::InvalidSize, .byteOffset = 2});
           }
           auto temperature = MessageParser::convertByteType(
               payload, Version1Payload::temperature);
           auto status = MessageParser::convertByteType(payload, Version1Payload::status);
           if (!temperature) {
               return std::unexpected(FieldRanges::ParseFailure{
                   .code = temperature.error(), .byteOffset = 2});
           }
           if (!status) {
               return std::unexpected(FieldRanges::ParseFailure{
                   .code = status.error(), .byteOffset = 4});
           }
           return Reading{*temperature, *status, std::nullopt};
       }

       if (version == 2) {
           if (payload.size() != 5) {
               return std::unexpected(FieldRanges::ParseFailure{
                   .code = FieldRanges::ParseError::InvalidSize, .byteOffset = 2});
           }
           auto temperature = MessageParser::convertByteType(
               payload, Version2Payload::temperature);
           auto humidity = MessageParser::convertByteType(payload, Version2Payload::humidity);
           auto status = MessageParser::convertByteType(payload, Version2Payload::status);
           if (!temperature) {
               return std::unexpected(FieldRanges::ParseFailure{
                   .code = temperature.error(), .byteOffset = 2});
           }
           if (!humidity) {
               return std::unexpected(FieldRanges::ParseFailure{
                   .code = humidity.error(), .byteOffset = 4});
           }
           if (!status) {
               return std::unexpected(FieldRanges::ParseFailure{
                   .code = status.error(), .byteOffset = 6});
           }
           return Reading{*temperature, *status, *humidity};
       }

       return std::unexpected(FieldRanges::ParseFailure{
           .code = FieldRanges::ParseError::ValueNotExist, .byteOffset = 0});
   }

The wire layout is ``[version][payload length][payload...]``. The length prefix
delimits the payload, and each version's schema describes only the fields present
in that version.

Incremental Serial Receive Loop
-------------------------------

Keep one ``FrameStreamParser`` per serial connection and pass each read to it.
It buffers incomplete frames across calls, invokes the callback for complete valid
frames, and reports malformed frames so the caller can log or count them.

.. code-block:: cpp

   #include "MessageParser.h"

   #include <array>
   #include <cstdint>
   #include <iostream>
   #include <span>

   using SerialFrame = MessageParser::FrameDefinition<0xA5, 0x5A, 32, true>;

   void handleSerialChunk(
       MessageParser::FrameStreamParser<SerialFrame>& parser,
       std::span<const uint8_t> bytes) {
       const auto result = parser.consume(bytes, [](std::span<const uint8_t> payload) {
           static constexpr auto commandId = FieldConfiguration<0, uint8_t>{};
           auto command = MessageParser::convertByteType(payload, commandId);
           if (!command) {
               std::cerr << "Invalid command field: "
                         << FieldRanges::to_string(command.error()) << '\n';
               return;
           }
           std::cout << "Received command " << unsigned(*command) << '\n';
       });

       if (result.invalidFrames != 0 && result.lastFailure) {
           std::cerr << "Rejected " << result.invalidFrames
                     << " frame(s); last error: " << *result.lastFailure << '\n';
       }
   }

   void receiveSerialData() {
       MessageParser::FrameStreamParser<SerialFrame> parser;
       const auto frame = MessageParser::buildFrame<SerialFrame>(
           std::array<uint8_t, 2>{0x01, 0x02});
       const auto bytes = std::span<const uint8_t>{frame};

       // These two reads together form one frame.
       handleSerialChunk(parser, bytes.first(3));
       handleSerialChunk(parser, bytes.subspan(3));

       // A damaged CRC is reported and the parser can continue with later input.
       auto damagedFrame = frame;
       damagedFrame[4] ^= 0xFF;
       handleSerialChunk(parser, damagedFrame);
   }

``FrameStreamParser`` invokes the callback synchronously; do not retain the payload
span after the callback returns. ``StreamResult`` also exposes discarded-byte and
invalid-frame counts for connection-level diagnostics.

Encode-Decode Round Trip
------------------------

Use the same field schema to validate values during encoding and interpret them
during decoding.

.. code-block:: cpp

   #include "MessageParser.h"

   #include <array>
   #include <cstdint>
   #include <expected>

   struct CommandFields {
       static constexpr auto id = FieldConfiguration<0, uint8_t,
           FieldRanges::MinMaxRange{.min = uint8_t{1}, .max = uint8_t{3}}>{};
       static constexpr auto level = FieldConfiguration<1, uint16_t,
           FieldRanges::MinMaxRange{.min = uint16_t{0}, .max = uint16_t{1000}},
           ByteOrder::LittleEndian>{};
       static constexpr auto flags = FieldConfiguration<3, uint8_t,
           FieldRanges::MinMaxRange{.min = uint8_t{0}, .max = uint8_t{15}}>{};
   };

   std::expected<std::array<uint8_t, 4>, FieldRanges::ParseError>
   encodeCommand(uint8_t id, uint16_t level, uint8_t flags) {
       std::array<uint8_t, 4> bytes{};
       if (auto result = MessageParser::encodeFieldChecked(bytes, CommandFields::id, id);
           !result) {
           return std::unexpected(result.error());
       }
       if (auto result = MessageParser::encodeFieldChecked(bytes, CommandFields::level, level);
           !result) {
           return std::unexpected(result.error());
       }
       if (auto result = MessageParser::encodeFieldChecked(bytes, CommandFields::flags, flags);
           !result) {
           return std::unexpected(result.error());
       }
       return bytes;
   }

   std::expected<void, FieldRanges::ParseError> commandRoundTrip() {
       constexpr uint8_t expectedId = 2;
       constexpr uint16_t expectedLevel = 750;
       constexpr uint8_t expectedFlags = 0x05;

       auto bytes = encodeCommand(expectedId, expectedLevel, expectedFlags);
       if (!bytes) {
           return std::unexpected(bytes.error());
       }

       auto id = MessageParser::convertByteType(*bytes, CommandFields::id);
       auto level = MessageParser::convertByteType(*bytes, CommandFields::level);
       auto flags = MessageParser::convertByteType(*bytes, CommandFields::flags);
       if (!id) return std::unexpected(id.error());
       if (!level) return std::unexpected(level.error());
       if (!flags) return std::unexpected(flags.error());

       if (*id != expectedId || *level != expectedLevel || *flags != expectedFlags) {
           return std::unexpected(FieldRanges::ParseError::ValueNotExist);
       }
       return {};
   }

If a value is outside its configured range, ``encodeCommand`` returns the
corresponding parse error instead of producing an invalid command.

Protocol Error-Handling Demo
----------------------------

This example separates framing failures (size or checksum) from payload validation
failures (range), and prints the resulting error for each input.

.. code-block:: cpp

   #include "MessageParser.h"

   #include <array>
   #include <cstdint>
   #include <expected>
   #include <iostream>
   #include <span>

   using CheckedFrame = MessageParser::FrameDefinition<0xA5, 0x5A, 8, true>;

   static constexpr auto measuredValue = FieldConfiguration<0, uint8_t,
       FieldRanges::MinMaxRange{.min = uint8_t{1}, .max = uint8_t{10}}>{};

   std::expected<uint8_t, FieldRanges::ParseFailure>
   parseMeasuredFrame(std::span<const uint8_t> bytes) {
       auto payload = MessageParser::parseFrameDetailed<CheckedFrame>(bytes);
       if (!payload) {
           return std::unexpected(payload.error());
       }

       auto value = MessageParser::convertByteType(*payload, measuredValue);
       if (!value) {
           return std::unexpected(FieldRanges::ParseFailure{
               .code = value.error(), .byteOffset = 2});
       }
       return *value;
   }

   void reportFrame(std::span<const uint8_t> bytes) {
       auto value = parseMeasuredFrame(bytes);
       if (!value) {
           std::cout << FieldRanges::to_string(value.error().code)
                     << " at byte " << value.error().byteOffset << '\n';
           return;
       }
       std::cout << "Measurement: " << unsigned(*value) << '\n';
   }

   void demonstrateFrameErrors() {
       const auto valid = MessageParser::buildFrame<CheckedFrame>(
           std::array<uint8_t, 1>{5});
       const auto outOfRange = MessageParser::buildFrame<CheckedFrame>(
           std::array<uint8_t, 1>{42});

       auto badChecksum = valid;
       badChecksum[3] ^= 0xFF;
       const auto truncated = std::span<const uint8_t>{valid}.first(valid.size() - 1);

       reportFrame(valid);       // Valid frame and in-range value
       reportFrame(outOfRange);  // Payload value is above the configured range
       reportFrame(badChecksum); // CRC-8 mismatch
       reportFrame(truncated);   // Incomplete frame
   }

The range error comes from ``convertByteType`` after the frame is verified. Frame
validation returns ``ParseFailure``, which includes the error code and the relevant
byte offset.
