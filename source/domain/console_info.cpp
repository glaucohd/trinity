#include "domain/console_info.hpp"

#include "domain/language.hpp"

namespace trinity {

namespace {
const char* unknown() { return say("Unknown", "Desconhecido"); }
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
    if (!model) return unknown();
    switch (*model) {
        case ConsoleModel::Old3ds: return "Old 3DS";
        case ConsoleModel::Old3dsXl: return "Old 3DS XL";
        case ConsoleModel::New3ds: return "New 3DS";
        case ConsoleModel::Old2ds: return "2DS";
        case ConsoleModel::New3dsXl: return "New 3DS XL";
        case ConsoleModel::New2dsXl: return "New 2DS XL";
    }
    return unknown();
}

std::string describe(const std::optional<Region>& region) {
    if (!region) return unknown();
    switch (*region) {
        case Region::Japan: return say("Japan", "Japão");
        case Region::Americas: return say("Americas", "Américas");
        case Region::Europe: return say("Europe", "Europa");
        case Region::Australia: return say("Australia", "Austrália");
        case Region::China: return "China";
        case Region::Korea: return say("Korea", "Coreia");
        case Region::Taiwan: return "Taiwan";
    }
    return unknown();
}

std::string describeLuma(const ConsoleInfo& info) {
    if (!info.lumaVersion) return say("Not detected", "Não detectado");
    const std::uint32_t version = *info.lumaVersion;
    const unsigned build = (version >> 8) & 0xFF;
    std::string text = std::to_string(version >> 24) + "." + std::to_string((version >> 16) & 0xFF);
    if (build != 0) text += "." + std::to_string(build);
    if (info.lumaOnSd) text += *info.lumaOnSd ? say(" (from SD)", " (pelo SD)") : say(" (from CTRNAND)", " (pela CTRNAND)");
    return text;
}

}  // namespace trinity
