#pragma once

#include "Core/Emulator.hpp"
#include "Core/IO/LinkCable.hpp"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

// One Game Boy and its end of the cable
class LinkTestPlayer
{
    private:
        LinkCable cable;
        std::unique_ptr<Emulator> emulator;
        uint64_t frames = 0;
        bool stuck = false;

    public:
        LinkCable &getCable() { return cable; }
        bool hasGame() const { return emulator != nullptr; }
        uint64_t getFrames() const { return frames; }
        // Whether the game waits for the other one
        bool isStuck() const { return stuck; }

        void start(const std::vector<uint8_t> &program, HardwareModel model);
        void stop();

        // Runs to the end of a frame, or until the cable interrupts it
        void run();

        // A byte the program stored
        uint8_t ram(size_t index) const;
};
