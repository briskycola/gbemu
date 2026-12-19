#include "Debugger/Symbols.hpp"
#include <filesystem>
#include <fstream>
#include <sstream>

bool Symbols::parseHex(const std::string &text, uint32_t limit, uint32_t &value)
{
    if (text.empty() || text.size() > 8) return false;
    value = 0;
    for (const char character : text)
    {
        uint32_t digit = 0;
        if (character >= '0' && character <= '9') digit = static_cast<uint32_t>(character - '0');
        else if (character >= 'a' && character <= 'f') digit = static_cast<uint32_t>(character - 'a' + 10);
        else if (character >= 'A' && character <= 'F') digit = static_cast<uint32_t>(character - 'A' + 10);
        else return false;
        value = value * 16 + digit;
    }
    return value <= limit;
}

size_t Symbols::read(const std::string &text)
{
    clear();
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line))
    {
        const size_t comment = line.find(';');
        if (comment != std::string::npos) line.erase(comment);

        // "bank:address name", where the name runs to the end of the line
        std::istringstream fields(line);
        std::string place;
        std::string label;
        if (!(fields >> place >> label)) continue;
        const size_t colon = place.find(':');
        if (colon == std::string::npos) continue;
        uint32_t bank = 0;
        uint32_t address = 0;
        if (!parseHex(place.substr(0, colon), 0xFFFF, bank) || !parseHex(place.substr(colon + 1), 0xFFFF, address))
            continue;

        const std::pair<uint32_t, uint16_t> location(bank, static_cast<uint16_t>(address));
        places[label] = location;
        // Several labels can share a place; the first one names it
        labels.emplace(location, label);
    }
    return places.size();
}

bool Symbols::load(const std::string &path)
{
    // The path is UTF-8, which Windows wouldn't assume of a plain string
    std::ifstream file(std::filesystem::u8path(path), std::ios::binary);
    if (!file) return false;
    std::ostringstream text;
    text << file.rdbuf();
    read(text.str());
    return true;
}

void Symbols::clear()
{
    places.clear();
    labels.clear();
}

std::string Symbols::labelAt(uint32_t bank, uint16_t address) const
{
    const std::map<std::pair<uint32_t, uint16_t>, std::string>::const_iterator labelEntry = labels.find({bank, address});
    return labelEntry == labels.end() ? std::string() : labelEntry->second;
}

bool Symbols::find(const std::string &label, uint32_t &bank, uint16_t &address) const
{
    const std::map<std::string, std::pair<uint32_t, uint16_t>>::const_iterator placeEntry = places.find(label);
    if (placeEntry == places.end()) return false;
    bank = placeEntry->second.first;
    address = placeEntry->second.second;
    return true;
}
