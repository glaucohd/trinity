#include "infrastructure/storage/gba_engine_files.hpp"

#include "domain/language.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <optional>
#include <sys/stat.h>
#include <utility>

namespace trinity {

namespace {
// The engine builds the names of the save and of the settings from this one, in 512-byte buffers.
constexpr std::size_t kMaxPath = 480;
constexpr std::size_t kMaxName = 230;

enum class Presence { Absent, Present, Unknown };

Presence look(const std::string& path) {
    struct stat info{};
    if (stat(path.c_str(), &info) == 0) return Presence::Present;
    return errno == ENOENT ? Presence::Absent : Presence::Unknown;
}

bool removeIfPresent(const std::string& path) {
    const Presence found = look(path);
    return found == Presence::Absent || (found == Presence::Present && std::remove(path.c_str()) == 0);
}

struct Fingerprint {
    std::size_t size = 0;
    std::uint32_t hash = 2166136261u;  // FNV-1a: tells files apart, it is not a security check

    void add(const std::uint8_t* data, std::size_t count) {
        for (std::size_t i = 0; i < count; ++i) hash = (hash ^ data[i]) * 16777619u;
        size += count;
    }
    std::string text() const {
        char out[40];
        std::snprintf(out, sizeof(out), "%lu %08lX", static_cast<unsigned long>(size), static_cast<unsigned long>(hash));
        return out;
    }
};

std::optional<Fingerprint> fingerprint(const std::string& path) {
    std::FILE* file = std::fopen(path.c_str(), "rb");
    if (!file) return std::nullopt;
    Fingerprint print;
    static std::uint8_t data[4096];
    while (const std::size_t count = std::fread(data, 1, sizeof(data), file)) print.add(data, count);
    const bool failed = std::ferror(file) != 0;
    if (std::fclose(file) != 0 || failed) return std::nullopt;
    return print;
}

std::optional<std::string> readShort(const std::string& path) {
    std::FILE* file = std::fopen(path.c_str(), "rb");
    if (!file) return std::nullopt;
    char data[64];
    const std::size_t size = std::fread(data, 1, sizeof(data), file);
    const bool failed = std::ferror(file) != 0;
    if (std::fclose(file) != 0 || failed) return std::nullopt;
    return std::string(data, size);
}

bool store(const std::string& path, const std::uint8_t* data, std::size_t size) {
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (!file) return false;
    const bool written = std::fwrite(data, 1, size, file) == size;
    if (std::fclose(file) != 0 || !written) return false;
    Fingerprint expected;
    expected.add(data, size);
    const auto stored = fingerprint(path);
    return stored && stored->text() == expected.text();
}

bool store(const std::string& path, const std::string& text) {
    return store(path, reinterpret_cast<const std::uint8_t*>(text.data()), text.size());
}
}  // namespace

GbaEngineFiles::GbaEngineFiles(GbaEnginePaths paths) : paths_(std::move(paths)) {}

bool GbaEngineFiles::externalFirmsEnabled() const {
    std::FILE* file = std::fopen(paths_.lumaConfig.c_str(), "rb");
    if (!file) return false;
    bool enabled = false;
    char line[256];
    while (std::fgets(line, sizeof(line), file)) {
        int value = 0;
        if (std::sscanf(line, " enable_external_firm_and_modules = %d", &value) == 1) enabled = value == 1;
    }
    std::fclose(file);
    return enabled;
}

std::string GbaEngineFiles::lastLaunch() const {
    if (look(paths_.note) != Presence::Present) return {};
    if (look(paths_.launch) == Presence::Absent) return "o motor chegou a ler o jogo";
    return look(paths_.firm) == Presence::Present ? "o motor nem chegou a ler o jogo" : "a preparacao foi interrompida";
}

bool GbaEngineFiles::clean() const { return removeIfPresent(paths_.temp) && cleanLaunch(); }

bool GbaEngineFiles::prepare(const std::uint8_t* firm, std::size_t size) const { return store(paths_.temp, firm, size); }

bool GbaEngineFiles::cleanLaunch() const {
    if (!removeIfPresent(paths_.launch)) return false;
    const Presence noted = look(paths_.note);
    if (noted == Presence::Absent) return true;
    const auto ours = readShort(paths_.note);
    const Presence found = look(paths_.firm);
    if (noted == Presence::Unknown || !ours || found == Presence::Unknown) return false;
    if (found == Presence::Present) {
        const auto current = fingerprint(paths_.firm);
        if (!current) return false;
        if (current->text() == *ours && std::remove(paths_.firm.c_str()) != 0) return false;
    }
    return std::remove(paths_.note.c_str()) == 0;
}

std::string GbaEngineFiles::install(const std::string& romPath, const std::string& clock, const std::uint8_t* firm, std::size_t size, bool prepared) const {
    if (romPath.empty() || romPath.size() > kMaxPath || romPath.size() - (romPath.rfind('/') + 1) > kMaxName ||
        romPath.find_first_of("\r\n\t") != std::string::npos) {
        return say("This file name is not accepted", "Esse nome de arquivo não é aceito");
    }
    Fingerprint print;
    print.add(firm, size);
    if (prepared) {  // some time went by: a damaged copy must never get the final name
        const auto kept = fingerprint(paths_.temp);
        prepared = kept && kept->text() == print.text();
    }
    if (!(prepared ? cleanLaunch() : clean())) return say("Could not prepare the SD card", "Não consegui preparar o cartão");
    if (look(paths_.firm) != Presence::Absent) return clean(), say("There is another agb.firm in the luma folder", "Já existe outro agb.firm na pasta luma");

    // The note goes before the file it describes, and the file arrives whole through a rename: whenever the console
    // loses power, the next start knows what is ours.
    if ((prepared || prepare(firm, size)) && store(paths_.launch, romPath + "\n" + clock + "\n" + say("en", "pt") + "\n") && store(paths_.note, print.text()) &&
        std::rename(paths_.temp.c_str(), paths_.firm.c_str()) == 0) {
        const auto placed = fingerprint(paths_.firm);
        if (placed && placed->text() == print.text()) return {};
        std::remove(paths_.firm.c_str());  // ours, and damaged: there was no file here a moment ago
    }
    clean();
    return say("The SD card refused the file", "O cartão não aceitou a gravação");
}

}  // namespace trinity
