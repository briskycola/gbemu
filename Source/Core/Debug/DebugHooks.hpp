// What a debugger can see and do in the core
//
// The debugger itself (breakpoints, stepping, disassembly) lives outside the
// core, in Source/Debugger. The core only calls these hooks and lets the
// debugger read and change the CPU. With no debugger attached it costs a null
// check per instruction and per memory access.
//
// Pausing happens between instructions. When beforeInstruction() returns true,
// Emulator::runFrame() returns RunResult::Paused with that instruction not yet
// run, and the next runFrame() goes on from there. That first instruction then
// runs without asking again, so resuming from a breakpoint doesn't stop on it
// a second time.

#pragma once

#include <cstdint>

// The CPU's registers and state
// https://gbdev.io/pandocs/CPU_Registers_and_Flags.html
struct CPUState
{
    uint8_t registerA = 0, registerF = 0;
    uint8_t registerB = 0, registerC = 0;
    uint8_t registerD = 0, registerE = 0;
    uint8_t registerH = 0, registerL = 0;
    uint16_t sp = 0;
    uint16_t pc = 0;
    bool ime = false;     // Interrupt master enable
    bool halted = false;  // In HALT until an interrupt is pending
    bool stopped = false; // In STOP until a button is pressed
};

class DebugHooks
{
    public:
        virtual ~DebugHooks() = default;

        // Called before the CPU runs the instruction at pc. Returning true
        // pauses before it. Interrupt dispatch, HALT, STOP and DMA stalls
        // aren't instructions, so the hook isn't called for those cycles.
        virtual bool beforeInstruction(uint16_t pc) = 0;

        // The CPU read or wrote a byte, during an instruction or while
        // dispatching an interrupt. Fetching instructions and their operands
        // isn't reported. These can't pause in the middle of an instruction:
        // to stop on an access, remember it and return true from the next
        // beforeInstruction().
        virtual void onRead(uint16_t address, uint8_t value) { (void)address; (void)value; }
        virtual void onWrite(uint16_t address, uint8_t value) { (void)address; (void)value; }
};
