#pragma once

#include "Fields.h"

#include <cstddef>
#include <tuple>
#include <utility>

namespace MessageParser
{
    // ========================================================================
    // Message ID dispatch registry
    // ========================================================================

    /// A registry entry mapping a message ID to a parse function
    template<typename IdType, IdType Id, typename ParseFunc>
    struct MessageEntry
    {
        static constexpr IdType id{ Id };
        ParseFunc parser;
    };

    /// Compile-time message registry for dispatching by ID
    template<typename IdType, typename... Entries>
    struct MessageRegistry
    {
        std::tuple<Entries...> entries;

        explicit constexpr MessageRegistry(Entries... e) : entries{ e... }
        {}

        /// Dispatch: find entry matching id, invoke its parser on the payload
        template<typename Payload>
        [[nodiscard]] constexpr bool dispatch(IdType id, const Payload &payload) const
        {
            return dispatchImpl(id, payload, std::index_sequence_for<Entries...>{});
        }

      private:
        template<typename Payload, std::size_t... Is>
        [[nodiscard]] constexpr bool dispatchImpl(IdType id, const Payload &payload, std::index_sequence<Is...>) const
        {
            bool found = false;
            ((std::tuple_element_t<Is, std::tuple<Entries...>>::id == id ? (std::get<Is>(entries).parser(payload), found = true, 0) : 0), ...);
            return found;
        }
    };

    template<typename IdType, typename... Entries>
    [[nodiscard]] constexpr auto makeRegistry(Entries... entries)
    {
        return MessageRegistry<IdType, Entries...>{ entries... };
    }

    // ========================================================================
    // Reflection / field iteration
    // ========================================================================

    /// Invoke a callable for each field in a parameter pack
    template<typename Func, typename... Fields>
    constexpr void forEachField(Func &&func, const Fields &...fields)
    {
        (func(fields), ...);
    }

    /// Invoke a callable with index for each field
    template<typename Func, typename... Fields>
    constexpr void forEachFieldIndexed(Func &&func, const Fields &...fields)
    {
        std::size_t idx = 0;
        ((func(idx++, fields)), ...);
    }

    /// Get the number of fields
    template<typename... Fields>
    [[nodiscard]] consteval std::size_t fieldCount() noexcept
    {
        return sizeof...(Fields);
    }

}// namespace MessageParser
