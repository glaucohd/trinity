#pragma once

#include <3ds.h>

#include <atomic>

#include "infrastructure/storage/preferences.hpp"

namespace trinity::ctr {

// Writes the preferences in a thread of its own: the card takes long enough to stop the screen for a moment.
// One writing at a time: start(), then finish() once it is ready. Only the screen's thread calls these.
class PreferencesWriter {
public:
    explicit PreferencesWriter(PreferencesStore& store);  // nobody else may save while this is not idle
    ~PreferencesWriter();
    PreferencesWriter(const PreferencesWriter&) = delete;
    PreferencesWriter& operator=(const PreferencesWriter&) = delete;

    bool idle() const { return state_ == State::Idle; }
    bool ready() const { return state_ == State::Ready; }
    const Preferences& writing() const { return next_; }  // while not idle
    void start(Preferences next);                         // only while idle
    void wait();                                          // until it is ready; only while not idle
    bool finish() { return state_ = State::Idle, saved_; }  // only once ready: whether the card took it

private:
    enum class State { Idle, Writing, Ready };
    void run();

    PreferencesStore& store_;
    Preferences next_;   // both threads only read it while Writing
    bool saved_ = false;  // belongs to the thread while Writing
    std::atomic<State> state_{State::Idle};
    std::atomic<bool> stopping_{false};
    LightEvent wake_, done_;
    Thread thread_ = nullptr;
};

}  // namespace trinity::ctr
