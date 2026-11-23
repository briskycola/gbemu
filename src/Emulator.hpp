#pragma once

#include "CPU.hpp"
#include "Cartridge.hpp"
#include "MMU.hpp"
#include "Timer.hpp"
#include "Serial.hpp"
#include "Input.hpp"
#include "PPU.hpp"
#include "APU.hpp"
#include "SGB.hpp"
#include <memory>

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
        uint16_t dmaCyclesRemaining = 0;
        // General-purpose DMA (GDMA) freezes both the CPU and the PPU for
        // the entire transfer duration.  HDMA blocks freeze only the CPU
        // (through dmaCyclesRemaining); OAM DMA freezes neither.
        // We track the two stalls separately so tick() can suppress PPU
        // advancement during a GDMA.
        uint32_t gdmaCyclesRemaining = 0;
        bool cgbMode = false;
        bool doubleSpeed = false;
        bool speedSwitchPrepared = false;
        bool sgbMode = false;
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
        Emulator(const std::vector<uint8_t> &cartridgeData, const std::vector<uint8_t> &saveData = {},
                 const std::vector<uint8_t> &cgbBootROM = {});
        const std::vector<uint8_t>& getCartridgeRAM();
        std::vector<int16_t> takeAudioSamples();
        void runFrame(VBlankListener &listener);

        void buttonPressed(GBButton button);
        void buttonReleased(GBButton button);
};
