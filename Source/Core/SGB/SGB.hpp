#pragma once

#include <array>
#include <cstdint>
#include "Core/Common/Common.hpp"
#include "Core/Video/FrameBuffer.hpp"

class StateArchive;

// https://gbdev.io/pandocs/SGB_Functions.html

// Commands arrive as 1 to 7 packets of 16 bytes each
namespace sgb
{
    static constexpr uint8_t SGB_PACKET_BYTES = 16;
    static constexpr uint16_t SGB_PACKET_BITS = SGB_PACKET_BYTES * 8;
    static constexpr uint8_t SGB_MAX_PACKETS  = 7;
    
    // Color attributes are set per 8x8 tile, so the screen is
    // a 20x18 grid of cells each using one of 4 palettes
    static constexpr uint8_t SGB_ATTRIBUTE_COLUMNS  = common::GAMEBOY_WIDTH / 8;
    static constexpr uint8_t SGB_ATTRIBUTE_ROWS     = common::GAMEBOY_HEIGHT / 8;
    static constexpr uint8_t SGB_PALETTE_COUNT      = 4;
    static constexpr uint8_t SGB_COLORS_PER_PALETTE = 4;

    // The SGB boot ROM sends the cartridge header ($0104-$014F) in packets
    // $F1, $F3 ... $FB, each holding the packet ID, a checksum and 14 header
    // bytes (6 in the last). The SNES program unlocks the SGB functions if
    // the SGB flag is $03 and the old licensee code $33.
    // https://gbdev.io/pandocs/Power_Up_Sequence.html#super-game-boy-sgb-sgb2
    // https://gbdev.io/pandocs/SGB_Unlocking.html#cartridge-header
    static constexpr uint16_t HEADER_START           = 0x0104;
    static constexpr uint8_t HEADER_BYTES            = 0x0150 - HEADER_START;
    static constexpr uint8_t HEADER_PACKET_FIRST     = 0xF1;
    static constexpr uint8_t HEADER_PACKET_LAST      = 0xFB;
    static constexpr uint8_t HEADER_PACKET_DATA      = 2;  // Offset of the header bytes in a packet
    static constexpr uint8_t HEADER_BYTES_PER_PACKET = 14;
    static constexpr uint16_t HEADER_SGB_FLAG        = 0x0146;
    static constexpr uint16_t HEADER_OLD_LICENSEE    = 0x014B;
    static constexpr uint8_t SGB_FLAG_VALUE          = 0x03;
    static constexpr uint8_t OLD_LICENSEE_SGB        = 0x33;

    // VRAM transfers: the SNES reads 4 KiB from the Game Boy's picture, which
    // must show tiles $00-$FF in order, 20 per row. The data is read from the
    // first frame after the command's, and the transfer is done at the end of
    // the 5th.
    // https://gbdev.io/pandocs/SGB_VRAM_Transfer.html
    static constexpr uint16_t TRANSFER_BYTES          = 0x1000;
    static constexpr uint16_t TRANSFER_TILES          = 256;
    static constexpr uint8_t TRANSFER_TILES_PER_ROW   = 20;
    static constexpr uint8_t TRANSFER_READ_FRAME      = 1;
    static constexpr uint8_t TRANSFER_DONE_FRAME      = 5;

    // System palettes (PAL_TRN) and attribute files (ATTR_TRN)
    // https://gbdev.io/pandocs/SGB_Command_Palettes.html#sgb-command-0b--pal_trn
    // https://gbdev.io/pandocs/SGB_Command_Attribute.html#sgb-command-15--attr_trn
    static constexpr uint16_t SYSTEM_PALETTES         = 512;
    static constexpr uint16_t SYSTEM_PALETTE_ID_MASK  = 0x1FF;
    static constexpr uint8_t ATTRIBUTE_FILES          = 45;
    static constexpr uint8_t ATTRIBUTE_FILE_BYTES     = 90; // 18 rows of 5 bytes, 2 bits per cell
    static constexpr uint8_t ATTRIBUTE_FILE_ROW_BYTES = 5;

    // The border: a 256x224 SNES picture with the Game Boy screen in the
    // middle. CHR_TRN loads 128 of its 256 4bpp tiles at a time, PCT_TRN its
    // 32x28 tile map (plus a 29th row) and palettes 4-6 of 16 colors.
    // https://gbdev.io/pandocs/SGB_Command_Border.html
    static constexpr uint16_t BORDER_WIDTH            = 256;
    static constexpr uint16_t BORDER_HEIGHT           = 224;
    static constexpr uint16_t GAME_LEFT               = (BORDER_WIDTH - common::GAMEBOY_WIDTH) / 2;
    static constexpr uint16_t GAME_TOP                = (BORDER_HEIGHT - common::GAMEBOY_HEIGHT) / 2;
    static constexpr uint16_t BORDER_TILES            = 256;
    static constexpr uint8_t BORDER_TILE_BYTES        = 32;
    static constexpr uint8_t BORDER_MAP_COLUMNS       = 32;
    static constexpr uint8_t BORDER_MAP_ROWS          = 29;
    static constexpr uint16_t BORDER_PALETTE_DATA     = 0x800;
    static constexpr uint8_t BORDER_FIRST_PALETTE     = 4;
    static constexpr uint8_t BORDER_PALETTE_COUNT     = 3;
    static constexpr uint8_t SNES_PALETTES            = 8;
    static constexpr uint8_t SNES_COLORS_PER_PALETTE  = 16;

    // Command codes, stored in the upper 5 bits of a command's first
    // byte. The lower 3 bits hold the number of packets it spans.
    static constexpr uint8_t COMMAND_SHIFT    = 3;
    static constexpr uint8_t PACKET_COUNT_MASK = 0x07;
    static constexpr uint8_t COMMAND_PAL01    = 0x00; // Set palettes 0 and 1
    static constexpr uint8_t COMMAND_PAL23    = 0x01; // Set palettes 2 and 3
    static constexpr uint8_t COMMAND_PAL03    = 0x02; // Set palettes 0 and 3
    static constexpr uint8_t COMMAND_PAL12    = 0x03; // Set palettes 1 and 2
    static constexpr uint8_t COMMAND_ATTR_BLK  = 0x04; // Color rectangular blocks
    static constexpr uint8_t COMMAND_ATTR_LIN  = 0x05; // Color whole rows or columns
    static constexpr uint8_t COMMAND_ATTR_DIV  = 0x06; // Split the screen in three along a line
    static constexpr uint8_t COMMAND_ATTR_CHR  = 0x07; // Color individual cells
    static constexpr uint8_t COMMAND_PAL_SET   = 0x0A; // Set palettes 0-3 from system palettes
    static constexpr uint8_t COMMAND_PAL_TRN   = 0x0B; // Transfer the 512 system palettes
    static constexpr uint8_t COMMAND_ICON_EN   = 0x0E; // Enable or disable SGB functions
    static constexpr uint8_t COMMAND_MLT_REQ   = 0x11; // Request multiplayer mode
    static constexpr uint8_t COMMAND_CHR_TRN   = 0x13; // Transfer border tiles
    static constexpr uint8_t COMMAND_PCT_TRN   = 0x14; // Transfer the border's tile map and palettes
    static constexpr uint8_t COMMAND_ATTR_TRN  = 0x15; // Transfer the 45 attribute files
    static constexpr uint8_t COMMAND_ATTR_SET  = 0x16; // Apply an attribute file
    static constexpr uint8_t COMMAND_MASK_EN   = 0x17; // Freeze or blank the screen

    // The game sends bits by writing the JOYP select lines
    // (bits 4-5): both low resets, both high ends a pulse,
    // and exactly one low sends a 1 or a 0
    static constexpr uint8_t PULSE_RESET = 0;
    static constexpr uint8_t PULSE_ONE   = 1;
    static constexpr uint8_t PULSE_ZERO  = 2;
    static constexpr uint8_t PULSE_IDLE  = 3;

    // PAL_SET's flags byte and ATTR_SET's file byte
    static constexpr uint8_t PAL_SET_FLAGS          = 9;
    static constexpr uint8_t PAL_SET_APPLY_FILE_BIT = 7;
    static constexpr uint8_t CANCEL_MASK_BIT        = 6;
    static constexpr uint8_t ATTRIBUTE_FILE_MASK    = 0x3F;

    // CHR_TRN bit 0 picks tiles $80-$FF instead of $00-$7F
    static constexpr uint8_t CHR_TRN_HIGH_TILES_BIT = 0;

    // Border tile map entries: bits 0-7 the tile (of the 10 bits, only 256 tiles
    // exist), bits 10-12 the palette, bit 14 X flip and bit 15 Y flip
    static constexpr uint16_t BORDER_TILE_MASK      = 0xFF;
    static constexpr uint8_t BORDER_PALETTE_SHIFT   = 10;
    static constexpr uint8_t BORDER_PALETTE_MASK    = 0x07;
    static constexpr uint8_t BORDER_X_FLIP_BIT      = 14;
    static constexpr uint8_t BORDER_Y_FLIP_BIT      = 15;

    // ICON_EN bit 2 stops the SGB taking any more packets
    static constexpr uint8_t ICON_EN_DISABLE_PACKETS_BIT = 2;

    // MASK_EN modes
    static constexpr uint8_t MASK_CANCEL = 0;
    static constexpr uint8_t MASK_FREEZE = 1; // Keep showing the last frame
    static constexpr uint8_t MASK_BLACK  = 2;
    static constexpr uint8_t MASK_COLOR0 = 3; // Fill with palette 0's color 0

    // Attribute cells cover 8x8 pixels
    static constexpr uint8_t ATTRIBUTE_CELL_SIZE = 8;

    // The longest data list that fits after a command's 2 header bytes
    static constexpr uint8_t MAX_ATTRIBUTE_LINES   = SGB_PACKET_BYTES * SGB_MAX_PACKETS - 2;
    static constexpr uint8_t ATTRIBUTE_BLOCK_BYTES = 6;
    static constexpr uint8_t MAX_ATTRIBUTE_BLOCKS  = MAX_ATTRIBUTE_LINES / ATTRIBUTE_BLOCK_BYTES;

    // The default palettes are shades of gray (RGB555):
    // white, light gray, dark gray, and black
    static constexpr std::array<uint16_t, SGB_COLORS_PER_PALETTE> DEFAULT_PALETTE = {0x7FFF, 0x56B5, 0x294A, 0x0000};
}

class SGB
{
    private:
        std::array<uint8_t, sgb::SGB_PACKET_BYTES * sgb::SGB_MAX_PACKETS> command{};
        std::array<uint32_t, sgb::SGB_PALETTE_COUNT * sgb::SGB_COLORS_PER_PALETTE> palettes{};
        std::array<uint8_t, sgb::SGB_ATTRIBUTE_COLUMNS * sgb::SGB_ATTRIBUTE_ROWS> attributes{};
        std::array<uint32_t, common::GAMEBOY_WIDTH * common::GAMEBOY_HEIGHT> previousFrame{};
        uint16_t bitCount = 0;
        bool readyForPulse = true;
        bool readyForWrite = false;
        bool readyForStop = false;
        uint8_t maskMode = 0;
        uint8_t playerCount = 1;
        uint8_t currentPlayer = 0;
        uint8_t previousJoyp = 0xCF; // JOYP with nothing selected or pressed

        // The cartridge header the boot ROM sends, and whether it unlocks the
        // SGB functions
        std::array<uint8_t, sgb::HEADER_BYTES> header{};
        bool functionsUnlocked = false;

        // A VRAM transfer in progress: its command, and frames since it was sent
        uint8_t transferCommand = 0;
        uint8_t transferFrames = 0;
        bool transferPending = false;
        bool transferHighTiles = false; // CHR_TRN loads tiles $80-$FF
        std::array<uint8_t, sgb::TRANSFER_BYTES> transferData{};

        std::array<uint16_t, sgb::SYSTEM_PALETTES * sgb::SGB_COLORS_PER_PALETTE> systemPalettes{}; // RGB555
        std::array<uint8_t, sgb::ATTRIBUTE_FILES * sgb::ATTRIBUTE_FILE_BYTES> attributeFiles{};
        bool packetsDisabled = false; // ICON_EN bit 2

        // The border's tiles, tile map, palettes, and the picture it makes
        std::array<uint8_t, sgb::BORDER_TILES * sgb::BORDER_TILE_BYTES> borderTiles{};
        std::array<uint16_t, sgb::BORDER_MAP_COLUMNS * sgb::BORDER_MAP_ROWS> borderMap{};
        std::array<uint32_t, sgb::SNES_PALETTES * sgb::SNES_COLORS_PER_PALETTE> borderPalettes{};
        bool borderLoaded = false;
        FrameBuffer screen{sgb::BORDER_WIDTH, sgb::BORDER_HEIGHT};

        void commandReady();
        void startTransfer(uint8_t commandCode);
        void readTransfer(const FrameBuffer &frame);
        void finishTransfer();
        void applyAttributeFile(uint8_t file);
        void setColor0(uint32_t rgb);
        uint32_t readColor(uint8_t offset) const;

    public:
        SGB();
        void writeJOYP(uint8_t value);
        // Called with every finished frame, which VRAM transfers read
        void frameFinished(const FrameBuffer &frame);

        // Whether the game has sent a border, and the 256x224 picture of the
        // border around this frame of the game
        bool hasBorder() const { return borderLoaded; }
        const FrameBuffer &compose(const FrameBuffer &game);
        // The color shown for a shade at (x, y) with the given attribute palette,
        // unless MASK_EN freezes the screen or blanks it to black or color 0
        uint32_t getColor(uint8_t palette, Shade shade, uint8_t pixelX, uint8_t pixelY);
        uint8_t getAttribute(uint8_t pixelX, uint8_t pixelY) const;
        // Player 1 reads as 0xF, player 2 as 0xE, and so on
        uint8_t getPlayerId() const { return static_cast<uint8_t>(0x0F - currentPlayer); }

        // Saves or loads the packets, palettes, attributes and border. The
        // picture with the border is made again from them.
        void serialize(StateArchive &archive);
};
