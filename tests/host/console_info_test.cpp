#include "domain/console_info.hpp"
#include "domain/language.hpp"

#include <cstdio>
#include <string>

using namespace trinity;

namespace {
int failures = 0;

void expect(const char* what, const std::string& actual, const std::string& expected) {
    if (actual == expected) return;
    ++failures;
    std::printf("FAIL %s: got \"%s\", expected \"%s\"\n", what, actual.c_str(), expected.c_str());
}
}  // namespace

void testLibrary();
void testScanner();
void testPreferences();
void testBrowser();
void testGbaEngineFiles();
void testLogFile();
void testCatalogFile();
void testCovers();
void testCarousel();
void testGameInfo();
void testOldFolder();
void testCoverDownload();

int main() {
    language = Language::Portuguese;
    expect("old xl", describe(modelFromRaw(1)), "Old 3DS XL");
    expect("new xl", describe(modelFromRaw(4)), "New 3DS XL");
    expect("model out of range", describe(modelFromRaw(6)), "Desconhecido");
    expect("americas", describe(regionFromRaw(1)), "Américas");
    expect("region out of range", describe(regionFromRaw(7)), "Desconhecido");
    language = Language::English;
    expect("unknown in English", describe(modelFromRaw(6)), "Unknown");
    language = Language::Portuguese;

    ConsoleInfo info;
    expect("no luma", describeLuma(info), "Não detectado");
    info.lumaVersion = 0x0D050000;
    expect("luma without medium", describeLuma(info), "13.5");
    info.lumaOnSd = true;
    expect("luma on sd", describeLuma(info), "13.5 (pelo SD)");
    info.lumaVersion = 0x0D030300;
    info.lumaOnSd = false;
    expect("luma with build on nand", describeLuma(info), "13.3.3 (pela CTRNAND)");

    language = Language::English;

    std::printf(failures ? "%d failure(s)\n" : "10 checks passed\n", failures);
    testLibrary();
    testScanner();
    testPreferences();
    testBrowser();
    testGbaEngineFiles();
    testLogFile();
    testCatalogFile();
    testCovers();
    testCarousel();
    testGameInfo();
    testOldFolder();
    testCoverDownload();
    return failures ? 1 : 0;
}
