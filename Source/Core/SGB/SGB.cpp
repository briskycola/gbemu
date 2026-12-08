#include "Core/SGB/SGB.hpp"
#include "Core/Video/Color.hpp"
#include "Core/IO/Input.hpp"
#include <algorithm>

SGB::SGB()
{
    for (uint8_t p = 0; p < sgb::SGB_PALETTE_COUNT; p++)
        for (uint8_t c = 0; c < sgb::SGB_COLORS_PER_PALETTE; c++)
            palettes[p * sgb::SGB_COLORS_PER_PALETTE + c] = rgb555ToRGB888(sgb::DEFAULT_PALETTE[c]);
    attributes.fill(0);
    previousFrame.fill(shadeToRGB(Shade::White));
}

void SGB::writeJOYP(uint8_t value)
{
    const uint8_t select = (value & input::JOYPAD_SELECT_MASK) >> input::JOYPAD_SELECT_DIRECTION_BIT;

    // In multiplayer mode, a rising edge on the button select
    // line moves on to the next player's controller
    if (checkBit(value, input::JOYPAD_SELECT_BUTTONS_BIT) && !checkBit(previousJoyp, input::JOYPAD_SELECT_BUTTONS_BIT) && playerCount > 1)
        currentPlayer = (currentPlayer + 1) & (playerCount - 1);
    previousJoyp = value;
    if (select == sgb::PULSE_IDLE) { readyForPulse = true; return; }

    if (select == sgb::PULSE_RESET)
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
        if (select != sgb::PULSE_ZERO)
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
        const uint16_t packets = headerPacket || !(command[0] & sgb::PACKET_COUNT_MASK) ? 1 : (command[0] & sgb::PACKET_COUNT_MASK);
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
    if (bitCount < command.size() * 8 && select == sgb::PULSE_ONE)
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
        for (uint8_t i = 0; i < sgb::HEADER_BYTES_PER_PACKET && start + i < sgb::HEADER_BYTES; i++)
            header[start + i] = command[sgb::HEADER_PACKET_DATA + i];
        if (command[0] == sgb::HEADER_PACKET_LAST)
            functionsUnlocked = header[sgb::HEADER_SGB_FLAG - sgb::HEADER_START] == sgb::SGB_FLAG_VALUE &&
                header[sgb::HEADER_OLD_LICENSEE - sgb::HEADER_START] == sgb::OLD_LICENSEE_SGB;
        return;
    }

    // Games that don't unlock the SGB functions can't use its commands, and
    // after ICON_EN disables packets the SGB takes no more
    if (!functionsUnlocked || packetsDisabled) return;

    const uint8_t op = command[0] >> sgb::COMMAND_SHIFT;

    // ICON_EN: bit 2 stops the SGB taking any more packets. (Bits 0 and 1
    // only affect the SGB's own menus, which aren't emulated.)
    // https://gbdev.io/pandocs/SGB_Command_System.html#sgb-command-0e--icon_en
    if (op == sgb::COMMAND_ICON_EN)
    {
        packetsDisabled = checkBit(command[1], sgb::ICON_EN_DISABLE_PACKETS_BIT);
        return;
    }

    // PAL_TRN, ATTR_TRN, CHR_TRN and PCT_TRN send their data through a VRAM
    // transfer. CHR_TRN's byte 1 says which half of the tiles it loads.
    if (op == sgb::COMMAND_PAL_TRN || op == sgb::COMMAND_ATTR_TRN || op == sgb::COMMAND_CHR_TRN || op == sgb::COMMAND_PCT_TRN)
    {
        startTransfer(op);
        transferHighTiles = checkBit(command[1], sgb::CHR_TRN_HIGH_TILES_BIT);
        return;
    }

    // PAL_SET: bytes 1-8 are four system palette IDs (little-endian) for
    // palettes 0-3. The flags byte can also apply an attribute file (bit 7,
    // file in bits 0-5) and cancel MASK_EN (bit 6).
    // https://gbdev.io/pandocs/SGB_Command_Palettes.html#sgb-command-0a--pal_set
    if (op == sgb::COMMAND_PAL_SET)
    {
        for (uint8_t p = 0; p < sgb::SGB_PALETTE_COUNT; p++)
        {
            const uint16_t id = (command[1 + p * 2] | (command[2 + p * 2] << 8)) & sgb::SYSTEM_PALETTE_ID_MASK;
            for (uint8_t c = 0; c < sgb::SGB_COLORS_PER_PALETTE; c++)
                palettes[p * sgb::SGB_COLORS_PER_PALETTE + c] = rgb555ToRGB888(systemPalettes[id * sgb::SGB_COLORS_PER_PALETTE + c]);
            // Color 0 is shared, and the last one set wins
            setColor0(palettes[p * sgb::SGB_COLORS_PER_PALETTE]);
        }
        const uint8_t flags = command[sgb::PAL_SET_FLAGS];
        if (checkBit(flags, sgb::PAL_SET_APPLY_FILE_BIT)) applyAttributeFile(flags & sgb::ATTRIBUTE_FILE_MASK);
        if (checkBit(flags, sgb::CANCEL_MASK_BIT)) maskMode = sgb::MASK_CANCEL;
        return;
    }

    // ATTR_SET: apply attribute file bits 0-5 of byte 1; bit 6 cancels MASK_EN
    // https://gbdev.io/pandocs/SGB_Command_Attribute.html#sgb-command-16--attr_set
    if (op == sgb::COMMAND_ATTR_SET)
    {
        applyAttributeFile(command[1] & sgb::ATTRIBUTE_FILE_MASK);
        if (checkBit(command[1], sgb::CANCEL_MASK_BIT)) maskMode = sgb::MASK_CANCEL;
        return;
    }


    // PAL01, PAL23, PAL03, and PAL12: set two palettes at once.
    // Bytes 1-2 are the color 0 shared by every palette, bytes 3-8
    // the first palette's colors 1-3, and bytes 9-14 the second's.
    if (op <= sgb::COMMAND_PAL12)
    {
        const uint8_t first = op == sgb::COMMAND_PAL01 ? 0 : (op == sgb::COMMAND_PAL23 ? 2 : (op == sgb::COMMAND_PAL03 ? 0 : 1));
        const uint8_t second = op == sgb::COMMAND_PAL01 ? 1 : (op == sgb::COMMAND_PAL23 ? 3 : (op == sgb::COMMAND_PAL03 ? 3 : 2));
        const uint32_t color0 = readColor(1);
        setColor0(color0);
        for (uint8_t i = 0; i < sgb::SGB_COLORS_PER_PALETTE - 1; i++)
        {
            palettes[first * sgb::SGB_COLORS_PER_PALETTE + i + 1] = readColor(3 + i * 2);
            palettes[second * sgb::SGB_COLORS_PER_PALETTE + i + 1] = readColor(9 + i * 2);
        }
        return;
    }

    // ATTR_LIN: byte 1 is the number of entries. In each entry, bits 0-4
    // are the row/column, bits 5-6 the palette, and bit 7 picks a row.
    if (op == sgb::COMMAND_ATTR_LIN)
    {
        const uint8_t count = std::min<uint8_t>(command[1], sgb::MAX_ATTRIBUTE_LINES);
        for (uint8_t i = 0; i < count; i++)
        {
            const uint8_t data = command[2 + i];
            const uint8_t palette = (data >> 5) & 3;
            const uint8_t line = data & 0x1F;
            if (data & 0x80)
            {
                if (line < sgb::SGB_ATTRIBUTE_ROWS)
                    for (uint8_t x = 0; x < sgb::SGB_ATTRIBUTE_COLUMNS; x++) attributes[line * sgb::SGB_ATTRIBUTE_COLUMNS + x] = palette;
            }
            else if (line < sgb::SGB_ATTRIBUTE_COLUMNS)
                for (uint8_t y = 0; y < sgb::SGB_ATTRIBUTE_ROWS; y++) attributes[y * sgb::SGB_ATTRIBUTE_COLUMNS + line] = palette;
        }
        return;
    }

    // ATTR_DIV: byte 1 holds the palettes for cells after the line
    // (bits 0-1), before it (bits 2-3), and on it (bits 4-5); bit 6
    // makes the line horizontal. Byte 2 is the line's position.
    if (op == sgb::COMMAND_ATTR_DIV)
    {
        const uint8_t mode = command[1];
        const uint8_t low = (mode >> 2) & 3;
        const uint8_t middle = (mode >> 4) & 3;
        const uint8_t high = mode & 3;
        const uint8_t line = command[2] & 0x1F;
        for (uint8_t y = 0; y < sgb::SGB_ATTRIBUTE_ROWS; y++) for (uint8_t x = 0; x < sgb::SGB_ATTRIBUTE_COLUMNS; x++)
        {
            const uint8_t coord = (mode & 0x40) ? y : x;
            attributes[y * sgb::SGB_ATTRIBUTE_COLUMNS + x] = coord < line ? low : (coord == line ? middle : high);
        }
        return;
    }

    // ATTR_CHR: bytes 1-2 are the starting cell, bytes 3-4 the number
    // of cells, and bit 0 of byte 5 fills down columns instead of
    // across rows. From byte 6, each byte holds four 2-bit palettes.
    if (op == sgb::COMMAND_ATTR_CHR)
    {
        uint8_t x = command[1], y = command[2];
        const uint16_t count = command[3] | (command[4] << 8);
        const bool vertical = (command[5] & 1) != 0;
        for (uint16_t i = 0; i < count && i < sgb::SGB_ATTRIBUTE_COLUMNS * sgb::SGB_ATTRIBUTE_ROWS; i++)
        {
            const uint8_t palette = (command[6 + i / 4] >> (((~i) & 3) * 2)) & 3;
            if (x >= sgb::SGB_ATTRIBUTE_COLUMNS || y >= sgb::SGB_ATTRIBUTE_ROWS) break;
            attributes[y * sgb::SGB_ATTRIBUTE_COLUMNS + x] = palette;
            if (vertical) { if (++y == sgb::SGB_ATTRIBUTE_ROWS) { y = 0; if (++x == sgb::SGB_ATTRIBUTE_COLUMNS) break; } }
            else { if (++x == sgb::SGB_ATTRIBUTE_COLUMNS) { x = 0; if (++y == sgb::SGB_ATTRIBUTE_ROWS) break; } }
        }
        return;
    }

    // MLT_REQ: byte 1 requests 1 (0), 2 (1), or 4 (3) players
    if (op == sgb::COMMAND_MLT_REQ)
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
    if (op == sgb::COMMAND_ATTR_BLK)
    {
        const uint8_t count = std::min<uint8_t>(command[1], sgb::MAX_ATTRIBUTE_BLOCKS);
        for (uint8_t i = 0; i < count; i++)
        {
            const uint8_t *block = &command[2 + i * sgb::ATTRIBUTE_BLOCK_BYTES];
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
            for (uint8_t y = 0; y < sgb::SGB_ATTRIBUTE_ROWS; y++) for (uint8_t x = 0; x < sgb::SGB_ATTRIBUTE_COLUMNS; x++)
            {
                const bool outside = x < left || x > right || y < top || y > bottom;
                const bool inside = x > left && x < right && y > top && y < bottom;
                const bool edge = !outside && !inside;
                if (outside && changeOutside) attributes[y * sgb::SGB_ATTRIBUTE_COLUMNS + x] = outsidePalette;
                else if (inside && changeInside) attributes[y * sgb::SGB_ATTRIBUTE_COLUMNS + x] = insidePalette;
                else if (edge && changeEdge) attributes[y * sgb::SGB_ATTRIBUTE_COLUMNS + x] = edgePalette;
            }
        }
        return;
    }

    if (op == sgb::COMMAND_MASK_EN) maskMode = command[1] & 3;
}


// The little-endian RGB555 color at command[offset]
uint32_t SGB::readColor(uint8_t offset) const
{
    return rgb555ToRGB888(command[offset] | (command[offset + 1] << 8));
}

// Color 0 is shared by every palette: it is the SNES backdrop, and whichever
// command set it last wins
// https://gbdev.io/pandocs/SGB_Color_Palettes.html#color-0-restriction
void SGB::setColor0(uint32_t rgb)
{
    for (uint8_t p = 0; p < sgb::SGB_PALETTE_COUNT; p++) palettes[p * sgb::SGB_COLORS_PER_PALETTE] = rgb;
}

// An attribute file holds 18 rows of 5 bytes, 2 bits per cell, the leftmost
// cell in the top bits. Files past $2C don't exist.
// https://gbdev.io/pandocs/SGB_Command_Attribute.html#sgb-command-15--attr_trn
void SGB::applyAttributeFile(uint8_t file)
{
    if (file >= sgb::ATTRIBUTE_FILES) return;
    const uint8_t *data = &attributeFiles[file * sgb::ATTRIBUTE_FILE_BYTES];
    for (uint8_t y = 0; y < sgb::SGB_ATTRIBUTE_ROWS; y++)
        for (uint8_t x = 0; x < sgb::SGB_ATTRIBUTE_COLUMNS; x++)
        {
            const uint8_t byte = data[y * sgb::ATTRIBUTE_FILE_ROW_BYTES + x / 4];
            attributes[y * sgb::SGB_ATTRIBUTE_COLUMNS + x] = (byte >> ((3 - x % 4) * 2)) & 3;
        }
}

// A _TRN command starts a VRAM transfer with the next frame
// https://gbdev.io/pandocs/SGB_VRAM_Transfer.html#transfer-time
void SGB::startTransfer(uint8_t op)
{
    transferCommand = op;
    transferFrames = 0;
    transferPending = true;
}

void SGB::frameFinished(const FrameBuffer &frame)
{
    if (!transferPending) return;
    transferFrames++;
    if (transferFrames == sgb::TRANSFER_READ_FRAME + 1) readTransfer(frame);
    if (transferFrames == sgb::TRANSFER_DONE_FRAME + 1)
    {
        transferPending = false;
        finishTransfer();
    }
}

// The SNES reads the 4 KiB from the picture, rebuilding the tile data as it
// was in VRAM: tile n is the 8x8 cell at column n % 20, row n / 20, and each
// pixel's shade (BGP is $E4) gives its bit in the low and high bytes of its row
// https://gbdev.io/pandocs/SGB_VRAM_Transfer.html#transfer-data
void SGB::readTransfer(const FrameBuffer &frame)
{
    for (uint16_t tile = 0; tile < sgb::TRANSFER_TILES; tile++)
    {
        const uint32_t left = (tile % sgb::TRANSFER_TILES_PER_ROW) * sgb::ATTRIBUTE_CELL_SIZE;
        const uint32_t top = (tile / sgb::TRANSFER_TILES_PER_ROW) * sgb::ATTRIBUTE_CELL_SIZE;
        for (uint8_t row = 0; row < sgb::ATTRIBUTE_CELL_SIZE; row++)
        {
            uint8_t low = 0, high = 0;
            for (uint8_t column = 0; column < sgb::ATTRIBUTE_CELL_SIZE; column++)
            {
                const uint8_t index = shadeIndex(frame.getShade(left + column, top + row));
                low = static_cast<uint8_t>(low << 1 | (index & 1));
                high = static_cast<uint8_t>(high << 1 | (index >> 1));
            }
            transferData[tile * 16 + row * 2] = low;
            transferData[tile * 16 + row * 2 + 1] = high;
        }
    }
}

void SGB::finishTransfer()
{
    // PAL_TRN: 512 palettes of 4 little-endian RGB555 colors
    if (transferCommand == sgb::COMMAND_PAL_TRN)
    {
        for (uint16_t i = 0; i < systemPalettes.size(); i++)
            systemPalettes[i] = static_cast<uint16_t>(transferData[i * 2] | (transferData[i * 2 + 1] << 8));
    }
    // ATTR_TRN: 45 attribute files of 90 bytes
    else if (transferCommand == sgb::COMMAND_ATTR_TRN)
    {
        std::copy_n(transferData.begin(), attributeFiles.size(), attributeFiles.begin());
    }
    // CHR_TRN: 128 border tiles, each 32 bytes: bit planes 0 and 1 interleaved
    // by row, then planes 2 and 3
    // https://gbdev.io/pandocs/SGB_Command_Border.html#sgb-command-13--chr_trn
    else if (transferCommand == sgb::COMMAND_CHR_TRN)
    {
        const size_t half = borderTiles.size() / 2;
        std::copy_n(transferData.begin(), half, borderTiles.begin() + (transferHighTiles ? half : 0));
    }
    // PCT_TRN: the tile map (28 rows and a 29th), then palettes 4-6
    // https://gbdev.io/pandocs/SGB_Command_Border.html#sgb-command-14--pct_trn
    else if (transferCommand == sgb::COMMAND_PCT_TRN)
    {
        for (size_t i = 0; i < borderMap.size(); i++)
            borderMap[i] = static_cast<uint16_t>(transferData[i * 2] | (transferData[i * 2 + 1] << 8));
        for (uint8_t i = 0; i < sgb::BORDER_PALETTE_COUNT * sgb::SNES_COLORS_PER_PALETTE; i++)
        {
            const uint16_t offset = sgb::BORDER_PALETTE_DATA + i * 2;
            borderPalettes[sgb::BORDER_FIRST_PALETTE * sgb::SNES_COLORS_PER_PALETTE + i] =
                rgb555ToRGB888(transferData[offset] | (transferData[offset + 1] << 8));
        }
        borderLoaded = true;
    }
}

// The 256x224 SNES picture: the border drawn over the Game Boy screen in the
// middle. Border color 0 is transparent, showing the Game Boy screen, or
// outside it the backdrop (the shared color 0). The SNES shows lines 1-224 of
// the border's tile map, so its top line is hidden and one line of the 29th
// row shows at the bottom.
// https://gbdev.io/pandocs/SGB_Command_Border.html#sgb-command-14--pct_trn
const FrameBuffer &SGB::compose(const FrameBuffer &game)
{
    for (uint32_t y = 0; y < sgb::BORDER_HEIGHT; y++)
    {
        const uint32_t mapY = y + 1;
        for (uint32_t x = 0; x < sgb::BORDER_WIDTH; x++)
        {
            const uint16_t entry = borderMap[(mapY / sgb::ATTRIBUTE_CELL_SIZE) * sgb::BORDER_MAP_COLUMNS + x / sgb::ATTRIBUTE_CELL_SIZE];
            const uint8_t *tile = &borderTiles[(entry & sgb::BORDER_TILE_MASK) * sgb::BORDER_TILE_BYTES];
            uint8_t row = mapY % sgb::ATTRIBUTE_CELL_SIZE;
            uint8_t column = x % sgb::ATTRIBUTE_CELL_SIZE;
            if ((entry >> sgb::BORDER_Y_FLIP_BIT) & 1) row = static_cast<uint8_t>(sgb::ATTRIBUTE_CELL_SIZE - 1 - row);
            if ((entry >> sgb::BORDER_X_FLIP_BIT) & 1) column = static_cast<uint8_t>(sgb::ATTRIBUTE_CELL_SIZE - 1 - column);
            const uint8_t bit = static_cast<uint8_t>(sgb::ATTRIBUTE_CELL_SIZE - 1 - column);
            const uint8_t colorIndex = static_cast<uint8_t>(
                getBitValue(tile[row * 2], bit) | getBitValue(tile[row * 2 + 1], bit) << 1 |
                getBitValue(tile[16 + row * 2], bit) << 2 | getBitValue(tile[16 + row * 2 + 1], bit) << 3);

            const bool inGame = x >= sgb::GAME_LEFT && x < sgb::GAME_LEFT + common::GAMEBOY_WIDTH &&
                                y >= sgb::GAME_TOP && y < sgb::GAME_TOP + common::GAMEBOY_HEIGHT;
            if (colorIndex != 0)
            {
                const uint8_t palette = (entry >> sgb::BORDER_PALETTE_SHIFT) & sgb::BORDER_PALETTE_MASK;
                screen.setPixelRGB(x, y, borderPalettes[palette * sgb::SNES_COLORS_PER_PALETTE + colorIndex]);
            }
            else if (inGame)
            {
                const uint32_t gameX = x - sgb::GAME_LEFT, gameY = y - sgb::GAME_TOP;
                screen.setPixel(x, y, game.getShade(gameX, gameY), game.getPixelRGB(gameX, gameY));
            }
            else
            {
                screen.setPixelRGB(x, y, palettes[0]);
            }
        }
    }
    return screen;
}

uint32_t SGB::getColor(uint8_t palette, Shade shade, uint8_t x, uint8_t y)
{
    const size_t index = y * common::GAMEBOY_WIDTH + x;
    if (maskMode == sgb::MASK_FREEZE) return previousFrame[index];
    uint32_t rgb = maskMode == sgb::MASK_BLACK ? shadeToRGB(Shade::Black) :
        (maskMode == sgb::MASK_COLOR0 ? palettes[0]
                                : palettes[(palette % sgb::SGB_PALETTE_COUNT) * sgb::SGB_COLORS_PER_PALETTE + shadeIndex(shade)]);
    previousFrame[index] = rgb;
    return rgb;
}

uint8_t SGB::getAttribute(uint8_t x, uint8_t y) const
{
    const uint8_t row = std::min<uint8_t>(y / sgb::ATTRIBUTE_CELL_SIZE, sgb::SGB_ATTRIBUTE_ROWS - 1);
    const uint8_t column = std::min<uint8_t>(x / sgb::ATTRIBUTE_CELL_SIZE, sgb::SGB_ATTRIBUTE_COLUMNS - 1);
    return attributes[row * sgb::SGB_ATTRIBUTE_COLUMNS + column];
}
