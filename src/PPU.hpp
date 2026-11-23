#pragma once

#include "FrameBuffer.hpp"
#include "MMU.hpp"
#include "Register.hpp"
#include "Common.hpp"
#include "Color.hpp"
#include <vector>
#include <array>

namespace ppu
{
    // A scanline lasts 456 dots: mode 2 (OAM scan) takes 80, mode 3 (drawing)
    // at least 172, and mode 0 (HBlank) the rest. Mode 3 runs longer with
    // scrolling, the window and objects, which shortens mode 0 to match.
    // https://gbdev.io/pandocs/Rendering.html#ppu-modes
    static constexpr uint32_t CLOCKS_PER_HBLANK        = 204;  // Mode 0, with the shortest mode 3
    static constexpr uint32_t CLOCKS_PER_VBLANK        = 4560; // Mode 1
    static constexpr uint32_t CLOCKS_PER_SCANLINE_OAM  = 80;   // Mode 2
    static constexpr uint32_t CLOCKS_PER_SCANLINE_VRAM = 172;  // Mode 3, at its shortest

    // Mode 3 penalties
    // https://gbdev.io/pandocs/Rendering.html#mode-3-length
    static constexpr uint32_t WINDOW_PENALTY          = 6;  // Setting up the fetcher for the window
    static constexpr uint32_t OBJ_FETCH_PENALTY       = 6;  // Fetching each object's tile
    static constexpr int32_t OBJ_X0_TILE              = -1;    // The off-screen tile of objects at OAM X = 0
    static constexpr int32_t OBJ_WINDOW_TILE_BASE     = 0x100; // Keeps window tiles apart from background ones
    static constexpr uint32_t OBJ_BG_FETCH_ALLOWANCE  = 2;  // Subtracted from the pixels left in the tile

    static constexpr uint32_t CLOCKS_PER_SCANLINE = (CLOCKS_PER_SCANLINE_OAM + CLOCKS_PER_SCANLINE_VRAM + CLOCKS_PER_HBLANK);
    static constexpr uint32_t SCANLINES_PER_FRAME = 144;
    static constexpr uint32_t CLOCKS_PER_FRAME    = (CLOCKS_PER_SCANLINE * SCANLINES_PER_FRAME) + CLOCKS_PER_VBLANK;
    
    // LY counts lines 0-153. Lines 144-153 are the
    // 10 invisible lines that make up VBlank.
    static constexpr uint32_t SCANLINES_PER_FRAME_WITH_VBLANK = 154;
    
    // Line 0 right after the LCD is switched on has no OAM scan (STAT reads
    // mode 0) and is 4 clocks shorter than a normal line, so LY becomes 1
    // after 452 clocks, as oam_bug/1-lcd_sync expects. Mode 3 starts this many
    // clocks after the switch: the PPU runs 2 clocks late on this line, as
    // mooneye's lcdon_timing-GS hardware tables show.
    static constexpr uint32_t LCD_ENABLE_DELAY = 78;
    static constexpr uint32_t LCD_ENABLE_FIRST_LINE_SHORTFALL = 4;
    
    // LCDC (LCD control register) bits
    static constexpr uint8_t LCDC_DISPLAY_ENABLE_BIT      = 7;
    static constexpr uint8_t LCDC_WINDOW_TILE_MAP_BIT     = 6;
    static constexpr uint8_t LCDC_WINDOW_ENABLE_BIT       = 5;
    static constexpr uint8_t LCDC_BG_WINDOW_TILE_DATA_BIT = 4;
    static constexpr uint8_t LCDC_BG_TILE_MAP_BIT         = 3;
    static constexpr uint8_t LCDC_SPRITE_SIZE_BIT         = 2;
    static constexpr uint8_t LCDC_SPRITES_ENABLE_BIT      = 1;
    static constexpr uint8_t LCDC_BG_ENABLE_BIT           = 0; // BG/window priority on the CGB
    
    // STAT (LCD status register) bits. Bits 0-1 hold the current
    // mode and bit 2 the LY == LYC flag; both are read-only.
    // Bits 3-6 enable the STAT interrupt sources and bit 7 is unused.
    static constexpr uint8_t STAT_MODE_MASK              = 0x03;
    static constexpr uint8_t STAT_COINCIDENCE_BIT        = 2;
    static constexpr uint8_t STAT_HBLANK_INTERRUPT_BIT   = 3;
    static constexpr uint8_t STAT_VBLANK_INTERRUPT_BIT   = 4;
    static constexpr uint8_t STAT_OAM_INTERRUPT_BIT      = 5;
    static constexpr uint8_t STAT_LYC_INTERRUPT_BIT      = 6;
    static constexpr uint8_t STAT_READ_ONLY_MASK         = 0x07;
    static constexpr uint8_t STAT_INTERRUPT_ENABLE_MASK  = 0x78;
    static constexpr uint8_t STAT_UNUSED_BITS            = 0x80;

    // IRQ48 signal bit positions (internal, not in register)
    static constexpr uint8_t IRQ48_HBLANK_BIT  = 0;
    static constexpr uint8_t IRQ48_VBLANK_BIT  = 1;
    static constexpr uint8_t IRQ48_OAM_BIT     = 2;
    static constexpr uint8_t IRQ48_LYC_BIT     = 3;

    // The mode bits in STAT, and the CPU's VRAM and OAM locks that follow
    // them, change at the first M-cycle boundary after the PPU itself changes
    // mode: this many dots later when the change falls on a boundary. The
    // STAT interrupt sources switch with the PPU, without the delay. Pan Docs
    // doesn't give this detail; mooneye's intr_2_mode0_timing,
    // intr_2_mode3_timing, intr_2_oam_ok_timing and
    // intr_2_mode0_timing_sprites pin it down.
    static constexpr uint32_t STAT_MODE_DELAY = 4;

    // When LY changes, the LY=LYC flag reads 0 for one M-cycle, then compares
    // the new LY. Pan Docs only says the flag is constantly updated; the
    // hardware tables in mooneye's lcdon_timing-GS show the step.
    static constexpr uint32_t LY_COMPARE_DELAY = 4;

    // Sprites per scanline limit
    static constexpr uint32_t MAX_SPRITES_PER_LINE = 10;

    // LY=153 resets to 0 after this many T-cycles into that line
    static constexpr uint32_t LY153_EARLY_RESET_CLOCKS = 4;
    
    // Sprites (objects). OAM holds 40 entries of 4 bytes:
    // Y position, X position, tile number, and attributes.
    static constexpr uint32_t MAX_SPRITES               = 40;
    static constexpr uint16_t OAM_SPRITE_Y_BYTE         = 0;
    static constexpr uint16_t OAM_SPRITE_X_BYTE         = 1;
    static constexpr uint16_t OAM_SPRITE_TILE_BYTE      = 2;
    static constexpr uint16_t OAM_SPRITE_ATTRIBUTE_BYTE = 3;
    
    // Sprite positions are stored offset so that a sprite
    // can be partially off the top or left of the screen.
    // Y = 16 and X = 8 put a sprite at the top-left corner.
    static constexpr int32_t SPRITE_Y_OFFSET = 16;
    static constexpr int32_t SPRITE_X_OFFSET = 8;
    
    // WX = 7 puts the window at the left edge of the screen
    static constexpr uint32_t WINDOW_X_OFFSET = 7;
    
    // Attribute bits for sprites (OAM byte 3) and, on the Game
    // Boy Color, for background tiles (VRAM bank 1 tile map)
    static constexpr uint8_t ATTRIBUTE_CGB_PALETTE_MASK = 0x07;
    static constexpr uint8_t ATTRIBUTE_VRAM_BANK_BIT    = 3;
    static constexpr uint8_t ATTRIBUTE_DMG_PALETTE_BIT  = 4;
    static constexpr uint8_t ATTRIBUTE_X_FLIP_BIT       = 5;
    static constexpr uint8_t ATTRIBUTE_Y_FLIP_BIT       = 6;
    static constexpr uint8_t ATTRIBUTE_PRIORITY_BIT     = 7;
}

class Emulator;

// The values match the mode number reported in STAT bits 0-1
enum class VideoMode : uint8_t
{
    HBlank = 0,
    VBlank = 1,
    AccessOAM = 2,
    AccessVRAM = 3,
};

class TileInfo
{
    public:
        uint8_t line;
        std::vector<uint8_t> pixels;
};

class PPU
{
    private:
        Emulator &emulator;

        FrameBuffer buffer;
        FrameBuffer backgroundMap;

        std::vector<uint8_t> videoRAM;

        VideoMode currentMode = VideoMode::AccessOAM;
        uint32_t cycleCounter = 0;

        // The current line's mode 3 and mode 0 lengths, set when mode 3 starts
        uint32_t mode3Length = ppu::CLOCKS_PER_SCANLINE_VRAM;
        uint32_t hblankLength = ppu::CLOCKS_PER_HBLANK;
        uint32_t statModeDelay = 0; // Dots until STAT shows currentMode
        uint32_t lyCompareDelay = 0; // Dots until the LY=LYC flag compares the new LY
        uint32_t screenEnableDelay = 0;
        uint8_t vramBank = 0;
        uint8_t objectPriorityMode = 0;
        CGBPaletteRAM bgColorPalettes{0xFF}; // CGB startup background palettes are white (0x7FFF).
        CGBPaletteRAM objColorPalettes;

        // Per-pixel BG color cache:
        //   bits 1-0: 2-bit color index (0-3)
        //   bit  2:   CGB tile priority (BG-over-OBJ)
        //   bit  3:   sprite has been drawn here
        std::array<uint8_t, common::GAMEBOY_WIDTH * common::GAMEBOY_HEIGHT> colorCache{};

        // Internal window line counter. Only increments when a window
        // scanline is actually rendered (WY trigger must be active).
        int32_t windowLine = 0;
        bool windowYTriggered = false;

        // IRQ48 rising-edge gate: the STAT interrupt fires only when the
        // combined signal goes from 0 to non-zero (level→edge conversion).
        uint8_t irq48Signal = 0;

        // The DMG's brief mode 2 STAT source at the start of line 144
        bool line144OAMPulse = false;

        // LY=153 briefly shows 0 after just 4 T-clocks.
        bool ly153EarlyZero = false;

        // VBlank line counter inside the VBlank period (0-9)
        int32_t vblankLine = 0;

        // Orders objects as they are drawn, lowest priority first: by X and
        // then OAM index, both descending
        class ObjectDrawOrder
        {
            private:
                const PPU &ppu;
            public:
                explicit ObjectDrawOrder(const PPU &ppu) : ppu(ppu) {}
                bool operator()(uint8_t firstIndex, uint8_t secondIndex) const
                {
                    const uint8_t firstX = ppu.objectX(firstIndex);
                    const uint8_t secondX = ppu.objectX(secondIndex);
                    return firstX != secondX ? firstX > secondX : firstIndex > secondIndex;
                }
        };

        void setMode(VideoMode mode);
        void showModeInSTAT();
        void refreshStatSignal(bool requestInterrupt);
        void compareLYToLYC();
        void startLYCompare();
        void checkWindowYTrigger();
        bool windowShownOnLine() const;
        uint32_t calculateMode3Length() const;
        void startMode3(uint32_t lineLength, uint32_t mode3Start);
        void writeScanline(uint8_t currentLine);
        void drawBGLine(uint32_t currentLine);
        void drawWindowLine(uint32_t currentLine);
        void drawSpritesForLine(uint32_t currentLine);
        // The X position of an object in OAM
        uint8_t objectX(uint8_t index) const;
        void drawSprite(int32_t line, uint8_t spriteIndex, int32_t spriteHeight);
        void draw();
        GBColor getPixelFromLine(uint8_t byteOne, uint8_t byteTwo, uint8_t pixelIndex);

        bool isOnScreen(int32_t x, int32_t y);
        bool isOnScreenX(int32_t x);
        bool isOnScreenY(int32_t y);

        bool usesWindowTileMap() const;
        bool windowEnabled() const;
        bool bgWindowTileData() const;
        bool usesBackgroundTileMap() const;
        bool usesLargeSprites() const;
        bool spritesEnabled() const;
        bool bgEnabled() const;

        Color getRealColor(uint8_t pixelValue);
        ColorPalette loadPalette(ByteRegister &paletteRegister);
        Color getColorFromPalette(GBColor color, const ColorPalette &palette) const;
    public:
        PPU(Emulator &emulator);

        void tick(Cycles cycles);
        void setControlByte(uint8_t value);
        void writeSTAT(uint8_t value);
        void writeLYC(uint8_t value);

        uint8_t read(const Address &address);
        void write(const Address &address, uint8_t value);
        bool displayEnabled() const;
        bool cpuCanAccessVRAM() const;
        bool cpuCanAccessOAM() const;
        bool cpuCanWriteVRAM() const;
        bool cpuCanWriteOAM() const;
        // Whether a mode keeps the CPU out of OAM
        static bool blocksOAM(VideoMode mode);

        // The OAM row the PPU is scanning right now, or -1 when the OAM
        // corruption bug cannot happen (CGB, LCD off, not in mode 2)
        int oamScanRow() const;
        void setVRAMBank(uint8_t bank) { vramBank = bank & 1; } // Only bit 0 selects the bank
        uint8_t getVRAMBank() const { return vramBank; }
        void setObjectPriorityMode(uint8_t mode) { objectPriorityMode = mode & 1; } // Only bit 0 is used
        uint8_t getObjectPriorityMode() const { return objectPriorityMode; }
        uint8_t readCGBPaletteRegister(uint16_t address) const;
        void writeCGBPaletteRegister(uint16_t address, uint8_t value);
        uint8_t readVRAMBank(uint16_t offset, uint8_t bank) const;

        uint8_t controlByte;

        ByteRegister lcdControl;
        ByteRegister lcdStatus;

        ByteRegister scrollX;
        ByteRegister scrollY;

        // LCDC Y-Coordinate
        ByteRegister line; // Line y-positon -> register LY
        ByteRegister lyCompare;

        ByteRegister windowX; // Note: x - 7
        ByteRegister windowY;

        ByteRegister bgPalette;
        ByteRegister spritePalette0; // OBP0
        ByteRegister spritePalette1; // OBP1

        ByteRegister dmaTransfer;
};
