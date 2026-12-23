#include "core/AutoUpdater.hpp"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "raylib.h"

#ifdef PLATFORM_WEB
#include <emscripten/emscripten.h>
#endif

namespace ec {

bool AutoUpdater::ParseSemVer(const std::string& ver, int& maj, int& min, int& pat) {
    maj = 0; min = 0; pat = 0;
    size_t i = 0;
    while (i < ver.size() && std::isspace(static_cast<unsigned char>(ver[i]))) ++i;
    if (i < ver.size() && (ver[i] == 'v' || ver[i] == 'V')) ++i;
    if (i >= ver.size() || !std::isdigit(static_cast<unsigned char>(ver[i]))) return false;

    int parts[3] = {0, 0, 0};
    for (int p = 0; p < 3; ++p) {
        if (i >= ver.size() || !std::isdigit(static_cast<unsigned char>(ver[i]))) {
            if (p == 0) return false;
            break;
        }
        int val = 0;
        while (i < ver.size() && std::isdigit(static_cast<unsigned char>(ver[i]))) {
            val = val * 10 + (ver[i] - '0');
            ++i;
        }
        parts[p] = val;
        if (p < 2 && i < ver.size() && ver[i] == '.') {
            ++i;
        } else {
            break;
        }
    }
    maj = parts[0]; min = parts[1]; pat = parts[2];
    return true;
}

bool AutoUpdater::IsNewerVersion(const std::string& candidate, const std::string& current) {
    int cMaj = 0, cMin = 0, cPat = 0;
    int iMaj = 0, iMin = 0, iPat = 0;
    if (!ParseSemVer(candidate, cMaj, cMin, cPat)) return false;
    if (!ParseSemVer(current, iMaj, iMin, iPat)) return false;
    if (cMaj != iMaj) return cMaj > iMaj;
    if (cMin != iMin) return cMin > iMin;
    return cPat > iPat;
}

std::string AutoUpdater::ExtractJsonStringField(const std::string& json, const char* key) {
    if (!key) return "";
    const std::string needle = std::string("\"") + key + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return "";
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos) return "";
    pos = json.find('"', pos + 1);
    if (pos == std::string::npos) return "";
    const size_t end = json.find('"', pos + 1);
    if (end == std::string::npos || end <= pos + 1) return "";
    return json.substr(pos + 1, end - (pos + 1));
}

void AutoUpdater::Init(const std::string& installedVersion) {
    installedVersion_ = installedVersion;
    latestVersion_.clear();
    status_ = UpdateStatus::Idle;
    initialCheckDone_ = false;
    startupTimer_ = 2.0f;
    intervalTimer_ = kDefaultIntervalSec;
    checkInFlight_ = false;

#ifdef PLATFORM_WEB
    const int saved = EM_ASM_INT({
        try {
            var v = window.localStorage.getItem('ec_auto_update');
            if (v === '0') return 0;
        } catch (e) {}
        return 1;
    });
    autoUpdateEnabled_ = (saved != 0);

    EM_ASM({
        if (!window._ecUpdateInit) {
            window._ecUpdateInit = true;
            window._ecUpdateState = 0; // 0=idle, 1=checking, 2=ok, 3=fail
            window._ecUpdateVer = "";
            window._ecVisDirty = 0;
            document.addEventListener('visibilitychange', function() {
                if (!document.hidden) window._ecVisDirty = 1;
            });
        }
    });
#else
    autoUpdateEnabled_ = true;
#endif
}

void AutoUpdater::Shutdown() {
#ifndef PLATFORM_WEB
    if (worker_.joinable()) {
        worker_.join();
    }
#endif
    checkInFlight_ = false;
}

void AutoUpdater::SetAutoUpdateEnabled(bool enabled) {
    autoUpdateEnabled_ = enabled;
#ifdef PLATFORM_WEB
    EM_ASM({
        try {
            window.localStorage.setItem('ec_auto_update', $0 ? '1' : '0');
        } catch (e) {}
    }, enabled ? 1 : 0);
#endif
}

std::string AutoUpdater::StatusLabel() const {
    switch (status_) {
        case UpdateStatus::Idle:              return "Not checked";
        case UpdateStatus::Checking:          return "Checking...";
        case UpdateStatus::UpToDate:          return "Up to date";
        case UpdateStatus::UpdateAvailable:   return "Update available!";
        case UpdateStatus::DeferredUntilIdle: return "Staged (next load)";
        case UpdateStatus::CheckFailed:       return "Offline / unavailable";
        default:                              return "Unknown";
    }
}

void AutoUpdater::ApplyCheckResult(bool ok, const std::string& fetchedVersion) {
    checkInFlight_ = false;
    if (!ok || fetchedVersion.empty()) {
        status_ = UpdateStatus::CheckFailed;
        return;
    }
    latestVersion_ = fetchedVersion;
    if (IsNewerVersion(latestVersion_, installedVersion_)) {
        status_ = UpdateStatus::UpdateAvailable;
    } else {
        status_ = UpdateStatus::UpToDate;
    }
}

void AutoUpdater::CheckNow() {
    if (checkInFlight_) return;
    checkInFlight_ = true;
    status_ = UpdateStatus::Checking;
    intervalTimer_ = kDefaultIntervalSec;

#ifdef PLATFORM_WEB
    EM_ASM({
        window._ecUpdateState = 1;
        window._ecUpdateVer = "";
        var bust = Date.now();
        fetch('./version.json?t=' + bust, { cache: 'no-store' })
            .then(function(r) { if (!r.ok) throw new Error('status'); return r.json(); })
            .then(function(j) {
                if (j && j.version) {
                    window._ecUpdateVer = String(j.version);
                    window._ecUpdateState = 2;
                } else {
                    throw new Error('empty');
                }
            })
            .catch(function() {
                fetch('https://api.github.com/repos/p4kk4s4n/embercrest/releases/latest', { cache: 'no-store' })
                    .then(function(r) { if (!r.ok) throw new Error('status'); return r.json(); })
                    .then(function(j) {
                        if (j && j.tag_name) {
                            window._ecUpdateVer = String(j.tag_name);
                            window._ecUpdateState = 2;
                        } else {
                            window._ecUpdateState = 3;
                        }
                    })
                    .catch(function() { window._ecUpdateState = 3; });
            });
    });
#else
    if (worker_.joinable()) worker_.join();
    workerDone_.store(false);
    worker_ = std::thread([this]() {
        std::string body;
        const char* cmd =
#if defined(_WIN32)
            "curl -fsSL --max-time 6 -H \"Accept: application/vnd.github+json\" https://api.github.com/repos/p4kk4s4n/embercrest/releases/latest 2>NUL";
        FILE* pipe = _popen(cmd, "r");
#else
            "curl -fsSL --max-time 6 -H \"Accept: application/vnd.github+json\" https://api.github.com/repos/p4kk4s4n/embercrest/releases/latest 2>/dev/null";
        FILE* pipe = popen(cmd, "r");
#endif
        if (pipe) {
            char buf[512];
            while (std::fgets(buf, sizeof(buf), pipe) != nullptr) {
                body.append(buf);
                if (body.size() > 65536) break;
            }
#if defined(_WIN32)
            _pclose(pipe);
#else
            pclose(pipe);
#endif
        }
        const std::string tag = ExtractJsonStringField(body, "tag_name");
        {
            std::lock_guard<std::mutex> lock(resultMutex_);
            workerOk_ = !tag.empty();
            workerVersion_ = tag;
        }
        workerDone_.store(true);
    });
#endif
}

void AutoUpdater::InstallOrOpenUpdate() {
#ifdef PLATFORM_WEB
    EM_ASM({
        var u = new URL(window.location.href);
        u.searchParams.set('v', String(Date.now()));
        if ('caches' in window) {
            caches.keys().then(function(keys) {
                return Promise.all(keys.map(function(k) { return caches.delete(k); }));
            }).finally(function() { window.location.replace(u.toString()); });
        } else {
            window.location.replace(u.toString());
        }
    });
#else
    OpenURL(kReleasesUrl);
#endif
}

void AutoUpdater::Update(float dt, bool isUserBusy) {
    if (!initialCheckDone_) {
        startupTimer_ -= dt;
        if (startupTimer_ <= 0.0f) {
            initialCheckDone_ = true;
            if (autoUpdateEnabled_) CheckNow();
        }
    } else if (autoUpdateEnabled_) {
        intervalTimer_ -= dt;
        if (intervalTimer_ <= 0.0f) {
            CheckNow();
        }
    }

#ifdef PLATFORM_WEB
    const int visDirty = EM_ASM_INT({
        var d = window._ecVisDirty ? 1 : 0;
        window._ecVisDirty = 0;
        return d;
    });
    if (visDirty && autoUpdateEnabled_ && !checkInFlight_) {
        CheckNow();
    }
    if (checkInFlight_) {
        const int st = EM_ASM_INT({ return window._ecUpdateState || 0; });
        if (st == 2) {
            char buf[64]{};
            EM_ASM({
                var s = String(window._ecUpdateVer || '');
                stringToUTF8(s, $0, $1);
                window._ecUpdateState = 0;
            }, buf, static_cast<int>(sizeof(buf)));
            ApplyCheckResult(true, std::string(buf));
            if (status_ == UpdateStatus::UpdateAvailable && autoUpdateEnabled_) {
                if (!isUserBusy) InstallOrOpenUpdate();
                else status_ = UpdateStatus::DeferredUntilIdle;
            }
        } else if (st == 3) {
            EM_ASM({ window._ecUpdateState = 0; });
            ApplyCheckResult(false, "");
        }
    } else if (status_ == UpdateStatus::DeferredUntilIdle && autoUpdateEnabled_ && !isUserBusy) {
        InstallOrOpenUpdate();
    }
#else
    (void)isUserBusy;
    if (checkInFlight_ && workerDone_.load()) {
        bool ok = false;
        std::string ver;
        {
            std::lock_guard<std::mutex> lock(resultMutex_);
            ok = workerOk_;
            ver = workerVersion_;
        }
        if (worker_.joinable()) worker_.join();
        ApplyCheckResult(ok, ver);
    }
#endif
}

} // namespace ec
