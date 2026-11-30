#include "LinkTestPlayer.hpp"
#include "LinkTestPrograms.hpp"

void LinkTestPlayer::start(const std::vector<uint8_t> &program, HardwareModel model)
{
    const bool color = model == HardwareModel::GameBoyColor;
    emulator = std::make_unique<Emulator>(LinkTestPrograms::cartridge(program, color), std::vector<uint8_t>{},
                                          LinkTestPrograms::bootROM(color), model);
    emulator->connectLinkCable(&cable);
    if (model != HardwareModel::SuperGameBoy) cable.gameStarted();
}

void LinkTestPlayer::stop()
{
    cable.gameStopped();
    emulator.reset();
}

void LinkTestPlayer::run()
{
    const RunResult result = emulator->runFrame([](const FrameBuffer &) {});
    stuck = result == RunResult::WaitingForLink;
    if (result == RunResult::FrameDone) ++frames;
    cable.sendClock();
}

uint8_t LinkTestPlayer::ram(size_t index) const
{
    return emulator->getSaveData().at(index);
}
