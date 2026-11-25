#include "SGB.hpp"
#include "Color.hpp"
#include "Input.hpp"
#include <algorithm>

// Command codes, stored in the upper 5 bits of a command's first
// byte. The lower 3 bits hold the number of packets it spans.
constexpr uint8_t COMMAND_SHIFT    = 3;
constexpr uint8_t PACKET_COUNT_MASK = 0x07;
constexpr uint8_t COMMAND_PAL01    = 0x00; // Set palettes 0 and 1
constexpr uint8_t COMMAND_PAL23    = 0x01; // Set palettes 2 and 3
constexpr uint8_t COMMAND_PAL03    = 0x02; // Set palettes 0 and 3
constexpr uint8_t COMMAND_PAL12    = 0x03; // Set palettes 1 and 2
constexpr uint8_t COMMAND_ATTR_BLK  = 0x04; // Color rectangular blocks
constexpr uint8_t COMMAND_ATTR_LIN  = 0x05; // Color whole rows or columns
constexpr uint8_t COMMAND_ATTR_DIV  = 0x06; // Split the screen in three along a line
constexpr uint8_t COMMAND_ATTR_CHR  = 0x07; // Color individual cells
constexpr uint8_t COMMAND_MLT_REQ   = 0x11; // Request multiplayer mode
constexpr uint8_t COMMAND_MASK_EN   = 0x17; // Freeze or blank the screen

// The game sends bits by writing the JOYP select lines
// (bits 4-5): both low resets, both high ends a pulse,
// and exactly one low sends a 1 or a 0
constexpr uint8_t PULSE_RESET = 0;
constexpr uint8_t PULSE_ONE   = 1;
constexpr uint8_t PULSE_ZERO  = 2;
constexpr uint8_t PULSE_IDLE  = 3;

// MASK_EN modes
constexpr uint8_t MASK_FREEZE = 1; // Keep showing the last frame
constexpr uint8_t MASK_BLACK  = 2;
constexpr uint8_t MASK_COLOR0 = 3; // Fill with palette 0's color 0

// Attribute cells cover 8x8 pixels
constexpr uint8_t ATTRIBUTE_CELL_SIZE = 8;

// The longest data list that fits after a command's 2 header bytes
constexpr uint8_t MAX_ATTRIBUTE_LINES   = sgb::SGB_PACKET_BYTES * sgb::SGB_MAX_PACKETS - 2;
constexpr uint8_t ATTRIBUTE_BLOCK_BYTES = 6;
constexpr uint8_t MAX_ATTRIBUTE_BLOCKS  = MAX_ATTRIBUTE_LINES / ATTRIBUTE_BLOCK_BYTES;

// The default palettes are shades of gray (RGB555):
// white, light gray, dark gray, and black
constexpr uint16_t DEFAULT_PALETTE[sgb::SGB_COLORS_PER_PALETTE] = {0x7FFF, 0x56B5, 0x294A, 0x0000};

// Little-endian RGB555 color stored at command[offset]
static uint32_t readColor(const std::array<uint8_t, sgb::SGB_PACKET_BYTES * sgb::SGB_MAX_PACKETS> &command, uint8_t offset)
{
    return rgb555ToRGB888(command[offset] | (command[offset + 1] << 8));
}

SGB::SGB()
{
    for (uint8_t paletteNumber = 0; paletteNumber < sgb::SGB_PALETTE_COUNT; paletteNumber++)
        for (uint8_t colorNumber = 0; colorNumber < sgb::SGB_COLORS_PER_PALETTE; colorNumber++)
            palettes[paletteNumber * sgb::SGB_COLORS_PER_PALETTE + colorNumber] = rgb555ToRGB888(DEFAULT_PALETTE[colorNumber]);
    attributes.fill(0);
    previousFrame.fill(shadeToRGB(Color::White));
}

void SGB::writeJOYP(uint8_t value)
{
    const uint8_t select = (value & input::JOYPAD_SELECT_MASK) >> input::JOYPAD_SELECT_DIRECTION_BIT;

    // In multiplayer mode, a rising edge on the button select
    // line moves on to the next player's controller
    if (checkBit(value, input::JOYPAD_SELECT_BUTTONS_BIT) && !checkBit(previousJoyp, input::JOYPAD_SELECT_BUTTONS_BIT) && playerCount > 1)
        currentPlayer = (currentPlayer + 1) & (playerCount - 1);
    previousJoyp = value;
    if (select == PULSE_IDLE) { readyForPulse = true; return; }

    if (select == PULSE_RESET)
    {
        if (readyForPulse)
        {
            readyForWrite = true;
            readyForPulse = false;
            if ((bitCount % sgb::SGB_PACKET_BITS) != 0 || bitCount == 0)
            {
                bitCount = 0;
                command.fill(0);
                readyForStop = false;
            }
        }
        return;
    }

    if (!readyForPulse || !readyForWrite) return;
    readyForPulse = false;

    // Each packet ends with a 0 bit (the stop bit)
    if (readyForStop)
    {
        if (select != PULSE_ZERO)
        {
            bitCount = 0;
            command.fill(0);
            readyForStop = false;
            readyForWrite = false;
            return;
        }
        // The boot ROM's header packets are single packets whatever their
        // low bits say
        const bool headerPacket = command[0] >= sgb::HEADER_PACKET_FIRST && (command[0] & 1);
        const uint16_t packets = headerPacket || !(command[0] & PACKET_COUNT_MASK) ? 1 : (command[0] & PACKET_COUNT_MASK);
        if (bitCount >= packets * sgb::SGB_PACKET_BITS)
        {
            commandReady();
            bitCount = 0;
            command.fill(0);
        }
        readyForStop = false;
        readyForWrite = false;
        return;
    }

    // Bits arrive least significant first
    if (bitCount < command.size() * 8 && select == PULSE_ONE)
        command[bitCount / 8] |= static_cast<uint8_t>(1u << (bitCount % 8));
    if (bitCount < command.size() * 8) bitCount++;
    if ((bitCount % sgb::SGB_PACKET_BITS) == 0) readyForStop = true;
}

void SGB::commandReady()
{
    // The boot ROM's header packets
    if (command[0] >= sgb::HEADER_PACKET_FIRST && command[0] <= sgb::HEADER_PACKET_LAST && (command[0] & 1))
    {
        const uint8_t start = static_cast<uint8_t>((command[0] - sgb::HEADER_PACKET_FIRST) / 2 * sgb::HEADER_BYTES_PER_PACKET);
        for (uint8_t headerByteIndex = 0; headerByteIndex < sgb::HEADER_BYTES_PER_PACKET && start + headerByteIndex < sgb::HEADER_BYTES; headerByteIndex++)
            header[start + headerByteIndex] = command[sgb::HEADER_PACKET_DATA + headerByteIndex];
        if (command[0] == sgb::HEADER_PACKET_LAST)
            functionsUnlocked = header[sgb::HEADER_SGB_FLAG - sgb::HEADER_START] == sgb::SGB_FLAG_VALUE &&
                header[sgb::HEADER_OLD_LICENSEE - sgb::HEADER_START] == sgb::OLD_LICENSEE_SGB;
        return;
    }

    // Games that don't unlock the SGB functions can't use its commands
    if (!functionsUnlocked) return;

    const uint8_t commandCode = command[0] >> COMMAND_SHIFT;

    // PAL01, PAL23, PAL03, and PAL12: set two palettes at once.
    // Bytes 1-2 are the color 0 shared by every palette, bytes 3-8
    // the first palette's colors 1-3, and bytes 9-14 the second's.
    if (commandCode <= COMMAND_PAL12)
    {
        const uint8_t first = commandCode == COMMAND_PAL01 ? 0 : (commandCode == COMMAND_PAL23 ? 2 : (commandCode == COMMAND_PAL03 ? 0 : 1));
        const uint8_t second = commandCode == COMMAND_PAL01 ? 1 : (commandCode == COMMAND_PAL23 ? 3 : (commandCode == COMMAND_PAL03 ? 3 : 2));
        const uint32_t color0 = readColor(command, 1);
        for (uint8_t paletteNumber = 0; paletteNumber < sgb::SGB_PALETTE_COUNT; paletteNumber++) palettes[paletteNumber * sgb::SGB_COLORS_PER_PALETTE] = color0;
        for (uint8_t colorNumber = 0; colorNumber < sgb::SGB_COLORS_PER_PALETTE - 1; colorNumber++)
        {
            palettes[first * sgb::SGB_COLORS_PER_PALETTE + colorNumber + 1] = readColor(command, 3 + colorNumber * 2);
            palettes[second * sgb::SGB_COLORS_PER_PALETTE + colorNumber + 1] = readColor(command, 9 + colorNumber * 2);
        }
        return;
    }

    // ATTR_LIN: byte 1 is the number of entries. In each entry, bits 0-4
    // are the row/column, bits 5-6 the palette, and bit 7 picks a row.
    if (commandCode == COMMAND_ATTR_LIN)
    {
        const uint8_t count = std::min<uint8_t>(command[1], MAX_ATTRIBUTE_LINES);
        for (uint8_t lineByteIndex = 0; lineByteIndex < count; lineByteIndex++)
        {
            const uint8_t lineByte = command[2 + lineByteIndex];
            const uint8_t palette = (lineByte >> 5) & 3;
            const uint8_t line = lineByte & 0x1F;
            if (lineByte & 0x80)
            {
                if (line < sgb::SGB_ATTRIBUTE_ROWS)
                    for (uint8_t column = 0; column < sgb::SGB_ATTRIBUTE_COLUMNS; column++) attributes[line * sgb::SGB_ATTRIBUTE_COLUMNS + column] = palette;
            }
            else if (line < sgb::SGB_ATTRIBUTE_COLUMNS)
                for (uint8_t row = 0; row < sgb::SGB_ATTRIBUTE_ROWS; row++) attributes[row * sgb::SGB_ATTRIBUTE_COLUMNS + line] = palette;
        }
        return;
    }

    // ATTR_DIV: byte 1 holds the palettes for cells after the line
    // (bits 0-1), before it (bits 2-3), and on it (bits 4-5); bit 6
    // makes the line horizontal. Byte 2 is the line's position.
    if (commandCode == COMMAND_ATTR_DIV)
    {
        const uint8_t mode = command[1];
        const uint8_t low = (mode >> 2) & 3;
        const uint8_t middle = (mode >> 4) & 3;
        const uint8_t high = mode & 3;
        const uint8_t line = command[2] & 0x1F;
        for (uint8_t row = 0; row < sgb::SGB_ATTRIBUTE_ROWS; row++) for (uint8_t column = 0; column < sgb::SGB_ATTRIBUTE_COLUMNS; column++)
        {
            const uint8_t cellPosition = (mode & 0x40) ? row : column;
            attributes[row * sgb::SGB_ATTRIBUTE_COLUMNS + column] = cellPosition < line ? low : (cellPosition == line ? middle : high);
        }
        return;
    }

    // ATTR_CHR: bytes 1-2 are the starting cell, bytes 3-4 the number
    // of cells, and bit 0 of byte 5 fills down columns instead of
    // across rows. From byte 6, each byte holds four 2-bit palettes.
    if (commandCode == COMMAND_ATTR_CHR)
    {
        uint8_t column = command[1], row = command[2];
        const uint16_t count = command[3] | (command[4] << 8);
        const bool vertical = (command[5] & 1) != 0;
        for (uint16_t cellIndex = 0; cellIndex < count && cellIndex < sgb::SGB_ATTRIBUTE_COLUMNS * sgb::SGB_ATTRIBUTE_ROWS; cellIndex++)
        {
            const uint8_t palette = (command[6 + cellIndex / 4] >> (((~cellIndex) & 3) * 2)) & 3;
            if (column >= sgb::SGB_ATTRIBUTE_COLUMNS || row >= sgb::SGB_ATTRIBUTE_ROWS) break;
            attributes[row * sgb::SGB_ATTRIBUTE_COLUMNS + column] = palette;
            if (vertical) { if (++row == sgb::SGB_ATTRIBUTE_ROWS) { row = 0; if (++column == sgb::SGB_ATTRIBUTE_COLUMNS) break; } }
            else { if (++column == sgb::SGB_ATTRIBUTE_COLUMNS) { column = 0; if (++row == sgb::SGB_ATTRIBUTE_ROWS) break; } }
        }
        return;
    }

    // MLT_REQ: byte 1 requests 1 (0), 2 (1), or 4 (3) players
    if (commandCode == COMMAND_MLT_REQ)
    {
        const uint8_t request = command[1] & 3;
        playerCount = request == 0 ? 1 : (request == 1 ? 2 : (request == 3 ? 4 : 1));
        currentPlayer &= playerCount - 1;
        return;
    }

    // ATTR_BLK: byte 1 is the number of 6-byte blocks. Each block has
    // a control byte (bits 0-2 change the inside, border, and outside),
    // a byte with those three palettes, and the left, top, right, and
    // bottom cells of the rectangle.
    if (commandCode == COMMAND_ATTR_BLK)
    {
        const uint8_t count = std::min<uint8_t>(command[1], MAX_ATTRIBUTE_BLOCKS);
        for (uint8_t blockIndex = 0; blockIndex < count; blockIndex++)
        {
            const uint8_t *block = &command[2 + blockIndex * ATTRIBUTE_BLOCK_BYTES];
            const uint8_t control = block[0];
            const uint8_t insidePalette = block[1] & 3;
            const uint8_t middlePalette = (block[1] >> 2) & 3;
            const uint8_t outsidePalette = (block[1] >> 4) & 3;
            const bool changeInside = (control & 1) != 0;
            bool changeEdge = (control & 2) != 0;
            const bool changeOutside = (control & 4) != 0;

            // If only the inside or only the outside changes,
            // the border takes that palette too
            uint8_t edgePalette = middlePalette;
            if (changeInside && !changeEdge && !changeOutside) { changeEdge = true; edgePalette = insidePalette; }
            else if (changeOutside && !changeEdge && !changeInside) { changeEdge = true; edgePalette = outsidePalette; }
            const uint8_t left = block[2] & 0x1F, top = block[3] & 0x1F;
            const uint8_t right = block[4] & 0x1F, bottom = block[5] & 0x1F;
            for (uint8_t row = 0; row < sgb::SGB_ATTRIBUTE_ROWS; row++) for (uint8_t column = 0; column < sgb::SGB_ATTRIBUTE_COLUMNS; column++)
            {
                const bool outside = column < left || column > right || row < top || row > bottom;
                const bool inside = column > left && column < right && row > top && row < bottom;
                const bool onEdge = !outside && !inside;
                if (outside && changeOutside) attributes[row * sgb::SGB_ATTRIBUTE_COLUMNS + column] = outsidePalette;
                else if (inside && changeInside) attributes[row * sgb::SGB_ATTRIBUTE_COLUMNS + column] = insidePalette;
                else if (onEdge && changeEdge) attributes[row * sgb::SGB_ATTRIBUTE_COLUMNS + column] = edgePalette;
            }
        }
        return;
    }

    if (commandCode == COMMAND_MASK_EN) maskMode = command[1] & 3;
}

uint32_t SGB::getColor(uint8_t palette, uint8_t color, uint8_t pixelX, uint8_t pixelY)
{
    const size_t index = pixelY * common::GAMEBOY_WIDTH + pixelX;
    if (maskMode == MASK_FREEZE) return previousFrame[index];
    uint32_t rgb = maskMode == MASK_BLACK ? shadeToRGB(Color::Black) :
        (maskMode == MASK_COLOR0 ? palettes[0]
                                : palettes[(palette % sgb::SGB_PALETTE_COUNT) * sgb::SGB_COLORS_PER_PALETTE + (color % sgb::SGB_COLORS_PER_PALETTE)]);
    previousFrame[index] = rgb;
    return rgb;
}

uint8_t SGB::getAttribute(uint8_t pixelX, uint8_t pixelY) const
{
    const uint8_t row = std::min<uint8_t>(pixelY / ATTRIBUTE_CELL_SIZE, sgb::SGB_ATTRIBUTE_ROWS - 1);
    const uint8_t column = std::min<uint8_t>(pixelX / ATTRIBUTE_CELL_SIZE, sgb::SGB_ATTRIBUTE_COLUMNS - 1);
    return attributes[row * sgb::SGB_ATTRIBUTE_COLUMNS + column];
}
