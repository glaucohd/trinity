#include "platform/ctr/cover_reader.hpp"

#include <algorithm>
#include <utility>

#include "infrastructure/storage/cover_file.hpp"

namespace trinity::ctr {

CoverReader::CoverReader(std::string folder) : folder_(std::move(folder)) {
    LightEvent_Init(&wake_, RESET_ONESHOT);
    s32 priority = 0x30;
    svcGetThreadPriority(&priority, CUR_THREAD_HANDLE);
    // Below the screen's thread and above the downloads.
    thread_ = threadCreate([](void* argument) { static_cast<CoverReader*>(argument)->run(); }, this, 32 * 1024,
                           std::min<s32>(priority + 1, 0x3F), -2, false);
}

CoverReader::~CoverReader() {
    if (!thread_) return;
    stopping_ = true;
    LightEvent_Signal(&wake_);
    threadJoin(thread_, U64_MAX);
    threadFree(thread_);
}

void CoverReader::request(const std::string& code) {
    code_ = code;
    state_ = State::Reading;
    if (thread_) {
        LightEvent_Signal(&wake_);
    } else {  // no memory for a thread: slower, but the covers still show
        pixels_ = readCover(folder_ + "/" + code_ + ".cover");
        addHalf(pixels_);
        state_ = State::Ready;
    }
}

std::vector<std::uint8_t> CoverReader::take() {
    std::vector<std::uint8_t> pixels = std::exchange(pixels_, {});
    state_ = State::Idle;
    return pixels;
}

void CoverReader::run() {
    while (true) {
        LightEvent_Wait(&wake_);
        if (stopping_) return;
        pixels_ = readCover(folder_ + "/" + code_ + ".cover");
        addHalf(pixels_);
        state_ = State::Ready;
    }
}

}  // namespace trinity::ctr
