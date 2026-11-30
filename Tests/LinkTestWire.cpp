#include "LinkTestWire.hpp"
#include <algorithm>
#include <cstdlib>

LinkTestWire::LinkTestWire(int latency) :
    latency(latency)
{
    players[0].getCable().connected();
    players[1].getCable().connected();
}

void LinkTestWire::start(const std::vector<uint8_t> &a, const std::vector<uint8_t> &b, bool color)
{
    const HardwareModel model = color ? HardwareModel::GameBoyColor : HardwareModel::GameBoy;
    // The receiver goes first: until the sender hears of it, its
    // bytes have nowhere to go
    const int first = receiverSide;
    players[0].stop();
    players[1].stop();
    players[first].start(first == 0 ? a : b, model);
    run(2 * latency + 3);
    players[1 - first].start(first == 0 ? b : a, model);
}

void LinkTestWire::deliver()
{
    for (int side = 0; side < 2; ++side)
    {
        for (const LinkMessage &message : players[side].getCable().takeOutgoing())
            queues[side].emplace_back(now + latency, message.encode());
        while (!queues[side].empty() && queues[side].front().first <= now)
        {
            const std::vector<uint8_t> bytes = queues[side].front().second;
            queues[side].pop_front();
            // One byte at a time, as TCP might
            for (const uint8_t byte : bytes)
            {
                decoders[side].add(&byte, 1);
                LinkMessage message;
                while (decoders[side].tryToGetMessage(message))
                    valid = players[1 - side].getCable().receive(message) && valid;
            }
            valid = valid && !decoders[side].failed();
        }
    }
}

void LinkTestWire::run(int steps)
{
    for (int step = 0; step < steps; ++step, ++now)
    {
        deliver();
        for (int side = 0; side < 2; ++side)
        {
            LinkTestPlayer &player = players[side];
            if (!player.hasGame()) continue;
            if (side == 1 && now % slowness != 0 && !player.getCable().hasIncoming()) continue;
            player.run();
        }
        const int64_t lead = static_cast<int64_t>(players[0].getFrames())
            - static_cast<int64_t>(players[1].getFrames());
        largestLead = std::max(largestLead, std::abs(lead));
    }
}

bool LinkTestWire::exchanged(uint8_t count, uint8_t sent, uint8_t answered) const
{
    for (uint8_t i = 0; i < count; ++i)
    {
        if (players[0].ram(i) != static_cast<uint8_t>(answered + i)) return false;
        if (players[1].ram(i) != static_cast<uint8_t>(sent + i)) return false;
    }
    return true;
}

bool LinkTestWire::runUntilWaiting()
{
    for (int step = 0; step < 1000; ++step)
    {
        run(1);
        if (players[0].getCable().waitingForReply()) return true;
    }
    return false;
}
