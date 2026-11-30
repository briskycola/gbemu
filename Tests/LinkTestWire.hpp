#pragma once

#include "Core/IO/LinkCable.hpp"
#include "LinkTestPlayer.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <utility>
#include <vector>

// Two players and the network between them, which can be slow. It stands in
// for TcpLinkCable and the window.
class LinkTestWire
{
    private:
        // Each side's messages, and the step they arrive in
        std::array<std::deque<std::pair<int, std::vector<uint8_t>>>, 2> queues;
        std::array<LinkDecoder, 2> decoders;
        int now = 0;
        int latency;
        std::array<LinkTestPlayer, 2> players;
        bool valid = true; // Whether every message made sense
        int slowness = 1;  // Runs the second player only every so many steps
        int receiverSide = 1;
        int64_t largestLead = 0; // In frames

        void deliver();

    public:
        explicit LinkTestWire(int latency = 0);

        LinkTestPlayer &getPlayer(size_t side) { return players.at(side); }
        bool isValid() const { return valid; }
        int64_t getLargestLead() const { return largestLead; }
        void setSlowness(int value) { slowness = value; }
        // Which player has the receiving program, and so starts first
        void setReceiverSide(int value) { receiverSide = value; }

        void start(const std::vector<uint8_t> &a, const std::vector<uint8_t> &b, bool color = false);
        void run(int steps);

        // Whether the first player sent count bytes counting up from sent, and
        // the second answered with ones counting up from answered
        bool exchanged(uint8_t count, uint8_t sent, uint8_t answered) const;

        // Runs until the first player waits for a reply. Returns whether it did.
        bool runUntilWaiting();
};
