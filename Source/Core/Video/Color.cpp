#include "Core/Video/Color.hpp"
#include "Core/Common/StateArchive.hpp"

uint8_t tileColorIndex(uint8_t low, uint8_t high, uint8_t bit)
{
    const uint8_t lowBit = (low >> bit) & 1;
    const uint8_t highBit = (high >> bit) & 1;
    return static_cast<uint8_t>(highBit << 1 | lowBit);
}

Shade shadeFromPalette(uint8_t palette, uint8_t colorIndex)
{
    return static_cast<Shade>((palette >> ((colorIndex & color::COLOR_INDEX_MASK) * color::BITS_PER_SHADE)) & color::SHADE_MASK);
}

uint8_t shadeIndex(Shade shade)
{
    return static_cast<uint8_t>(shade);
}

uint32_t shadeToRGB(Shade shade)
{
    // White, light gray, dark gray, and black
    static constexpr std::array<uint32_t, 4> GRAYS = {0xFFFFFF, 0xAAAAAA, 0x555555, 0x000000};
    return GRAYS[shadeIndex(shade)];
}

uint32_t rgb555ToRGB888(uint16_t value)
{
    const uint8_t red = value & color::RGB555_CHANNEL_MASK;
    const uint8_t green = (value >> color::RGB555_GREEN_SHIFT) & color::RGB555_CHANNEL_MASK;
    const uint8_t blue = (value >> color::RGB555_BLUE_SHIFT) & color::RGB555_CHANNEL_MASK;

    // Scale each 5-bit channel up to 8 bits, copying
    // the top bits into the bottom so 0x1F maps to 0xFF
    return ((red << 3 | red >> 2) << 16) | ((green << 3 | green >> 2) << 8) | (blue << 3 | blue >> 2);
}

CGBPaletteRAM::CGBPaletteRAM(uint8_t fillValue)
{
    paletteBytes.fill(fillValue);
}

uint8_t CGBPaletteRAM::readIndex() const
{
    return color::PALETTE_INDEX_UNUSED_BIT | (index & color::PALETTE_INDEX_WRITABLE);
}

void CGBPaletteRAM::writeIndex(uint8_t value)
{
    index = value & color::PALETTE_INDEX_WRITABLE;
}

uint8_t CGBPaletteRAM::readData() const
{
    return paletteBytes[index & color::PALETTE_INDEX_MASK];
}

// While the PPU is reading CRAM (mode 3) the write is lost, but the index
// still auto-increments
// https://gbdev.io/pandocs/Palettes.html#ff69--bgpd-cgb-mode-only-background-palette-data
void CGBPaletteRAM::writeData(uint8_t value, bool accessible)
{
    if (accessible) paletteBytes[index & color::PALETTE_INDEX_MASK] = value;
    if (index & color::AUTO_INCREMENT_FLAG) index = static_cast<uint8_t>(color::AUTO_INCREMENT_FLAG | ((index + 1) & color::PALETTE_INDEX_MASK));
}

uint32_t CGBPaletteRAM::getColor(uint8_t palette, uint8_t colorIndex) const
{
    const uint8_t offset = static_cast<uint8_t>((palette & color::PALETTE_NUMBER_MASK) * color::BYTES_PER_PALETTE +
                                                (colorIndex & color::COLOR_INDEX_MASK) * color::BYTES_PER_COLOR);
    const uint16_t value = paletteBytes[offset] | (static_cast<uint16_t>(paletteBytes[offset + 1] & color::COLOR_HIGH_BYTE_MASK) << 8);
    return rgb555ToRGB888(value);
}

void CGBPaletteRAM::serialize(StateArchive &archive)
{
    archive.value(paletteBytes);
    archive.value(index);
}
