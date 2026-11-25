#include "Core/Video/FrameBuffer.hpp"

FrameBuffer::FrameBuffer(uint32_t width, uint32_t height) :
    width(width),
    height(height),
    buffer(width * height, Color::White),
    rgbBuffer(width * height, shadeToRGB(Color::White))
{}

void FrameBuffer::setPixel(uint32_t pixelX, uint32_t pixelY, Color color)
{
    if (pixelX >= width || pixelY >= height) return;
    //buffer.at(pixelIndex(x, y)) = color;
    buffer[pixelIndex(pixelX, pixelY)] = color;
    rgbBuffer[pixelIndex(pixelX, pixelY)] = shadeToRGB(color);
}

void FrameBuffer::setPixelRGB(uint32_t pixelX, uint32_t pixelY, uint32_t rgb, uint8_t shade)
{
    if (pixelX >= width || pixelY >= height) return;
    buffer[pixelIndex(pixelX, pixelY)] = static_cast<Color>(shade & 3); // Keep the 2-bit shade for sprite priority
    rgbBuffer[pixelIndex(pixelX, pixelY)] = rgb & 0xFFFFFF; // Drop any alpha bits
}

Color FrameBuffer::getPixel(uint32_t x, uint32_t y) const
{
    return buffer.at(pixelIndex(x, y));
}

uint32_t FrameBuffer::getPixelRGB(uint32_t pixelX, uint32_t pixelY) const
{
    return rgbBuffer.at(pixelIndex(pixelX, pixelY));
}

uint32_t FrameBuffer::pixelIndex(uint32_t pixelX, uint32_t pixelY) const
{
    return (pixelY * width) + pixelX;
}

void FrameBuffer::reset()
{
    for (uint32_t i = 0; i < width * height; i++)
    {
        //buffer.at(i) = Color::White;
        buffer[i] = Color::White;
        rgbBuffer[i] = shadeToRGB(Color::White);
    }
}
