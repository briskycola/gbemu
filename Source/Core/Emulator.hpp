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
#include <memory>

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
        // Is given the frames of the runFrame() call in progress
        VBlankListener *frameListener = nullptr;
        // Whether the frame runFrame() is running has been drawn
        bool frameDrawn = false;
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
        // The game's cartridge header: its title, controller and sizes
        const CartridgeInfo &getCartridgeInfo() const { return cartridge->info(); }
        std::vector<int16_t> takeAudioSamples();
        // The bytes the game sent through the serial port since the last call
        std::vector<uint8_t> takeSerialOutput();
        void runFrame(VBlankListener &listener);

        void buttonPressed(GBButton button);
        void buttonReleased(GBButton button);
};
