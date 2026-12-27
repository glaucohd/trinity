#include "domain/rom_header.hpp"

namespace trinity {

namespace {
bool validGba(const std::uint8_t* data) {
    std::uint8_t sum = 0x19;
    for (std::size_t i = 0xA0; i <= 0xBC; ++i) sum += data[i];
    return data[0xB2] == 0x96 && data[0xBD] == static_cast<std::uint8_t>(-sum);
}

bool validNds(const std::uint8_t* data) {
    std::uint16_t crc = 0xFFFF;
    for (std::size_t i = 0; i < 0x15E; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1) ^ ((crc & 1) ? 0xA001 : 0);
        }
    }
    return crc == (data[0x15E] | (data[0x15F] << 8));
}
}  // namespace

std::string romCode(Platform platform, const std::uint8_t* data, std::size_t size) {
    const std::size_t offset = platform == Platform::Gba ? 0xAC : 0x0C;
    if (!data || size < offset + 4) return {};
    std::string code = platform == Platform::Gba ? "AGB-" : "NTR-";
    for (std::size_t i = 0; i < 4; ++i) {
        const char c = static_cast<char>(data[offset + i]);
        // It becomes a file name, so nothing but the letters and digits real codes use.
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) return {};
        code += c;
    }
    return code;
}

Availability checkRomHeader(Platform platform, const std::uint8_t* data, std::size_t size) {
    if (!data) return Availability::Invalid;
    bool valid;
    if (platform == Platform::Gba && size >= kGbaHeaderSize) {
        valid = validGba(data);
    } else if (platform == Platform::Nds && size >= kNdsHeaderSize) {
        valid = validNds(data);
    } else {
        return Availability::Invalid;
    }
    return valid ? Availability::PendingValidation : Availability::Suspicious;
}

}  // namespace trinity
