#include "Core/Common/StateArchive.hpp"
#include <cstring>
#include <stdexcept>
#include <utility>

StateArchive::StateArchive() : loading(false) {}

StateArchive::StateArchive(std::vector<uint8_t> state) : loading(true), stateBytes(std::move(state)) {}

void StateArchive::writeUnsigned(uint64_t value, size_t bytes)
{
    for (size_t byteIndex = 0; byteIndex < bytes; byteIndex++) stateBytes.push_back(static_cast<uint8_t>(value >> (8 * byteIndex)));
}

uint64_t StateArchive::readUnsigned(size_t bytes)
{
    if (stateBytes.size() - offset < bytes) throw std::runtime_error("The save state is cut short");
    uint64_t value = 0;
    for (size_t byteIndex = 0; byteIndex < bytes; byteIndex++) value |= static_cast<uint64_t>(stateBytes[offset + byteIndex]) << (8 * byteIndex);
    offset += bytes;
    return value;
}

void StateArchive::value(bool &field)
{
    uint8_t storedByte = field ? 1 : 0;
    value(storedByte);
    field = storedByte != 0;
}

// Stored as its IEEE 754 bits
void StateArchive::value(double &field)
{
    static_assert(sizeof(double) == sizeof(uint64_t));
    uint64_t bits = 0;
    std::memcpy(&bits, &field, sizeof(bits));
    value(bits);
    std::memcpy(&field, &bits, sizeof(bits));
}

void StateArchive::value(ByteRegister &field)
{
    uint8_t registerValue = field.getValue();
    value(registerValue);
    if (loading) field.set(registerValue);
}

void StateArchive::value(WordRegister &field)
{
    uint16_t registerValue = field.getValue();
    value(registerValue);
    if (loading) field.set(registerValue);
}

void StateArchive::checkSize(size_t loadedSize, size_t expectedSize)
{
    if (loadedSize != expectedSize) throw std::runtime_error("The save state doesn't match this game's hardware");
}
