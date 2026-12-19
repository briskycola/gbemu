#include "Core/Common/File.hpp"
#include <filesystem>
#include <fstream>
#include <vector>
#include <cstdint>

std::vector<uint8_t> readFile(const std::string &filename)
{
    std::ifstream romFile;
    std::vector<uint8_t> romData;
    std::ifstream::pos_type readPosition;
    std::vector<char> fileContents;

    // Open the ROM file in binary mode
    // and move the read position
    // straight to the end of the file.
    //
    // This will easily give us the size of the file.
    //
    // Windows would read a plain string in its legacy encoding,
    // which can't name every file, so say that it is UTF-8.
    romFile.open(std::filesystem::u8path(filename), std::ios::binary | std::ios::ate);
    // A file that can't be opened reads as empty, which the caller reports
    if (!romFile) return romData;

    // Get the current read position, which
    // will give us the size of the file.
    // 
    // Then setup a dynamic array to store
    // the ROM file as a sequence of characters
    readPosition = romFile.tellg();
    fileContents = std::vector<char>(static_cast<size_t>(readPosition));

    // Change read position back to beginning
    // and read the entire ROM file from start
    // to finish
    romFile.seekg(0, std::ios::beg);
    romFile.read(fileContents.data(), static_cast<std::streamsize>(readPosition));
    romFile.close();

    // Store the file contents to a
    // dynamic array of bytes to better
    // represent the ROM data
    romData = std::vector<uint8_t>(fileContents.begin(), fileContents.end());
    return romData;
}
