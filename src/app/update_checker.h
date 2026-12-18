#pragma once
// On-demand GitHub Releases update checker (strictly manual: zero background network traffic).
#include <windows.h>

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

namespace mc {

struct UpdateResult {
    enum class State { Idle, Checking, UpToDate, UpdateAvailable, Error };
    State state = State::Idle;
    std::string latestTag;
    std::string releaseUrl;
    std::string error;
};

class UpdateChecker {
public:
    static constexpr UINT kMsgUpdateChecked = WM_APP + 48;

    ~UpdateChecker() { cancelAndJoin(); }

    // Launches a one-shot HTTPS check to GitHub Releases API; posts kMsgUpdateChecked to `notify` when done.
    void checkAsync(HWND notify);
    UpdateResult snapshot() const;
    void cancelAndJoin();

private:
    mutable std::mutex mutex_;
    UpdateResult result_;
    std::atomic<bool> busy_{false};
    std::thread worker_;
};

}  // namespace mc
