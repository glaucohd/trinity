#include "fixtures.hpp"
#include "infrastructure/storage/gba_engine_files.hpp"

using namespace trinity;
using namespace fixtures;

void testGbaEngineFiles() {
    TempDir dir;
    const auto luma = makeDir(dir.path + "/luma"), ours = makeDir(dir.path + "/ours");
    const GbaEnginePaths paths{luma + "/config.ini", luma + "/agb.firm", ours + "/launch", ours + "/note", ours + "/temp"};
    const GbaEngineFiles files(paths);
    std::string firm(176640, 'f');
    for (std::size_t i = 0; i < firm.size(); ++i) firm[i] = static_cast<char>(i * 31);
    const auto* data = reinterpret_cast<const std::uint8_t*>(firm.data());
    const std::string rom = "sdmc:/roms/gba/Ação.gba";
    const auto nothingLeft = [&] { return !exists(paths.launch) && !exists(paths.note) && !exists(paths.temp); };

    assert(!files.externalFirmsEnabled());
    writeFile(paths.lumaConfig, "[boot]\n; enable_external_firm_and_modules = 1\nenable_external_firm_and_modules = 0\n");
    assert(!files.externalFirmsEnabled());
    const std::string config = "[boot]\r\nautoboot_mode = off\r\nenable_external_firm_and_modules = 1\r\n";
    writeFile(paths.lumaConfig, config);
    assert(files.externalFirmsEnabled());

    assert(files.clean() && files.install(rom, "21:45", data, firm.size()).empty());
    assert(readFile(paths.firm) == firm && readFile(paths.launch) == rom + "\n21:45\nen\n" && !exists(paths.temp));
    assert(files.install(rom + "2", "21:45", data, firm.size()).empty() && readFile(paths.launch) == rom + "2\n21:45\nen\n");  // ours: replaced
    assert(files.clean() && !exists(paths.firm) && nothingLeft());

    // The engine started and removed its two files.
    assert(files.lastLaunch().empty() && files.install(rom, "21:45", data, firm.size()).empty());
    assert(files.lastLaunch() == "o motor nem chegou a ler o jogo");
    assert(std::remove(paths.firm.c_str()) == 0 && std::remove(paths.launch.c_str()) == 0);
    assert(files.lastLaunch() == "o motor chegou a ler o jogo" && files.clean() && nothingLeft());

    // Written ahead: the same result, also if the copy is gone or is not the engine any more.
    const auto ahead = [&] { return files.install(rom, "21:45", data, firm.size(), true); };
    assert(files.prepare(data, firm.size()) && readFile(paths.temp) == firm && !exists(paths.firm) && files.lastLaunch().empty());
    assert(ahead().empty() && readFile(paths.firm) == firm && readFile(paths.launch) == rom + "\n21:45\nen\n" && !exists(paths.temp));
    assert(files.prepare(data, firm.size()) && ahead().empty() && readFile(paths.firm) == firm && files.clean() && !exists(paths.firm) && nothingLeft());
    assert(ahead().empty() && readFile(paths.firm) == firm && files.clean() && nothingLeft());  // no copy: written now
    writeFile(paths.temp, "estragado");
    assert(ahead().empty() && readFile(paths.firm) == firm && files.clean() && nothingLeft());  // damaged: written again
    assert(files.prepare(data, firm.size()) && files.clean() && nothingLeft());

    // Someone else's file: refused, and kept.
    writeFile(paths.firm, "outro");
    assert(!files.install(rom, "21:45", data, firm.size()).empty() && readFile(paths.firm) == "outro" && nothingLeft());
    assert(files.prepare(data, firm.size()) && !ahead().empty() && readFile(paths.firm) == "outro" && nothingLeft());
    writeFile(paths.note, "176640 00000000");
    assert(files.clean() && readFile(paths.firm) == "outro" && nothingLeft());
    assert(std::remove(paths.firm.c_str()) == 0);

    // Power lost with the copy half written.
    writeFile(paths.temp, firm.substr(0, 100));
    writeFile(paths.launch, rom);
    assert(files.clean() && nothingLeft());

    for (const auto& bad : {std::string(), std::string("a\nb"), std::string("a\tb"), std::string(481, 'x'), "sdmc:/" + std::string(231, 'x')}) {
        assert(!files.install(bad, "21:45", data, firm.size()).empty() && !exists(paths.firm) && nothingLeft());
    }
    auto noLuma = paths;
    noLuma.firm = dir.path + "/none/agb.firm";
    assert(!GbaEngineFiles(noLuma).install(rom, "21:45", data, firm.size()).empty() && nothingLeft());
    assert(readFile(paths.lumaConfig) == config);  // never written
    std::puts("GBA engine files: install, cleanup, foreign files and interruptions passed");
}
