#pragma once

#include "Core/Common/Register.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <vector>

namespace state_archive
{
    // The integer an enum is stored as, or the integer itself
    template<typename T, bool = std::is_enum_v<T>>
    class Integer
    {
        public:
            using type = T;
    };

    template<typename T>
    class Integer<T, true>
    {
        public:
            using type = std::underlying_type_t<T>;
    };
}

// Saves or loads a save state. Each part of the emulator has one serialize()
// that hands its fields to value() in a fixed order. Saving, value() appends
// them; loading, it reads them back in the same order. One function for
// both directions keeps the two from drifting apart.
//
// Numbers are stored little endian, whatever the machine, so a state saved
// on one computer loads on another.
class StateArchive
{
    private:
        bool loading;
        std::vector<uint8_t> stateBytes;
        size_t offset = 0;

        void writeUnsigned(uint64_t value, size_t bytes);
        // Throws std::runtime_error past the end of the data
        uint64_t readUnsigned(size_t bytes);

    public:
        // An archive to save into
        StateArchive();
        // An archive to load from a saved state
        explicit StateArchive(std::vector<uint8_t> state);

        bool isLoading() const { return loading; }
        // What was saved
        const std::vector<uint8_t> &getData() const { return stateBytes; }
        // Whether loading has read all of the state
        bool atEnd() const { return offset == stateBytes.size(); }

        // Integers and enums
        template<typename T, std::enable_if_t<std::is_integral_v<T> || std::is_enum_v<T>, int> = 0>
        void value(T &field)
        {
            using Stored = typename state_archive::Integer<T>::type;
            using Unsigned = std::make_unsigned_t<Stored>;
            if (loading) field = static_cast<T>(static_cast<Stored>(static_cast<Unsigned>(readUnsigned(sizeof(T)))));
            else writeUnsigned(static_cast<Unsigned>(static_cast<Stored>(field)), sizeof(T));
        }

        void value(bool &field);
        void value(double &field);
        void value(ByteRegister &field);
        void value(WordRegister &field);

        // Anything with its own serialize()
        template<typename T>
        auto value(T &object) -> decltype(object.serialize(*this), void())
        {
            object.serialize(*this);
        }

        template<typename T, size_t N>
        void value(std::array<T, N> &array)
        {
            for (T &element : array) value(element);
        }

        // A vector's size is set by the game (its RAM, for one), so loading
        // only accepts a state whose vector is the same size. Throws
        // std::runtime_error if it isn't.
        template<typename T>
        void value(std::vector<T> &vector)
        {
            uint32_t size = static_cast<uint32_t>(vector.size());
            value(size);
            checkSize(size, vector.size());
            for (T &element : vector) value(element);
        }

        // Throws std::runtime_error if a loaded size isn't the expected one
        static void checkSize(size_t loadedSize, size_t expectedSize);
};
