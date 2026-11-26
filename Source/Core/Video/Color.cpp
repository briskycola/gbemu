#include "Core/Video/Color.hpp"

// RGB555 colors pack three 5-bit channels: red in bits
// 0-4, green in bits 5-9, and blue in bits 10-14
constexpr uint16_t RGB555_CHANNEL_MASK = 0x1F;
constexpr uint8_t RGB555_GREEN_SHIFT   = 5;
constexpr uint8_t RGB555_BLUE_SHIFT    = 10;

// BGPI/OBPI: bits 0-5 are the byte index into palette memory,
// bit 7 turns on auto-increment, and bit 6 is unused (reads 1)
constexpr uint8_t PALETTE_INDEX_MASK      = 0x3F;
constexpr uint8_t AUTO_INCREMENT_FLAG     = 0x80;
constexpr uint8_t PALETTE_INDEX_UNUSED_BIT = 0x40;
constexpr uint8_t PALETTE_INDEX_WRITABLE  = AUTO_INCREMENT_FLAG | PALETTE_INDEX_MASK;

// Color indices and shades are both 2 bits
constexpr uint8_t COLOR_INDEX_MASK = 0x03;
constexpr uint8_t SHADE_MASK       = 0x03;
constexpr uint8_t BITS_PER_SHADE   = 2;

// Each CGB palette holds 4 colors of 2 bytes each (little-endian).
// Bit 15 of a color is unused.
constexpr uint8_t PALETTE_NUMBER_MASK  = 0x07;
constexpr uint8_t BYTES_PER_COLOR      = 2;
constexpr uint8_t BYTES_PER_PALETTE    = BYTES_PER_COLOR * 4;
constexpr uint8_t COLOR_HIGH_BYTE_MASK = 0x7F;

uint8_t tileColorIndex(uint8_t low, uint8_t high, uint8_t bit)
{
    const uint8_t lowBit = (low >> bit) & 1;
    const uint8_t highBit = (high >> bit) & 1;
    return static_cast<uint8_t>(highBit << 1 | lowBit);
}

Shade shadeFromPalette(uint8_t palette, uint8_t colorIndex)
{
    return static_cast<Shade>((palette >> ((colorIndex & COLOR_INDEX_MASK) * BITS_PER_SHADE)) & SHADE_MASK);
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
    const uint8_t red = value & RGB555_CHANNEL_MASK;
    const uint8_t green = (value >> RGB555_GREEN_SHIFT) & RGB555_CHANNEL_MASK;
    const uint8_t blue = (value >> RGB555_BLUE_SHIFT) & RGB555_CHANNEL_MASK;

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
    return PALETTE_INDEX_UNUSED_BIT | (index & PALETTE_INDEX_WRITABLE);
}

void CGBPaletteRAM::writeIndex(uint8_t value)
{
    index = value & PALETTE_INDEX_WRITABLE;
}

uint8_t CGBPaletteRAM::readData() const
{
    return paletteBytes[index & PALETTE_INDEX_MASK];
}

// While the PPU is reading CRAM (mode 3) the write is lost, but the index
// still auto-increments
// https://gbdev.io/pandocs/Palettes.html#ff69--bgpd-cgb-mode-only-background-palette-data
void CGBPaletteRAM::writeData(uint8_t value, bool accessible)
{
    if (accessible) paletteBytes[index & PALETTE_INDEX_MASK] = value;
    if (index & AUTO_INCREMENT_FLAG) index = static_cast<uint8_t>(AUTO_INCREMENT_FLAG | ((index + 1) & PALETTE_INDEX_MASK));
}

uint32_t CGBPaletteRAM::getColor(uint8_t palette, uint8_t colorIndex) const
{
    const uint8_t offset = static_cast<uint8_t>((palette & PALETTE_NUMBER_MASK) * BYTES_PER_PALETTE +
                                                (colorIndex & COLOR_INDEX_MASK) * BYTES_PER_COLOR);
    const uint16_t value = paletteBytes[offset] | (static_cast<uint16_t>(paletteBytes[offset + 1] & COLOR_HIGH_BYTE_MASK) << 8);
    return rgb555ToRGB888(value);
}
