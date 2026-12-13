#include "Core/Video/FrameBuffer.hpp"
#include "Core/Common/StateArchive.hpp"
#include <algorithm>

FrameBuffer::FrameBuffer(uint32_t width, uint32_t height) :
    width(width),
    height(height),
    shades(width * height, Shade::White),
    colors(width * height, shadeToRGB(Shade::White))
{}

void FrameBuffer::setPixel(uint32_t pixelX, uint32_t pixelY, Shade shade)
{
    setPixel(pixelX, pixelY, shade, shadeToRGB(shade));
}

void FrameBuffer::setPixel(uint32_t pixelX, uint32_t pixelY, Shade shade, uint32_t rgb)
{
    if (pixelX >= width || pixelY >= height) return;
    shades[pixelIndex(pixelX, pixelY)] = shade;
    colors[pixelIndex(pixelX, pixelY)] = rgb & frame_buffer::RGB_MASK;
}

void FrameBuffer::setPixelRGB(uint32_t pixelX, uint32_t pixelY, uint32_t rgb)
{
    setPixel(pixelX, pixelY, Shade::White, rgb);
}

Shade FrameBuffer::getShade(uint32_t pixelX, uint32_t pixelY) const
{
    return shades.at(pixelIndex(pixelX, pixelY));
}

uint32_t FrameBuffer::getPixelRGB(uint32_t pixelX, uint32_t pixelY) const
{
    return colors.at(pixelIndex(pixelX, pixelY));
}

uint32_t FrameBuffer::pixelIndex(uint32_t pixelX, uint32_t pixelY) const
{
    return (pixelY * width) + pixelX;
}

void FrameBuffer::reset()
{
    std::fill(shades.begin(), shades.end(), Shade::White);
    std::fill(colors.begin(), colors.end(), shadeToRGB(Shade::White));
}

void FrameBuffer::serialize(StateArchive &archive)
{
    archive.value(shades);
    archive.value(colors);
}
