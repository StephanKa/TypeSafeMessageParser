Getting Started
===============

Requirements
------------

- **C++23** compiler:
  - CI-tested: GCC 14/15, Clang 18/19, and MSVC 2022
  - Additional presets: Clang 20/21 and MSVC 2019
- **CMake** ≥ 3.21
- **Conan 2** is used for building the repository itself; consuming the installed
  header-only package does not require Conan.

Installation
------------

TypeSafeMessageParser is a header-only library. There are three ways to use it:

**Option 1: Single amalgamated header (easiest)**

Generate or download the single-header version and drop it into your project:

.. code-block:: bash

   # Build the single-header target
   cmake --build --preset build-unixlike-clang-20-release --target single_header

This produces ``single_include/MessageParser.h`` — a self-contained file with no
external dependencies beyond the C++23 standard library.

**Option 2: Copy the modular headers**

Copy all headers in ``src/include/`` into your project's include path. The
``MessageParser.h`` umbrella includes all modules; individual headers such as
``Codec.h``, ``Crc.h``, ``Frame.h``, and ``Registry.h`` can also be included directly.

**Option 3: CMake FetchContent**

.. code-block:: cmake

   include(FetchContent)
   FetchContent_Declare(
       TypeSafeMessageParser
       GIT_REPOSITORY https://github.com/StephanKa/TypeSafeMessageParser.git
       GIT_TAG main
   )
   set(ENABLE_CONAN_PROVIDER OFF CACHE BOOL "" FORCE)
   set(BUILD_EXAMPLE OFF CACHE BOOL "" FORCE)
   set(ENABLE_TESTING OFF CACHE BOOL "" FORCE)
   FetchContent_MakeAvailable(TypeSafeMessageParser)

   target_link_libraries(your_target PRIVATE TypeSafeMessageParser::TypeSafeMessageParser)

**Option 4: Install and find_package**

.. code-block:: bash

   cmake -S . -B build-package -DBUILD_EXAMPLE=OFF -DENABLE_TESTING=OFF -DENABLE_CONAN_PROVIDER=OFF
   cmake --build build-package
   cmake --install build-package --prefix /path/to/install

Then use the exported target from a consumer project:

.. code-block:: cmake

   find_package(TypeSafeMessageParser CONFIG REQUIRED)
   target_link_libraries(your_target PRIVATE TypeSafeMessageParser::TypeSafeMessageParser)

The project also provides a vcpkg overlay port under ``ports/typesafemessageparser``:

.. code-block:: bash

   vcpkg install typesafemessageparser --overlay-ports=/path/to/TypeSafeMessageParser/ports

Building from Source
--------------------

1. **Install dependencies** via Conan:

   .. code-block:: bash

      conan install . --build=missing

2. **Configure** with a CMake preset:

   .. code-block:: bash

      cmake --preset unixlike-clang-20-debug

3. **Build**:

   .. code-block:: bash

      cmake --build --preset build-unixlike-clang-20-debug

4. **Test**:

   .. code-block:: bash

      ctest --preset test-unixlike-clang-20-debug

Quick Example
-------------

.. code-block:: cpp

   #include "MessageParser.h"
   #include <array>
   #include <cstdint>
   #include <span>

   enum class Status : uint8_t { Ok = 0, Warning = 1, Error = 2 };

   struct MyFields {
       static constexpr auto status = FieldConfiguration<0, Status>{};
       static constexpr auto counter = FieldConfiguration<1, uint16_t,
           FieldRanges::MinMaxRange<uint16_t>{0, 10000}>{};
   };

   int main() {
       constexpr std::array<uint8_t, 3> msg = { 0x01, 0x03, 0xE8 };

       // Parse from std::array
       constexpr auto result = MessageParser::convertByteType(msg, MyFields::counter);
       static_assert(result.has_value());
       static_assert(*result == 1000);

       // Also works with std::span (for runtime buffers)
       std::span<const uint8_t> buffer = msg;
       auto runtime_result = MessageParser::convertByteType(buffer, MyFields::counter);
       assert(runtime_result.has_value());
   }

Using ``std::span``
^^^^^^^^^^^^^^^^^^^

All parsing functions accept both ``std::array`` and ``std::span<const uint8_t>``.
Use ``std::span`` when working with dynamic buffers (network packets, serial data, DMA):

.. code-block:: cpp

   void processPacket(std::span<const uint8_t> data) {
       auto field = MessageParser::convertByteType(data, MyFields::counter);
       if (field.has_value()) {
           // use *field
       }
   }
