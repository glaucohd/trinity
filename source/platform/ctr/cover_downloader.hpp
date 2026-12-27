#pragma once

#include <3ds.h>

#include <atomic>
#include <string>
#include <vector>

namespace trinity::ctr {

// The console is connected to a Wi-Fi network. It may still not reach the internet.
bool wifiConnected();

// Fetches missing box art from the libretro-thumbnails repository in a thread of its own, one picture at a time. Sends
// nothing but the name of the picture. Whatever goes wrong only leaves the game without a cover, and a line in the log.
class CoverDownloader {
public:
    enum class State { Idle, Working, NoInternet };

    explicit CoverDownloader(std::string folder);
    ~CoverDownloader() { cancel(), join(); }
    CoverDownloader(const CoverDownloader&) = delete;
    CoverDownloader& operator=(const CoverDownloader&) = delete;

    void start(std::vector<std::string> codes);  // "AGB-BPRE"; the ones that already have a file are skipped
    void cancel() { stopping_ = true; }           // returns at once; the current picture is dropped
    // While the player moves through the list, pictures are neither prepared nor written.
    void setQuiet(bool quiet) { quiet_ = quiet; }
    // The network must be closed before a game opens: cancel, wait for this to be false, then join.
    bool busy() const { return running_; }
    void join();

    State state() const { return state_; }
    int left() const { return left_; }
    std::vector<std::string> takeFinished();  // codes whose file is now on the card

private:
    void run();
    void waitForQuiet() const;

    const std::string folder_;
    std::vector<std::string> codes_;  // belongs to the thread while there is one
    std::vector<std::string> finished_;
    LightLock lock_;  // guards finished_
    Thread thread_ = nullptr;
    std::atomic<bool> stopping_{false};
    std::atomic<bool> quiet_{true};
    std::atomic<bool> running_{false};
    std::atomic<State> state_{State::Idle};
    std::atomic<int> left_{0};
};

}  // namespace trinity::ctr
