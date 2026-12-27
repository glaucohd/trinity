#include "platform/ctr/cover_downloader.hpp"

#include <sys/select.h>  // curl needs it and does not ask for it
#include <sys/stat.h>

#include <curl/curl.h>
#include <png.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <malloc.h>
#include <memory>
#include <string_view>
#include <utility>

#include "domain/box_name.hpp"
#include "infrastructure/storage/cover_file.hpp"
#include "infrastructure/storage/log_file.hpp"

// assets/data, embedded by the Makefile.
extern "C" {
extern const u8 boxes_txt[];
extern const u32 boxes_txt_size;
extern const u8 roots_pem[];
extern const u32 roots_pem_size;
}

namespace trinity::ctr {

namespace {

constexpr const char* kSite = "https://raw.githubusercontent.com/libretro-thumbnails/Nintendo_-_Game_Boy_Advance/master/Named_Boxarts/";
constexpr std::size_t kLargest = 1536 * 1024;
constexpr u32 kSocketBuffer = 0x100000;
constexpr int kTries = 3;

void log(const std::string& line) { appendLog("sdmc:/trinity/log.txt", "capas: " + line); }

bool exists(const std::string& path) {
    struct stat info{};
    return stat(path.c_str(), &info) == 0;
}

// Running out of memory must only cost a cover, and a std::vector would close the app: no exceptions here.
template <typename T>
using Buffer = std::unique_ptr<T, decltype(&std::free)>;

struct Picture {
    Buffer<u8> data{static_cast<u8*>(std::malloc(kLargest)), &std::free};
    std::size_t size = 0;
};

std::size_t receive(char* data, std::size_t size, std::size_t count, void* target) {
    auto& picture = *static_cast<Picture*>(target);
    const std::size_t length = size * count;
    if (length > kLargest - picture.size) return 0;  // makes curl give up
    std::memcpy(picture.data.get() + picture.size, data, length);
    picture.size += length;
    return length;
}

bool makeFolder(const std::string& folder) {
    mkdir(folder.substr(0, folder.rfind('/')).c_str(), 0777);
    mkdir(folder.c_str(), 0777);
    struct stat info{};
    return stat(folder.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
}

int progress(void* stopping, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    return *static_cast<std::atomic<bool>*>(stopping) ? 1 : 0;
}

bool decode(const Picture& picture, u8* cover) {
    png_image image{};
    image.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_memory(&image, picture.data.get(), picture.size)) return false;
    bool made = false;
    if (image.width <= 1024 && image.height <= 1024 && boxShaped(image.width, image.height)) {
        image.format = PNG_FORMAT_RGB;
        const png_color black{};
        const Buffer<u8> rgb(static_cast<u8*>(std::malloc(PNG_IMAGE_SIZE(image))), &std::free);
        made = rgb && png_image_finish_read(&image, &black, rgb.get(), 0, nullptr) &&
               makeCover(rgb.get(), image.width, image.height, cover);
    }
    png_image_free(&image);
    return made;
}

}  // namespace

bool wifiConnected() {
    // The screen and the downloads may both ask, and acInit is not made for two threads at once.
    static LightLock lock = 1;  // what LightLock_Init leaves
    LightLock_Lock(&lock);
    u32 wifi = 0;
    bool ok = false;
    if (R_SUCCEEDED(acInit())) {
        ok = R_SUCCEEDED(ACU_GetWifiStatus(&wifi)) && wifi != 0;
        acExit();
    }
    LightLock_Unlock(&lock);
    return ok;
}

CoverDownloader::CoverDownloader(std::string folder) : folder_(std::move(folder)) { LightLock_Init(&lock_); }

void CoverDownloader::start(std::vector<std::string> codes) {
    cancel();
    join();
    if (codes.empty()) return;
    codes_ = std::move(codes);
    stopping_ = false;
    running_ = true;
    left_ = codes_.size();
    state_ = State::Working;
    s32 priority = 0x30;
    svcGetThreadPriority(&priority, CUR_THREAD_HANDLE);
    // Below the screen's thread, which sleeps most of each frame, and below CoverReader.
    thread_ = threadCreate([](void* argument) {
        auto& self = *static_cast<CoverDownloader*>(argument);
        self.run();
        self.running_ = false;
    }, this, 128 * 1024, std::min<s32>(priority + 2, 0x3F), -2, false);
    if (thread_) return;
    running_ = false;
    state_ = State::Idle;
}

void CoverDownloader::join() {
    if (!thread_) return;
    threadJoin(thread_, U64_MAX);
    threadFree(thread_);
    thread_ = nullptr;
}

std::vector<std::string> CoverDownloader::takeFinished() {
    LightLock_Lock(&lock_);
    std::vector<std::string> codes = std::exchange(finished_, {});
    LightLock_Unlock(&lock_);
    return codes;
}

void CoverDownloader::waitForQuiet() const {
    while (!quiet_ && !stopping_) svcSleepThread(20'000'000);
}

void CoverDownloader::run() {
    const std::string_view table(reinterpret_cast<const char*>(boxes_txt), boxes_txt_size);
    std::vector<std::pair<std::string, std::string>> wanted;  // code, name of the picture
    for (const std::string& code : codes_) {
        if (stopping_) break;
        const std::string_view name = findBoxName(table, code);
        if (!name.empty() && !exists(folder_ + "/" + code + ".cover")) wanted.emplace_back(code, name);
    }
    left_ = wanted.size();
    if (wanted.empty() || stopping_) {
        state_ = State::Idle;
        return;
    }
    if (!makeFolder(folder_)) {
        log("não consegui criar a pasta");
        state_ = State::Idle;
        return;
    }
    if (!wifiConnected()) {
        state_ = State::NoInternet;
        return;
    }

    State end = State::Idle;
    u32* const buffer = static_cast<u32*>(memalign(0x1000, kSocketBuffer));
    const bool random = R_SUCCEEDED(sslcInit(0));  // where mbedTLS gets its random numbers
    const bool network = buffer && R_SUCCEEDED(socInit(buffer, kSocketBuffer));
    const bool ready = random && network && curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK;
    Picture bytes;
    const Buffer<u8> cover(static_cast<u8*>(std::malloc(kCoverFileSize)), &std::free);
    CURL* const curl = ready && bytes.data && cover ? curl_easy_init() : nullptr;
    if (!curl) {
        log("a rede não abriu");
        end = State::NoInternet;
    } else {
        curl_blob roots{const_cast<u8*>(roots_pem), roots_pem_size, CURL_BLOB_NOCOPY};
        curl_easy_setopt(curl, CURLOPT_CAINFO_BLOB, &roots);
        curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "https");
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "Trinity");
        curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 20L);
        curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 200L);
        curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 20L);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, receive);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &bytes);
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, progress);
        curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &stopping_);
        int failures = 0, saved = 0;
        for (std::size_t i = 0; i < wanted.size() && !stopping_;) {
            const auto& [code, name] = wanted[i];
            char* const escaped = curl_easy_escape(curl, name.c_str(), name.size());
            if (!escaped) break;
            const std::string url = kSite + std::string(escaped) + ".png";
            curl_free(escaped);
            curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
            bytes.size = 0;
            const u64 began = osGetTime();
            const CURLcode result = curl_easy_perform(curl);
            if (stopping_) break;
            const u64 arrived = osGetTime();
            if (result != CURLE_OK && result != CURLE_HTTP_RETURNED_ERROR && result != CURLE_WRITE_ERROR) {
                log(code + ": " + curl_easy_strerror(result));
                if (++failures == kTries) {
                    end = State::NoInternet;
                    break;
                }
                for (int wait = 0; wait < 30 && !stopping_; ++wait) svcSleepThread(100'000'000);
                continue;
            }
            failures = 0;
            waitForQuiet();
            if (stopping_) break;
            const u64 started = osGetTime();
            const bool made = result == CURLE_OK && decode(bytes, cover.get());
            waitForQuiet();
            if (stopping_) break;
            const bool kept = made && writeCover(folder_ + "/" + code + ".cover", cover.get());
            log(code + (kept ? ": baixou em " : ": sem capa, ") + std::to_string(arrived - began) + " ms, preparou em " +
                std::to_string(osGetTime() - started) + " ms");
            if (kept) {
                ++saved;
                LightLock_Lock(&lock_);
                finished_.push_back(code);
                LightLock_Unlock(&lock_);
            }
            left_ = wanted.size() - ++i;
        }
        curl_easy_cleanup(curl);
        log(std::to_string(saved) + " de " + std::to_string(wanted.size()));
    }
    if (ready) curl_global_cleanup();
    if (network) socExit();
    if (random) sslcExit();
    std::free(buffer);
    state_ = end;
}

}  // namespace trinity::ctr
