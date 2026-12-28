#include "platform/ctr/launcher.hpp"

#include "domain/language.hpp"

#include <3ds.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <ctime>
#include <sys/stat.h>
#include <utility>

#include "infrastructure/storage/log_file.hpp"

// gba/build/*.firm, embedded by the Makefile.
extern "C" {
extern const u8 agb_o3ds_firm[];
extern const u32 agb_o3ds_firm_size;
extern const u8 agb_n3ds_firm[];
extern const u32 agb_n3ds_firm_size;
}

namespace trinity::ctr {

namespace {

constexpr u32 kAgbFirm = 0x00000202;           // Luma adds the New 3DS bit itself
constexpr u32 kFirmParamsSize = 0x1000;

const GbaEnginePaths kEnginePaths = {
    "sdmc:/luma/config.ini",
    "sdmc:/luma/agb.firm",
    "sdmc:/trinity/launch-gba.txt",
    "sdmc:/trinity/config/agb-firm.txt",
    "sdmc:/luma/agb.firm.trinity",  // beside its final name
};

// The engine imitates what Luma expects of Nintendo's GBA firmware, and that was checked in these two versions only.
u64 openedAt = svcGetSystemTick();  // when the game was chosen, to see which step takes long

void log(const std::string& line) { 
    const u64 ms = (svcGetSystemTick() - openedAt) / static_cast<u64>(CPU_TICKS_PER_MSEC);
    appendLog("sdmc:/trinity/log.txt", "trinity " + std::to_string(ms) + " ms: " + line);
}

std::string code(Result result);

// The console's own clock, which goes on through the switch: the engine writes the same one in the log. Only read, and
// only for the log: whatever goes wrong here changes nothing else.
std::string stamp() {
    srvSetBlockingPolicy(true);  // "true" is not to wait
    const Result ready = mcuHwcInit();
    srvSetBlockingPolicy(false);
    if (R_FAILED(ready)) return "sem relogio " + code(ready);
    u8 time[3] = {}, ticks[2] = {};  // seconds, minutes and hours in BCD; then 1/32768 of a second
    Result result = MCUHWC_ReadRegister(0x30, time, sizeof(time));
    if (R_SUCCEEDED(result)) result = MCUHWC_ReadRegister(0x3D, ticks, sizeof(ticks));
    mcuHwcExit();
    if (R_FAILED(result)) return "sem relogio " + code(result);
    char text[24];
    std::snprintf(text, sizeof(text), "%02X:%02X:%02X+%02X%02X", time[2], time[1], time[0], ticks[1], ticks[0]);
    return text;
}

std::string code(Result result) {
    char text[16];
    std::snprintf(text, sizeof(text), "0x%08lX", static_cast<unsigned long>(result));
    return text;
}

std::string lumaProblem(const ConsoleInfo& console) {
    const u32 version = console.lumaVersion.value_or(0) >> 16;
    if (version != 0x0D04 && version != 0x0D05) return say("GBA: only tested with Luma 13.4 and 13.5", "GBA: só conferi o Luma 13.4 e o 13.5");
    if (!console.lumaOnSd.value_or(false)) return say("GBA: Luma must start from the SD card", "GBA: o Luma precisa iniciar pelo cartão SD");
    return {};
}

// Runs `work` in a second thread so the screen keeps moving. The caller owns everything `work` uses and waits for it.
void whileDrawing(const std::function<void()>& draw, const std::function<void()>& work) {
    struct Job {
        const std::function<void()>& work;
        std::atomic<bool> done{false};
    } job{work};
    s32 priority = 0x30;
    svcGetThreadPriority(&priority, CUR_THREAD_HANDLE);
    // Below this thread, which sleeps most of each frame waiting for the screen.
    const Thread thread = threadCreate([](void* argument) {
        Job& mine = *static_cast<Job*>(argument);
        mine.work();
        mine.done = true;
    }, &job, 64 * 1024, std::min<s32>(priority + 1, 0x3F), -2, false);
    if (!thread) return work();
    while (!job.done) draw();
    threadJoin(thread, U64_MAX);
    threadFree(thread);
}

// Physical addresses of both buffers of the top screen, then of the bottom one: Luma must not load anything there.
std::string pictureAddresses() {
    std::string text;
    for (const gfxScreen_t screen : {GFX_TOP, GFX_BOTTOM}) {
        for (const bool shown : {true, false}) {
            gfxSetDoubleBuffering(screen, !shown);  // without it, the buffer to draw on is the one on the screen
            char address[12];
            std::snprintf(address, sizeof(address), "%08lX ", osConvertVirtToPhys(gfxGetFramebuffer(screen, GFX_LEFT, nullptr, nullptr)));
            text += address;
        }
    }
    return text;
}

}  // namespace

Launcher::Launcher(const ConsoleInfo& console) : console_(console), engine_(kEnginePaths) {
    if (const std::string last = engine_.lastLaunch(); !last.empty()) log("de volta as " + stamp() + ", na abertura anterior " + last);
    if (!engine_.clean()) log("sobrou arquivo da abertura anterior");  // open() checks again and tells the player
}

Launcher::~Launcher() {
    if (takePrepared()) engine_.clean();  // no game was opened: nothing stays in the luma folder
}

void Launcher::prepare() {
    bool isNew = false;
    if (std::exchange(asked_, true) || !lumaProblem(console_).empty() || !engine_.externalFirmsEnabled() || R_FAILED(APT_CheckNew3DS(&isNew))) return;
    isNew_ = isNew;
    s32 priority = 0x30;
    svcGetThreadPriority(&priority, CUR_THREAD_HANDLE);
    // Below the covers. Without a thread, open() does it all.
    thread_ = threadCreate([](void* argument) {
        Launcher& mine = *static_cast<Launcher*>(argument);
        const u64 began = osGetTime();
        mine.prepared_ = mine.engine_.prepare(mine.isNew_ ? agb_n3ds_firm : agb_o3ds_firm, mine.isNew_ ? agb_n3ds_firm_size : agb_o3ds_firm_size);
        mine.prepareMs_ = osGetTime() - began;
    }, this, 32 * 1024, std::min<s32>(priority + 2, 0x3F), -2, false);
}

bool Launcher::takePrepared() {
    if (thread_) {
        threadJoin(thread_, U64_MAX);
        threadFree(thread_);
        thread_ = nullptr;
    }
    return std::exchange(prepared_, false);
}

std::string Launcher::open(const GameEntry& game, const std::function<void()>& draw, const std::function<void()>& leave) {
    openedAt = svcGetSystemTick();
    log("versao " TRINITY_VERSION ", abrir " + game.path);
    log("imagens das telas em " + pictureAddresses());
    const std::string problem = start(game, draw, leave);
    log(problem.empty() ? "saindo para o jogo" : problem);
    return problem;
}

std::string Launcher::start(const GameEntry& game, const std::function<void()>& draw, const std::function<void()>& leave) {
    if (game.availability == Availability::Invalid) return say("The file is unreadable: it cannot be opened", "O arquivo está ilegível: não dá para abrir");
    if (game.availability == Availability::Missing) return say("Game not found on the SD card", "Jogo não encontrado no cartão");
    if (const std::string problem = lumaProblem(console_); !problem.empty()) return problem;
    if (!engine_.externalFirmsEnabled()) return say("GBA: turn on \"external FIRMs\" in Luma", "GBA: ligue \"external FIRMs\" no Luma");
    return openGba(game.path, draw, leave);
}

std::string Launcher::openGba(const std::string& path, const std::function<void()>& draw, const std::function<void()>& leave) {
    bool isNew = false;
    if (R_FAILED(APT_CheckNew3DS(&isNew))) return say("Could not tell the console model", "Não consegui saber o modelo do console");
    if (const Result result = pmAppInit(); R_FAILED(result)) {
        log("pm:app " + code(result));
        return say("The system did not allow the switch to GBA", "O sistema não liberou a troca para o GBA");
    }

    // Nothing may interrupt between placing the engine and the switch.
    aptSetHomeAllowed(false);
    aptSetSleepAllowed(false);
    mkdir("sdmc:/trinity", 0777);  // usually there already, from the preferences
    mkdir("sdmc:/trinity/config", 0777);
    char clock[8] = {};
    const std::time_t now = std::time(nullptr);
    if (const std::tm* local = std::localtime(&now)) std::strftime(clock, sizeof(clock), "%H:%M", local);
    std::string problem;
    bool ready = false;
    whileDrawing(draw, [&] {
        ready = takePrepared();
        problem = engine_.install(path, clock, isNew ? agb_n3ds_firm : agb_o3ds_firm, isNew ? agb_n3ds_firm_size : agb_o3ds_firm_size, ready);
    });
    log(ready ? "motor ja estava no cartao, feito antes em " + std::to_string(prepareMs_) + " ms" : "motor gravado agora");
    if (problem.empty()) {
        alignas(4) static const u8 params[kFirmParamsSize] = {};  // the engine reads the game from its own file
        log((isNew ? "motor New 3DS gravado, pedindo a troca as " : "motor Old 3DS gravado, pedindo a troca as ") + stamp());
        leave();
        draw(), draw();  // the second waits for the first to reach the screen, where it stays during the switch
        const Result result = PMAPP_LaunchFIRMSetParams(kAgbFirm, sizeof(params), params);
        if (R_SUCCEEDED(result)) {
            // The system now closes every application. Leave when asked, without jumping anywhere else.
            aptClearChainloader();
            while (aptMainLoop()) draw();
            pmAppExit();
            return {};
        }
        log("troca recusada " + code(result));
        engine_.clean();
        problem = say("The system refused the switch to GBA", "O sistema recusou a troca para o GBA");
    }
    pmAppExit();
    aptSetHomeAllowed(true);
    aptSetSleepAllowed(true);
    return problem;
}

}  // namespace trinity::ctr
