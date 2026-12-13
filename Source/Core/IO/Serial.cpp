#include "Core/IO/Serial.hpp"
#include "Core/Common/Common.hpp"
#include "Core/Common/StateArchive.hpp"
#include "Core/Emulator.hpp"
#include "Core/IO/LinkCable.hpp"

SerialDelivery::SerialDelivery(uint64_t time, uint8_t byte) :
    time(time),
    byte(byte)
{}

void SerialDelivery::serialize(StateArchive &archive)
{
    archive.value(time);
    archive.value(byte);
}

Serial::Serial(Emulator &emulator) :
    emulator(emulator)
{}

// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#ff01--sb-serial-transfer-data
uint8_t Serial::read() const
{
    return serialData;
}

// Before a transfer, SB holds the next byte that will go out
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#ff01--sb-serial-transfer-data
void Serial::write(const uint8_t byte)
{
    serialData = byte;
}

// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#ff02--sc-serial-transfer-control
uint8_t Serial::readControl() const
{
    const uint8_t used = emulator.cgbMode ? io::SERIAL_CONTROL_BITS_CGB : io::SERIAL_CONTROL_BITS;
    return static_cast<uint8_t>(~used | (control & used));
}

// Starts a transfer, as the master ($81, internal clock) or the slave ($80,
// external clock). The slave then waits for the master, however long it takes.
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#ff02--sc-serial-transfer-control
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#external-clock
void Serial::writeControl(const uint8_t byte)
{
    control = byte & (emulator.cgbMode ? io::SERIAL_CONTROL_BITS_CGB : io::SERIAL_CONTROL_BITS);

    // Setting bit 7 starts a transfer of SB; clearing it stops one
    bitsRemaining = checkBit(control, io::SERIAL_TRANSFER_START_BIT) ? io::SERIAL_BITS_PER_TRANSFER : 0;

    // Keep each byte sent, for the frontend to show. Test ROMs (such as
    // Blargg's) report their results by sending text this way.
    if (bitsRemaining) sentBytes.push_back(serialData);

    // The other Game Boy's byte is asked for now, and shifted in bit by bit
    // as the transfer's clocks pass
    if (bitsRemaining && internalClock())
    {
        receivedByte = io::SERIAL_DISCONNECTED_BYTE;
        if (cable)
        {
            cable->setClock(emulator.linkClock);
            cable->beginTransfer(serialData, transferDuration());
        }
    }
}

std::vector<uint8_t> Serial::takeSentBytes()
{
    std::vector<uint8_t> bytes;
    bytes.swap(sentBytes);
    return bytes;
}

void Serial::serialize(StateArchive &archive)
{
    archive.value(serialData);
    archive.value(control);
    archive.value(bitsRemaining);
    archive.value(receivedByte);
    archive.value(deliveryPending);
    archive.value(delivery);
}

// SC bit 0: 1 is the internal clock (master), 0 the external (slave)
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#ff02--sc-serial-transfer-control
bool Serial::internalClock() const
{
    return checkBit(control, io::SERIAL_CLOCK_SELECT_BIT);
}

uint8_t Serial::clockCounterBit() const
{
    const bool fastClock = emulator.cgbMode && checkBit(control, io::SERIAL_CLOCK_SPEED_BIT);
    return fastClock ? io::SERIAL_FAST_CLOCK_COUNTER_BIT : io::SERIAL_CLOCK_COUNTER_BIT;
}

// How long a transfer's 8 bits take, in clocks of the 4.194304 MHz system clock:
//
//   normal speed, normal clock    8192 Hz   4096
//   double speed, normal clock   16384 Hz   2048
//   normal speed, fast clock    262144 Hz    128
//   double speed, fast clock    524288 Hz     64
//
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#internal-clock
uint32_t Serial::transferDuration() const
{
    // The clock falls once each time the counter passes 2^(bit + 1)
    const uint32_t cycles = static_cast<uint32_t>(io::SERIAL_BITS_PER_TRANSFER) << (clockCounterBit() + 1);
    return emulator.doubleSpeed ? cycles / 2 : cycles;
}

void Serial::connectCable(LinkCable *newCable)
{
    cable = newCable;
}

// Runs between instructions while a cable is connected. As the master, it
// picks up the slave's byte. As the slave, it answers the master's transfers
// and finishes them once their 8 bits have arrived.
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#external-clock
void Serial::pollCable()
{
    if (!cable) return;
    cable->setClock(emulator.linkClock);

    // Left as it is if there is no reply
    cable->tryToGetReply(receivedByte);
    if (deliveryPending && delivery.isDue(emulator.linkClock)) deliver();

    IncomingTransfer incoming;
    if (cable->tryToGetIncoming(incoming))
    {
        // Normally the last byte arrived long ago
        if (deliveryPending) deliver();
        // Only a game waiting on the external clock takes part: the slave has
        // to set SC bit 7 before the master starts. Pan Docs says that a slave
        // that hasn't loaded its next byte sends the last one again. A slave
        // whose port isn't enabled at all answers $FF here, as if unplugged,
        // which is a simplification.
        // https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#ff02--sc-serial-transfer-control
        // https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#delays-and-synchronization
        const bool armed = checkBit(control, io::SERIAL_TRANSFER_START_BIT) && !internalClock();
        cable->answer(incoming, armed ? serialData : io::SERIAL_DISCONNECTED_BYTE, armed);
        if (armed)
        {
            deliveryPending = true;
            delivery = SerialDelivery(emulator.linkClock + incoming.getDuration(), incoming.getByte());
        }
    }
}

// The other Game Boy clocked all 8 bits of an externally clocked transfer, so
// it ends like one on the internal clock: SC bit 7 clears and the serial
// interrupt is requested.
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#ff02--sc-serial-transfer-control
// https://gbdev.io/pandocs/Interrupt_Sources.html#int-58--serial-interrupt
void Serial::deliver()
{
    deliveryPending = false;
    // The game may have stopped waiting in the meantime
    if (!checkBit(control, io::SERIAL_TRANSFER_START_BIT) || internalClock()) return;
    serialData = delivery.getByte();
    bitsRemaining = 0;
    control = setBitTo(control, io::SERIAL_TRANSFER_START_BIT, false);
    emulator.cpu.interruptFlag.setBitTo(cpu::INTERRUPT_SERIAL_BIT, true);
}

// Each internal clock shifts SB left by one bit, and the other Game Boy's
// byte in, highest bit first. With no cable, the bit shifted in is 1, so a
// transfer receives $FF. After 8 bits SC bit 7 clears and the serial interrupt
// is requested. An externally clocked transfer ends in deliver(), or never
// with no cable.
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#ff01--sb-serial-transfer-data
// https://gbdev.io/pandocs/Interrupt_Sources.html#int-58--serial-interrupt
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#timeouts
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#disconnects
void Serial::clock()
{
    if (!bitsRemaining || !internalClock()) return;
    serialData = static_cast<uint8_t>(serialData << 1 | receivedByte >> 7);
    receivedByte = static_cast<uint8_t>(receivedByte << 1 | 1);
    if (--bitsRemaining) return;
    control = setBitTo(control, io::SERIAL_TRANSFER_START_BIT, false);
    emulator.cpu.interruptFlag.setBitTo(cpu::INTERRUPT_SERIAL_BIT, true);
}
