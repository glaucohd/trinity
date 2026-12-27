#include "domain/console_info.hpp"

namespace trinity {

namespace {
constexpr const char* kUnknown = "Desconhecido";
}

std::optional<ConsoleModel> modelFromRaw(std::uint8_t raw) {
    if (raw > static_cast<std::uint8_t>(ConsoleModel::New2dsXl)) return std::nullopt;
    return static_cast<ConsoleModel>(raw);
}

std::optional<Region> regionFromRaw(std::uint8_t raw) {
    if (raw > static_cast<std::uint8_t>(Region::Taiwan)) return std::nullopt;
    return static_cast<Region>(raw);
}

std::string describe(const std::optional<ConsoleModel>& model) {
    if (!model) return kUnknown;
    switch (*model) {
        case ConsoleModel::Old3ds: return "Old 3DS";
        case ConsoleModel::Old3dsXl: return "Old 3DS XL";
        case ConsoleModel::New3ds: return "New 3DS";
        case ConsoleModel::Old2ds: return "2DS";
        case ConsoleModel::New3dsXl: return "New 3DS XL";
        case ConsoleModel::New2dsXl: return "New 2DS XL";
    }
    return kUnknown;
}

std::string describe(const std::optional<Region>& region) {
    if (!region) return kUnknown;
    switch (*region) {
        case Region::Japan: return "Japão";
        case Region::Americas: return "Américas";
        case Region::Europe: return "Europa";
        case Region::Australia: return "Austrália";
        case Region::China: return "China";
        case Region::Korea: return "Coreia";
        case Region::Taiwan: return "Taiwan";
    }
    return kUnknown;
}

std::string describeLuma(const ConsoleInfo& info) {
    if (!info.lumaVersion) return "Não detectado";
    const std::uint32_t version = *info.lumaVersion;
    const unsigned build = (version >> 8) & 0xFF;
    std::string text = std::to_string(version >> 24) + "." + std::to_string((version >> 16) & 0xFF);
    if (build != 0) text += "." + std::to_string(build);
    if (info.lumaOnSd) text += *info.lumaOnSd ? " (pelo SD)" : " (pela CTRNAND)";
    return text;
}

}  // namespace trinity
