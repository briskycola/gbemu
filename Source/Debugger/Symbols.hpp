// Labels from a symbol file, as RGBDS's linker writes them (rgblink -n) and
// BGB reads them: one "bank:address name" per line, in hex, with ; starting
// a comment. For example:
//
//   00:0150 Main
//   01:4000 LoadLevel
//   00:C0A0 wLives
//
// https://rgbds.gbdev.io/docs/rgblink.1#n
// https://rgbds.gbdev.io/sym/

#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <utility>

class Symbols
{
    private:
        // Where each label is, and the first label at each place
        std::map<std::string, std::pair<uint32_t, uint16_t>> places;
        std::map<std::pair<uint32_t, uint16_t>, std::string> labels;

        // Reads hex digits. Returns false if there are none, or too many.
        static bool parseHex(const std::string &text, uint32_t limit, uint32_t &value);

    public:
        // Reads the labels in a symbol file's text, replacing any there were.
        // Lines that aren't labels are skipped. Returns how many it read.
        size_t read(const std::string &text);
        // Reads a symbol file. Returns false if it can't be read.
        bool load(const std::string &path);
        void clear();

        size_t size() const { return places.size(); }
        bool empty() const { return places.empty(); }

        // The label at an address in a bank, or "" if there is none
        std::string labelAt(uint32_t bank, uint16_t address) const;
        // Where a label is. Returns false if there is no such label.
        bool find(const std::string &label, uint32_t &bank, uint16_t &address) const;
};
