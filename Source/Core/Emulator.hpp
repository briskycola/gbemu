#pragma once

#include "Core/CPU/CPU.hpp"
#include "Core/Cartridge/Cartridge.hpp"
#include "Core/Memory/MMU.hpp"
#include "Core/IO/Timer.hpp"
#include "Core/IO/Serial.hpp"
#include "Core/IO/Input.hpp"
#include "Core/Video/PPU.hpp"
#include "Core/Audio/APU.hpp"
#include "Core/SGB/SGB.hpp"
#include "Core/Debug/DebugHooks.hpp"
#include <array>
#include <memory>

class StateArchive;

// A save state file is MAGIC, the VERSION of the format, a checksum of the
// ROM, the console, and then the console's parts, each as its serialize()
// lists it. A change to any of them makes a new VERSION.
namespace savestate
{
    static constexpr std::array<uint8_t, 8> MAGIC = {'b', 'i', 't', 'r', 'e', 'x', 'S', 'S'};
    static constexpr uint32_t VERSION = 1;
}

// Which console to emulate. Automatic runs Game Boy Color games as a Game Boy
// Color, Super Game Boy games on a Super Game Boy and everything else as a
// Game Boy; GameBoy always emulates the original Game Boy (DMG), even for
// games that support the Game Boy Color; GameBoyColor always emulates the
// Game Boy Color, which runs Game Boy games in its DMG compatibility mode;
// SuperGameBoy runs every Game Boy game on a Super Game Boy.
// https://gbdev.io/pandocs/CGB_Registers.html#ff4c--key0sys-cgb-mode-only-cpu-mode-select
enum class HardwareModel
{
    Automatic,
    GameBoy,
    GameBoyColor,
    SuperGameBoy,
};

// The console a game ends up running on, which decides its boot ROM
enum class Console
{
    GameBoy,
    SuperGameBoy,
    GameBoyColor,
};

// Why Emulator::runFrame() returned
enum class RunResult
{
    FrameDone,
    // Waiting for the other Game Boy. Call it again, for the same frame, later.
    WaitingForLink,
    // A link cable transfer was answered. Send the answer, then call it again.
    LinkAnswered,
    // The debugger paused before an instruction. Calling it again goes on
    // from there.
    Paused,
};

// Is given each frame as the PPU finishes it, at the start of VBlank
class VBlankListener
{
    public:
        virtual ~VBlankListener() = default;
        virtual void frameFinished(const FrameBuffer &frame) = 0;
};

class Emulator
{
    private:
        std::shared_ptr<Cartridge> cartridge;
        uint32_t elapsedCycles = 0;
        // Clocks of the 4.194304 MHz system clock since the start, which
        // double speed doesn't change. It times the link cable, whose two
        // Game Boys may run at different speeds.
        // https://gbdev.io/pandocs/CGB_Registers.html#ff4d--spd-cgb-mode-only-prepare-speed-switch
        uint64_t linkClock = 0;
        LinkCable *linkCable = nullptr;
        DebugHooks *debugHooks = nullptr;
        // Is given the frames of the runFrame() call in progress
        VBlankListener *frameListener = nullptr;
        // The frame being run, which a link cable can interrupt
        bool frameInProgress = false;
        bool frameDrawn = false;
        uint32_t frameStartCycles = 0;
        uint32_t frameBudget = 0;
        // VRAM DMA (both general-purpose and HBlank blocks) stalls the CPU for
        // this many machine cycles; the PPU and everything else keep running
        // https://gbdev.io/pandocs/VDMA.html#transfer-timings
        uint16_t dmaCyclesRemaining = 0;
        // Running on Game Boy Color hardware, and whether its CGB features are
        // unlocked (CGB Mode). A Game Boy game on the Game Boy Color runs in
        // DMG compatibility mode, with cgbHardware set and cgbMode clear.
        // https://gbdev.io/pandocs/CGB_Registers.html#unlocking-cgb-functions
        bool cgbHardware = false;
        bool cgbMode = false;
        bool doubleSpeed = false;
        bool speedSwitchPrepared = false;
        uint32_t speedSwitchPause = 0; // Machine cycles the CPU still waits after a speed switch
        // Running on a Super Game Boy (whether or not the game unlocks its functions)
        bool sgbMode = false;
        uint32_t cartridgeClockRemainder = 0; // Keeps cartridge clocks in real time on the SGB
        SGB sgb;

        friend class CPU;
        CPU cpu;

        friend class MMU;
        MMU mmu;

        friend class Timer;
        Timer timer;

        friend class Serial;
        Serial serial;

        friend class Input;
        Input input;

        friend class PPU;
        PPU ppu;

        friend class APU;
        APU apu;

        void tick();

        // Runs everything but the CPU (DMA, PPU, timer, APU) for some machine cycles
        void advance(uint32_t mCycles);

        // The PPU finished a frame: passes it on to the listener
        void frameFinished(const FrameBuffer &frame);

        // The console the game is running on
        Console runningConsole() const;
        // Saves or loads the save state's header. Loading throws
        // std::runtime_error if the state isn't for this game and console.
        void serializeHeader(StateArchive &archive);
        // Saves or loads everything after the header
        void serializeConsole(StateArchive &archive);
    public:
        // Runs the boot ROM of console() first: the Game Boy Color one is 2304
        // bytes, the Game Boy and Super Game Boy ones 256. Throws if the boot ROM
        // is the wrong size.
        Emulator(const std::vector<uint8_t> &cartridgeData, const std::vector<uint8_t> &saveData,
                 const std::vector<uint8_t> &bootROM, HardwareModel model);

        // The console a ROM runs on with the given model, and so its boot ROM
        static Console consoleFor(const std::vector<uint8_t> &cartridgeData, HardwareModel model);

        // Clocks per second of the emulated console
        uint32_t clockRate() const;

        // What the cartridge's battery keeps (RAM, and the MBC3 clock); empty
        // for cartridges without a battery
        std::vector<uint8_t> getSaveData() const;
        // The cartridge's RAM alone, which only changes when the game writes
        // to it. The clock in getSaveData() changes all the time.
        const std::vector<uint8_t> &getCartridgeRAM() const { return cartridge->getCartridgeRAM(); }
        // The game's cartridge header: its title, controller and sizes
        const CartridgeInfo &getCartridgeInfo() const { return cartridge->info(); }
        std::vector<int16_t> takeAudioSamples();
        // The bytes the game sent through the serial port since the last call
        std::vector<uint8_t> takeSerialOutput();

        // Plugs in a link cable, or unplugs it (nullptr). The Super Game Boy
        // has no link port, so it ignores this. (Only the Super Game Boy 2 has
        // one, and it isn't emulated: its clock isn't the SGB's fast one.)
        // https://gbdev.io/pandocs/SGB_Functions.html#sgb-clock-speed
        void connectLinkCable(LinkCable *cable);

        // Attaches a debugger, or detaches it (nullptr). See DebugHooks.hpp.
        void attachDebugger(DebugHooks *hooks) { debugHooks = hooks; }

        CPUState getCPUState() const;
        void setCPUState(const CPUState &state);

        // Which bank is at an address now: the ROM bank at $0000-$7FFF, the
        // VRAM bank at $8000-$9FFF and the work RAM bank at $D000-$DFFF (and
        // their echo). Elsewhere there is only one, bank 0. Cartridge RAM
        // banks aren't tracked, so $A000-$BFFF is bank 0 too.
        uint32_t bankAt(uint16_t address) const;
        // Whether the boot ROM, not the cartridge, is at an address now
        bool bootROMAt(uint16_t address) const;

        // Reads a byte the way the CPU would, but even where the PPU or OAM DMA
        // would block it, and without the cycle a read takes. Nothing changes.
        uint8_t peek(uint16_t address) const;
        // Writes a byte the way the CPU would, but even where the PPU or OAM
        // DMA would block it, and without the cycle a write takes. Like a CPU
        // write, it has the write's effects: an address in ROM goes to the
        // cartridge's controller, and a write to an I/O register does what
        // that register does.
        void poke(uint16_t address, uint8_t value);

        // Runs to the end of the frame, or until the link cable or the
        // debugger interrupts it
        RunResult runFrame(VBlankListener &listener);

        void buttonPressed(GBButton button);
        void buttonReleased(GBButton button);

        // Whether runFrame() stopped in the middle of a frame, for the link
        // cable or the debugger. Save states are only made between frames.
        bool inFrame() const { return frameInProgress; }
        // A save state of this moment, which loadState() goes back to. Throws
        // std::logic_error in the middle of a frame.
        std::vector<uint8_t> saveState();
        // Goes back to a save state. Throws std::runtime_error if it is from
        // another game or console, or damaged, and the game carries on as it
        // was. The buttons held stay held. Throws std::logic_error in the
        // middle of a frame.
        void loadState(const std::vector<uint8_t> &state);
        // The last frame drawn, as the screen shows it (with the Super Game
        // Boy's border, if it has one)
        const FrameBuffer &currentFrame();
};
