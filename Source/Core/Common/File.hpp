#include <string>
#include <vector>
#include <cstdint>

// The name is in UTF-8 on every system. Returns nothing if the file can't be read.
std::vector<uint8_t> readFile(const std::string &filename);
