#include "Emulator.hpp"
#include "IORegisters.hpp"


Emulator::Emulator(const std::vector<uint8_t> &cartridgeData, const std::vector<uint8_t> &saveData,
                   const std::vector<uint8_t> &cgbBootROM) :
    cartridge(getCartridge(cartridgeData, saveData)),
    cgbMode(cartridge->supportsCGB()),
    sgbMode(!cgbMode && cartridge->supportsSGB()),
    cpu(*this),
    mmu(*this),
    timer(*this),
    serial(),
    ppu(*this),
    apu()
{
    const bool cgbBootLoaded = !cgbBootROM.empty() && mmu.loadCGBBootROM(cgbBootROM);
    if (cgbMode)
    {
        if (!cgbBootLoaded)
        {
            // Without a BIOS image, start from the documented CGB
            // post-boot state rather than running the DMG boot ROM.
            cpu.initializeCGBPostBoot();
            mmu.write(Address(io::BOOT_ROM_DISABLE_REGISTER), 1);
            mmu.write(Address(io::INTERRUPT_FLAG_REGISTER), 1 << cpu::INTERRUPT_VBLANK_BIT);

            // LCD and background on, background tiles from 0x8000
            mmu.write(Address(io::LCD_CONTROL_REGISTER), 0x91);

            // Background shades 3, 3, 3, 0 and both sprite palettes all black
            mmu.write(Address(io::BG_PALETTE_REGISTER), 0xFC);
            mmu.write(Address(io::OBJ_PALETTE0_REGISTER), 0xFF);
            mmu.write(Address(io::OBJ_PALETTE1_REGISTER), 0xFF);
        }
    }
}

const std::vector<uint8_t>& Emulator::getCartridgeRAM()
{
    return cartridge->getCartridgeRAM();
}

std::vector<int16_t> Emulator::takeAudioSamples()
{
    return apu.takeSamples();
}

void Emulator::tick()
{
    // Bus accesses already advanced the system by one machine cycle each
    // while the instruction ran; advance the rest (internal cycles) now.
    const Cycles machineCycles = cpu.tick();
    const uint32_t alreadyAdvanced = cpu.takeBusCycles();
    if (machineCycles.cycles > alreadyAdvanced) advance(machineCycles.cycles - alreadyAdvanced);
}

void Emulator::advance(const uint32_t mCycles)
{
    const Cycles machineCycles{ mCycles };
    const Cycles clockCycles{ machineCycles.cycles * common::T_CYCLES_PER_M_CYCLE }; // T-cycles

    elapsedCycles += clockCycles.cycles;

    // OAM DMA runs at CPU speed, one byte per machine cycle
    mmu.tickOAMDMA(machineCycles.cycles);

    // During a general-purpose GDMA transfer both the CPU and the PPU are
    // frozen for the same real-time duration.  Consume the GDMA stall budget
    // before allowing the PPU to advance so VRAM is fully loaded before any
    // scanline that might read from it.
    if (gdmaCyclesRemaining > 0)
    {
        const uint32_t consume = std::min(gdmaCyclesRemaining, machineCycles.cycles);
        gdmaCyclesRemaining -= consume;
        // PPU and APU do not advance during GDMA stall
        timer.tick(clockCycles.cycles);
        return;
    }

    // In double speed mode the CPU and timer run twice as fast,
    // but the PPU and APU keep their normal speed.
    ppu.tick(Cycles(doubleSpeed ? clockCycles.cycles / 2 : clockCycles.cycles));
    timer.tick(clockCycles.cycles);
    apu.tick(doubleSpeed ? clockCycles.cycles / 2 : clockCycles.cycles);
}

void Emulator::frameFinished(const FrameBuffer &frame)
{
    frameListener->frameFinished(frame);
    frameDrawn = true;
}

void Emulator::runFrame(VBlankListener &listener)
{
    frameListener = &listener;
    frameDrawn = false;

    // When the LCD is off the PPU never reaches VBlank,
    // so cap the loop at one frame's worth of cycles
    // (twice as many CPU cycles in double speed mode).
    const uint32_t startCycles = elapsedCycles;
    const uint32_t frameBudget = ppu::CLOCKS_PER_FRAME * (doubleSpeed ? 2 : 1);

    while (!frameDrawn && elapsedCycles - startCycles < frameBudget)
    {
        tick();
    }
}

void Emulator::buttonPressed(GBButton button)
{
    input.buttonPressed(button);
}

void Emulator::buttonReleased(GBButton button)
{
    input.buttonReleased(button);
}
