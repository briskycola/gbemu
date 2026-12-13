#pragma once

#include <cstdint>
#include <vector>

// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html

namespace io
{
    // SC: bit 7 requests or reports a transfer, bit 1 picks the CGB's fast
    // clock and bit 0 picks the internal clock. The other bits read as 1
    // (bit 1 too, outside CGB mode).
    // https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#ff02--sc-serial-transfer-control
    static constexpr uint8_t SERIAL_TRANSFER_START_BIT = 7;
    static constexpr uint8_t SERIAL_CLOCK_SPEED_BIT    = 1;
    static constexpr uint8_t SERIAL_CLOCK_SELECT_BIT   = 0;
    static constexpr uint8_t SERIAL_CONTROL_BITS       = 0x81;
    static constexpr uint8_t SERIAL_CONTROL_BITS_CGB   = 0x83;

    // The internal clock shifts one bit each time this system counter bit
    // falls: 8192 Hz, or 262144 Hz with the CGB's fast clock. Double speed
    // runs the counter, and so the clock, twice as fast.
    // https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#internal-clock
    static constexpr uint8_t SERIAL_CLOCK_COUNTER_BIT      = 8;
    static constexpr uint8_t SERIAL_FAST_CLOCK_COUNTER_BIT = 3;

    static constexpr uint8_t SERIAL_BITS_PER_TRANSFER = 8;

    // What a game receives with nobody on the other end: an unconnected input
    // reads as 1, and 8 of those bits make $FF. (The hardware takes up to 20
    // microseconds to get there if unplugged mid-transfer. That isn't emulated.)
    // https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#disconnects
    static constexpr uint8_t SERIAL_DISCONNECTED_BYTE = 0xFF;
}

class Emulator;
class LinkCable;
class StateArchive;

// A byte arriving from the other Game Boy, and when its last bit does. The
// bits in between aren't shown in SB as they are on the hardware.
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#ff01--sb-serial-transfer-data
class SerialDelivery
{
    private:
        uint64_t time = 0; // On Emulator's linkClock
        uint8_t byte = 0;

    public:
        SerialDelivery() = default;
        SerialDelivery(uint64_t time, uint8_t byte);

        uint8_t getByte() const { return byte; }
        // Whether its last bit has arrived by now
        bool isDue(uint64_t now) const { return now >= time; }

        void serialize(StateArchive &archive);
};

// The serial port. Three things move a transfer along:
//
// - writeControl(): the game starts one. On the internal clock the byte goes
//   to the cable at once, and emulation stops until the other one is back.
// - clock(): the system counter clocks the internal clock, one bit at a time.
// - pollCable(): the other Game Boy's transfers arrive. It clocks all 8 bits
//   at once here, when the last would have arrived (the external clock).
//
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#internal-clock
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#external-clock
class Serial
{
    private:
        Emulator &emulator;
        uint8_t serialData = 0;         // SB
        uint8_t control = 0;      // SC
        uint8_t bitsRemaining = 0;
        std::vector<uint8_t> sentBytes; // Sent since the frontend last took them

        LinkCable *cable = nullptr;
        // The byte being shifted in. Without a cable its bits are all 1.
        // https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#disconnects
        uint8_t receivedByte = io::SERIAL_DISCONNECTED_BYTE;
        bool deliveryPending = false;
        SerialDelivery delivery;

        bool internalClock() const;
        uint32_t transferDuration() const;
        void deliver();

    public:
        Serial(Emulator &emulator);

        uint8_t read() const;
        void write(uint8_t byte);
        uint8_t readControl() const;
        void writeControl(uint8_t byte);

        // The system counter bit whose falling edge clocks the next bit
        uint8_t clockCounterBit() const;

        // Called by the Timer on each falling edge of that bit
        void clock();

        // Plugs in a link cable, or unplugs it (nullptr)
        void connectCable(LinkCable *newCable);

        // Exchanges bytes with the cable, between instructions
        void pollCable();

        // The bytes sent since the last call, in order
        std::vector<uint8_t> takeSentBytes();

        // Saves or loads SB, SC and the transfer in progress. The cable and
        // the bytes not yet shown aren't part of the console.
        void serialize(StateArchive &archive);
};
