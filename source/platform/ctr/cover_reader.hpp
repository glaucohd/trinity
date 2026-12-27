#pragma once

#include <3ds.h>

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace trinity::ctr {

// Reads covers from the card in a thread of its own: the card may be busy with a download, and the screen must not wait.
// One cover at a time: request(), then take() once it is there. Only the screen's thread calls these.
class CoverReader {
public:
    explicit CoverReader(std::string folder);
    ~CoverReader();
    CoverReader(const CoverReader&) = delete;
    CoverReader& operator=(const CoverReader&) = delete;

    bool idle() const { return state_ == State::Idle; }
    bool ready() const { return state_ == State::Ready; }
    const std::string& code() const { return code_; }  // of the last request
    void request(const std::string& code);             // only while idle
    std::vector<std::uint8_t> take();                  // only once ready; empty if there is no such cover

private:
    enum class State { Idle, Reading, Ready };
    void run();

    const std::string folder_;
    std::string code_;                  // these two belong to the thread while Reading
    std::vector<std::uint8_t> pixels_;
    std::atomic<State> state_{State::Idle};
    std::atomic<bool> stopping_{false};
    LightEvent wake_;
    Thread thread_ = nullptr;
};

}  // namespace trinity::ctr
