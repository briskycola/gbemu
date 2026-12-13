#include "Core/Emulator.hpp"
#include "Core/IO/LinkCable.hpp"
#include "Core/Memory/IORegisters.hpp"
#include "Core/Cartridge/CartridgeMetadata.hpp"
#include "Core/Common/StateArchive.hpp"
#include <algorithm>
#include <stdexcept>
#include <string>

Console Emulator::consoleFor(const std::vector<uint8_t> &cartridgeData, HardwareModel model)
{
    switch (model)
    {
        case HardwareModel::GameBoy: return Console::GameBoy;
        case HardwareModel::GameBoyColor: return Console::GameBoyColor;
        case HardwareModel::SuperGameBoy: return Console::SuperGameBoy;
        case HardwareModel::Automatic: break;
    }
    const std::unique_ptr<CartridgeInfo> cartridgeInfo = getInfo(cartridgeData);
    if (cartridgeInfo->supportsCGB) return Console::GameBoyColor;
    return cartridgeInfo->supportsSGB ? Console::SuperGameBoy : Console::GameBoy;
}

uint32_t Emulator::clockRate() const
{
    return sgbMode ? common::SGB_CLOCK_RATE : common::GAMEBOY_CLOCK_RATE;
}

Emulator::Emulator(const std::vector<uint8_t> &cartridgeData, const std::vector<uint8_t> &saveData,
                   const std::vector<uint8_t> &bootROM, HardwareModel model) :
    cartridge(getCartridge(cartridgeData, saveData)),
    cgbHardware(consoleFor(cartridgeData, model) == Console::GameBoyColor),
    // The boot ROM runs in CGB Mode. As it hands over it sets KEY0, which
    // leaves CGB Mode on for Game Boy Color games and turns it off for the
    // rest (MMU, BANK writes).
    cgbMode(cgbHardware),
    sgbMode(consoleFor(cartridgeData, model) == Console::SuperGameBoy),
    cpu(*this),
    mmu(*this),
    timer(*this),
    serial(*this),
    input(*this),
    ppu(*this),
    apu()
{
    // Every start runs a real boot ROM from address 0, which sets up the
    // hardware and then hands control to the cartridge at $0100
    const size_t expectedSize = cgbHardware ? mmu::CGB_BOOT_ROM_SIZE : mmu::DMG_BOOT_ROM_SIZE;
    if (bootROM.size() != expectedSize)
    {
        throw std::runtime_error(std::string(cgbHardware ? "The Game Boy Color" : "The Game Boy")
            + " boot ROM must be exactly " + std::to_string(expectedSize) + " bytes, but it is "
            + std::to_string(bootROM.size()) + " bytes");
    }
    mmu.loadBootROM(bootROM);
    apu.setCGBMode(cgbHardware);
    apu.setClockRate(clockRate());
}

std::vector<uint8_t> Emulator::getSaveData() const
{
    return cartridge->saveData();
}

std::vector<int16_t> Emulator::takeAudioSamples()
{
    return apu.takeSamples();
}

std::vector<uint8_t> Emulator::takeSerialOutput()
{
    return serial.takeSentBytes();
}

void Emulator::tick()
{
    // Bus accesses already advanced the system by one machine cycle each
    // while the instruction ran; advance the rest (internal cycles) now.
    const Cycles machineCycles = cpu.tick();

    // In STOP mode the system clock is halted, so nothing else runs. Time
    // still passes for the frame budget so the frontend stays responsive.
    // https://gbdev.io/pandocs/Reducing_Power_Consumption.html#using-the-stop-instruction
    if (cpu.stopped())
    {
        elapsedCycles += machineCycles.cycles * common::T_CYCLES_PER_M_CYCLE;
        // Time on the cable passes too, so the other Game Boy isn't held up
        // https://gbdev.io/pandocs/Reducing_Power_Consumption.html#using-the-stop-instruction
        linkClock += machineCycles.cycles * common::T_CYCLES_PER_M_CYCLE / (doubleSpeed ? 2 : 1);
        return;
    }

    const uint32_t alreadyAdvanced = cpu.takeBusCycles();
    if (machineCycles.cycles > alreadyAdvanced) advance(machineCycles.cycles - alreadyAdvanced);
}

void Emulator::advance(const uint32_t mCycles)
{
    const Cycles machineCycles{ mCycles };
    const Cycles clockCycles{ machineCycles.cycles * common::T_CYCLES_PER_M_CYCLE }; // T-cycles

    elapsedCycles += clockCycles.cycles;

    // The cartridge's own hardware, like the MBC3 clock, runs in real time,
    // so it sees half as many clocks per CPU cycle in double speed, and on
    // the faster Super Game Boy clock as many as a Game Boy would in that time
    const uint32_t clocks = doubleSpeed ? clockCycles.cycles / 2 : clockCycles.cycles;
    linkClock += clocks;
    if (sgbMode)
    {
        const uint64_t scaled = static_cast<uint64_t>(clocks) * common::GAMEBOY_CLOCK_RATE + cartridgeClockRemainder;
        cartridgeClockRemainder = static_cast<uint32_t>(scaled % common::SGB_CLOCK_RATE);
        cartridge->tick(static_cast<uint32_t>(scaled / common::SGB_CLOCK_RATE));
    }
    else
    {
        cartridge->tick(clocks);
    }

    // OAM DMA runs at CPU speed, one byte per machine cycle
    mmu.tickOAMDMA(machineCycles.cycles);

    // In double speed mode the CPU and timer run twice as fast,
    // but the PPU and APU keep their normal speed.
    ppu.tick(Cycles(doubleSpeed ? clockCycles.cycles / 2 : clockCycles.cycles));

    // While the CPU waits after a speed switch, DIV doesn't tick (and so
    // neither do the things it clocks)
    // https://gbdev.io/pandocs/CGB_Registers.html#ff4d--key1spd-cgb-mode-only-prepare-speed-switch
    if (speedSwitchPause > 0) speedSwitchPause -= std::min(speedSwitchPause, machineCycles.cycles);
    else timer.tick(clockCycles.cycles);
    apu.tick(doubleSpeed ? clockCycles.cycles / 2 : clockCycles.cycles);
}

void Emulator::connectLinkCable(LinkCable *cable)
{
    if (sgbMode) return;
    linkCable = cable;
    serial.connectCable(cable);
}

// Runs one frame, or the rest of one. Where a transfer has to wait for the
// other Game Boy, or the debugger pauses, this returns in the middle of the
// frame rather than block the window, and the next call goes on from the same
// instruction. The members
// frameInProgress, frameDrawn, frameStartCycles and frameBudget remember where.
//
// The cable is looked at between instructions. The write to SC that starts a
// transfer is the last thing its instruction does, and the first bit is clocked
// later, so waiting for the reply there changes nothing the game can see.
// https://gbdev.io/pandocs/Serial_Data_Transfer_(Link_Cable).html#ff02--sc-serial-transfer-control
void Emulator::frameFinished(const FrameBuffer &frame)
{
    frameListener->frameFinished(frame);
    frameDrawn = true;
}

RunResult Emulator::runFrame(VBlankListener &listener)
{
    frameListener = &listener;

    // When the LCD is off the PPU never reaches VBlank,
    // so cap the loop at one frame's worth of cycles
    // (twice as many CPU cycles in double speed mode).
    if (!frameInProgress)
    {
        frameInProgress = true;
        frameDrawn = false;
        frameStartCycles = elapsedCycles;
        frameBudget = ppu::CLOCKS_PER_FRAME * (doubleSpeed ? 2 : 1);
    }

    while (!frameDrawn && elapsedCycles - frameStartCycles < frameBudget)
    {
        if (linkCable)
        {
            serial.pollCable();
            if (linkCable->takeAnswered()) return RunResult::LinkAnswered;
            if (linkCable->waitingForReply() || linkCable->tooFarAhead()) return RunResult::WaitingForLink;
        }
        tick();
        if (cpu.takePause()) return RunResult::Paused;
    }
    frameInProgress = false;
    return RunResult::FrameDone;
}

CPUState Emulator::getCPUState() const
{
    return cpu.getState();
}

void Emulator::setCPUState(const CPUState &state)
{
    cpu.setState(state);
}

uint32_t Emulator::bankAt(uint16_t address) const
{
    if (address <= mmu::CARTRIDGE_ROM_ADDRESS_END) return cartridge->mappedROMBank(address);
    if (address >= mmu::VRAM_ADDRESS_START && address <= mmu::VRAM_ADDRESS_END) return ppu.getVRAMBank();
    // Work RAM's switchable half, and the echo of it
    const uint16_t switchableWorkRAM = mmu::WRAM_ADDRESS_START + mmu::WRAM_BANK_SIZE;
    const uint16_t switchableEcho = mmu::ECHO_RAM_ADDRESS_START + mmu::WRAM_BANK_SIZE;
    if ((address >= switchableWorkRAM && address <= mmu::WRAM_ADDRESS_END) ||
        (address >= switchableEcho && address <= mmu::ECHO_RAM_ADDRESS_END))
        return mmu.getWorkRAMBank();
    return 0;
}

bool Emulator::bootROMAt(uint16_t address) const
{
    return mmu.bootROMCovers(address);
}

uint8_t Emulator::peek(uint16_t address) const
{
    return mmu.read(address, true);
}

void Emulator::poke(uint16_t address, uint8_t value)
{
    mmu.write(address, value, true);
}

void Emulator::buttonPressed(GBButton button)
{
    input.buttonPressed(button);
}

void Emulator::buttonReleased(GBButton button)
{
    input.buttonReleased(button);
}

Console Emulator::runningConsole() const
{
    if (cgbHardware) return Console::GameBoyColor;
    return sgbMode ? Console::SuperGameBoy : Console::GameBoy;
}

// The consoles' names, for the errors
static std::string consoleName(Console console)
{
    switch (console)
    {
        case Console::GameBoy: return "Game Boy";
        case Console::SuperGameBoy: return "Super Game Boy";
        case Console::GameBoyColor: return "Game Boy Color";
    }
    return "another console";
}

void Emulator::serializeHeader(StateArchive &archive)
{
    std::array<uint8_t, savestate::MAGIC.size()> magic = savestate::MAGIC;
    archive.value(magic);
    if (magic != savestate::MAGIC) throw std::runtime_error("This isn't a bitrex save state");

    uint32_t version = savestate::VERSION;
    archive.value(version);
    if (version != savestate::VERSION)
        throw std::runtime_error("This save state was made by a different version of bitrex, which this one can't load");

    uint32_t checksum = cartridge->romChecksum();
    archive.value(checksum);
    if (checksum != cartridge->romChecksum()) throw std::runtime_error("This save state is from a different game");

    Console console = runningConsole();
    archive.value(console);
    if (console != runningConsole())
    {
        throw std::runtime_error("This save state was made on the " + consoleName(console) +
            ", but the game is running on the " + consoleName(runningConsole()) +
            ". Choose the " + consoleName(console) + " in Settings and reset the game to load it.");
    }
}

// Everything but the boot ROM, which comes from the user's own file, the
// cartridge's ROM, which the checksum matches, and the frontend's own things:
// callbacks, the link cable, the debugger and the buttons held
void Emulator::serializeConsole(StateArchive &archive)
{
    archive.value(elapsedCycles);
    archive.value(linkClock);
    archive.value(dmaCyclesRemaining);
    archive.value(cgbMode);
    archive.value(doubleSpeed);
    archive.value(speedSwitchPrepared);
    archive.value(speedSwitchPause);
    archive.value(cartridgeClockRemainder);
    cpu.serialize(archive);
    mmu.serialize(archive);
    timer.serialize(archive);
    serial.serialize(archive);
    input.serialize(archive);
    ppu.serialize(archive);
    apu.serialize(archive);
    if (sgbMode) sgb.serialize(archive);
    cartridge->serialize(archive);
}

std::vector<uint8_t> Emulator::saveState()
{
    if (frameInProgress) throw std::logic_error("A save state can only be made between frames");
    StateArchive archive;
    serializeHeader(archive);
    serializeConsole(archive);
    return archive.getData();
}

// Loading stops partway if the state turns out to be damaged, so the game is
// saved first and put back if that happens
void Emulator::loadState(const std::vector<uint8_t> &state)
{
    if (frameInProgress) throw std::logic_error("A save state can only be loaded between frames");
    StateArchive archive(state);
    serializeHeader(archive);

    const std::vector<uint8_t> stateBeforeLoading = saveState();
    try
    {
        serializeConsole(archive);
        if (!archive.atEnd()) throw std::runtime_error("The save state has more in it than bitrex expects");
    }
    catch (const std::runtime_error &)
    {
        StateArchive restore(stateBeforeLoading);
        serializeHeader(restore);
        serializeConsole(restore);
        throw;
    }
}

const FrameBuffer &Emulator::currentFrame()
{
    if (sgbMode && sgb.hasBorder()) return sgb.compose(ppu.getFrame());
    return ppu.getFrame();
}
