#pragma once

#include <atomic>
#include <string>

#ifndef PLATFORM_WEB
#include <thread>
#endif

namespace ec {

enum class UpdateStatus : int {
    Idle = 0,
    Checking,
    UpToDate,
    UpdateAvailable,
    DeferredUntilIdle,
    CheckFailed
};

// Settings-based automatic app update checker & safe installer (Web & Desktop).
// Synchronizes against version.json (Web/Pages) and GitHub Releases API (Desktop & Web fallback).
class AutoUpdater {
public:
    static constexpr const char* kRepoSlug    = "p4kk4s4n/embercrest";
    static constexpr const char* kReleasesUrl = "https://github.com/p4kk4s4n/embercrest/releases/latest";
    static constexpr float kDefaultIntervalSec = 900.0f; // 15 minutes

    // Pure CPU SemVer comparison helpers (unit-tested headless in embercrest_tests)
    static bool ParseSemVer(const std::string& ver, int& maj, int& min, int& pat);
    static bool IsNewerVersion(const std::string& candidate, const std::string& current);
    static std::string ExtractJsonStringField(const std::string& json, const char* key);

    void Init(const std::string& installedVersion);
    void Shutdown();

    // Call once per frame; isUserBusy = true when dialogue/menus have active input (defers auto-reload)
    void Update(float dt, bool isUserBusy);

    void CheckNow();
    void InstallOrOpenUpdate();

    void SetAutoUpdateEnabled(bool enabled);
    bool IsAutoUpdateEnabled() const { return autoUpdateEnabled_; }
    void ToggleAutoUpdate() { SetAutoUpdateEnabled(!autoUpdateEnabled_); }

    UpdateStatus Status() const { return status_; }
    const std::string& InstalledVersion() const { return installedVersion_; }
    const std::string& LatestVersion() const { return latestVersion_; }
    std::string StatusLabel() const;
    bool HasUpdate() const { return status_ == UpdateStatus::UpdateAvailable || status_ == UpdateStatus::DeferredUntilIdle; }

private:
    void ApplyCheckResult(bool ok, const std::string& fetchedVersion);

    std::string installedVersion_ = "1.1.0";
    std::string latestVersion_    = "";
    bool autoUpdateEnabled_       = true;
    UpdateStatus status_          = UpdateStatus::Idle;
    bool initialCheckDone_        = false;
    float startupTimer_           = 2.0f;  // Delay startup fetch so boot never stalls
    float intervalTimer_          = kDefaultIntervalSec;
    bool checkInFlight_           = false;

#ifndef PLATFORM_WEB
    std::thread worker_;
    std::atomic<bool> workerDone_{false};
    bool workerOk_ = false;       // Written only by worker before workerDone_=true (release); read after join()/acquire
    std::string workerVersion_;
#endif
};

} // namespace ec
