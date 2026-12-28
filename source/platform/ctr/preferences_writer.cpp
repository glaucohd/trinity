#include "platform/ctr/preferences_writer.hpp"

#include <algorithm>
#include <utility>

namespace trinity::ctr {

PreferencesWriter::PreferencesWriter(PreferencesStore& store) : store_(store) {
    LightEvent_Init(&wake_, RESET_ONESHOT);
    LightEvent_Init(&done_, RESET_ONESHOT);
    s32 priority = 0x30;
    svcGetThreadPriority(&priority, CUR_THREAD_HANDLE);
    thread_ = threadCreate([](void* argument) { static_cast<PreferencesWriter*>(argument)->run(); }, this, 32 * 1024,
                           std::min<s32>(priority + 1, 0x3F), -2, false);
}

PreferencesWriter::~PreferencesWriter() {
    if (!thread_) return;
    stopping_ = true;
    LightEvent_Signal(&wake_);  // what was asked before is written first
    threadJoin(thread_, U64_MAX);
    threadFree(thread_);
}

void PreferencesWriter::start(Preferences next) {
    next_ = std::move(next);
    state_ = State::Writing;
    if (thread_) {
        LightEvent_Signal(&wake_);
    } else {  // no memory for a thread: the screen waits, but nothing is lost
        saved_ = store_.save(next_);
        state_ = State::Ready;
    }
}

void PreferencesWriter::wait() {
    while (state_ == State::Writing) LightEvent_Wait(&done_);
}

void PreferencesWriter::run() {
    while (true) {
        LightEvent_Wait(&wake_);
        if (state_ == State::Writing) {
            saved_ = store_.save(next_);
            state_ = State::Ready;
            LightEvent_Signal(&done_);
        }
        if (stopping_) return;
    }
}

}  // namespace trinity::ctr
