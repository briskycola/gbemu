#pragma once

#include <cstdint>

// What the debugger's views tell the debugger window, which keeps the other
// views in step with them
class DebuggerViewListener
{
    public:
        virtual ~DebuggerViewListener() = default;

        // A breakpoint or watchpoint was added, changed or removed
        virtual void breakpointsChanged() = 0;
        // The user changed a register
        virtual void registersEdited() = 0;
        // The user changed a byte of memory
        virtual void memoryEdited() = 0;
        // Shows an address in the disassembly
        virtual void showCode(uint16_t address) = 0;
        // Shows an address in the memory view
        virtual void showMemory(uint16_t address) = 0;
        // Where a new breakpoint starts out: the disassembly's cursor
        virtual uint16_t suggestedBreakpointAddress() const = 0;
};
