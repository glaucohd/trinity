#include "platform/ctr/console_probe.hpp"

#include <3ds.h>

namespace trinity::ctr {

namespace {

// Luma3DS k11_extension/source/svc/GetSystemInfo.c. Luma only promises to keep parameters 0, 1
// and 0x200 stable, so kLumaIsSdMode is for display and must not drive any decision.
constexpr u32 kLumaInfo = 0x10000;
constexpr s32 kLumaVersion = 0;
constexpr s32 kLumaIsSdMode = 0x203;

std::optional<s64> lumaInfo(s32 param) {
    s64 value = 0;
    if (R_FAILED(svcGetSystemInfo(&value, kLumaInfo, param))) return std::nullopt;
    return value;
}

}  // namespace

ConsoleInfo probeConsole() {
    ConsoleInfo info;

    if (R_SUCCEEDED(cfguInit())) {
        u8 raw = 0;
        if (R_SUCCEEDED(CFGU_GetSystemModel(&raw))) info.model = modelFromRaw(raw);
        if (R_SUCCEEDED(CFGU_SecureInfoGetRegion(&raw))) info.region = regionFromRaw(raw);
        cfguExit();
    }

    OS_VersionBin nver{}, cver{};
    char text[32] = {};
    if (R_SUCCEEDED(osGetSystemVersionDataString(&nver, &cver, text, sizeof(text)))) info.systemVersion = text;

    const auto version = lumaInfo(kLumaVersion);
    if (version && *version != 0) {
        info.lumaVersion = static_cast<std::uint32_t>(*version);
        if (const auto sd = lumaInfo(kLumaIsSdMode)) info.lumaOnSd = *sd == 1;
    }
    return info;
}

}  // namespace trinity::ctr
