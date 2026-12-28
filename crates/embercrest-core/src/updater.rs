use std::sync::atomic::{AtomicBool, Ordering};

use crate::config::APP_VERSION;

pub const DEFAULT_CHECK_INTERVAL_SEC: f32 = 900.0;

#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash)]
pub enum UpdateStatus {
    #[default]
    Idle = 0,
    Checking = 1,
    UpToDate = 2,
    UpdateAvailable = 3,
    Error = 4,
}

/// Lock-free version checker (zero `std::mutex` ABI risk across platforms).
pub struct AutoUpdater {
    installed_version: String,
    latest_version: String,
    status: UpdateStatus,
    auto_update_enabled: AtomicBool,
    check_in_progress: AtomicBool,
    pending_install: AtomicBool,
    elapsed_since_check_sec: f32,
    check_interval_sec: f32,
}

impl Default for AutoUpdater {
    fn default() -> Self {
        Self::new(APP_VERSION)
    }
}

impl AutoUpdater {
    pub fn new(installed_version: &str) -> Self {
        Self {
            installed_version: installed_version.to_string(),
            latest_version: String::new(),
            status: UpdateStatus::Idle,
            auto_update_enabled: AtomicBool::new(true),
            check_in_progress: AtomicBool::new(false),
            pending_install: AtomicBool::new(false),
            elapsed_since_check_sec: 0.0,
            check_interval_sec: DEFAULT_CHECK_INTERVAL_SEC,
        }
    }

    pub fn parse_semver(raw: &str) -> (u32, u32, u32) {
        let trimmed = raw.trim().trim_start_matches(['v', 'V']);
        let mut parts = trimmed.split('.').map(|p| {
            let digits: String = p.chars().take_while(|c| c.is_ascii_digit()).collect();
            digits.parse::<u32>().unwrap_or(0)
        });
        let major = parts.next().unwrap_or(0);
        let minor = parts.next().unwrap_or(0);
        let patch = parts.next().unwrap_or(0);
        (major, minor, patch)
    }

    pub fn is_newer_version(candidate: &str, current: &str) -> bool {
        Self::parse_semver(candidate) > Self::parse_semver(current)
    }

    pub fn extract_json_string_field(json: &str, key: &str) -> Option<String> {
        let needle = format!("\"{key}\"");
        let key_pos = json.find(&needle)?;
        let after_key = &json[(key_pos + needle.len())..];
        let colon_pos = after_key.find(':')?;
        let after_colon = after_key[(colon_pos + 1)..].trim_start();
        let rest = after_colon.strip_prefix('"')?;
        let end = rest.find('"')?;
        Some(rest[..end].to_string())
    }

    /// Advances the auto-check timer; returns `true` when a background check should fire.
    pub fn tick(&mut self, dt: f32, user_has_unsaved_input: bool) -> bool {
        if !self.is_auto_update_enabled() || self.check_in_progress.load(Ordering::Acquire) {
            return false;
        }
        if self.status == UpdateStatus::UpdateAvailable && !user_has_unsaved_input {
            self.pending_install.store(true, Ordering::Release);
        }
        self.elapsed_since_check_sec += dt.max(0.0);
        if self.elapsed_since_check_sec >= self.check_interval_sec {
            self.elapsed_since_check_sec = 0.0;
            self.begin_check();
            true
        } else {
            false
        }
    }

    pub fn begin_check(&mut self) {
        self.check_in_progress.store(true, Ordering::Release);
        self.status = UpdateStatus::Checking;
    }

    pub fn apply_check_result(&mut self, latest: Option<String>) {
        self.check_in_progress.store(false, Ordering::Release);
        match latest {
            Some(ver) if !ver.trim().is_empty() => {
                let clean = ver.trim().to_string();
                if Self::is_newer_version(&clean, &self.installed_version) {
                    self.status = UpdateStatus::UpdateAvailable;
                    self.pending_install
                        .store(self.is_auto_update_enabled(), Ordering::Release);
                } else {
                    self.status = UpdateStatus::UpToDate;
                    self.pending_install.store(false, Ordering::Release);
                }
                self.latest_version = clean;
            }
            _ => {
                self.status = UpdateStatus::Error;
            }
        }
    }

    pub fn installed_version(&self) -> &str {
        &self.installed_version
    }

    pub fn latest_version(&self) -> &str {
        &self.latest_version
    }

    pub fn status(&self) -> UpdateStatus {
        self.status
    }

    pub fn status_label(&self) -> &'static str {
        match self.status {
            UpdateStatus::Idle => "Idle",
            UpdateStatus::Checking => "Checking...",
            UpdateStatus::UpToDate => "Up to date",
            UpdateStatus::UpdateAvailable => "Update available",
            UpdateStatus::Error => "Check failed",
        }
    }

    pub fn has_update(&self) -> bool {
        self.status == UpdateStatus::UpdateAvailable
    }

    pub fn is_auto_update_enabled(&self) -> bool {
        self.auto_update_enabled.load(Ordering::Acquire)
    }

    pub fn set_auto_update_enabled(&self, enabled: bool) {
        self.auto_update_enabled.store(enabled, Ordering::Release);
    }

    pub fn is_check_in_progress(&self) -> bool {
        self.check_in_progress.load(Ordering::Acquire)
    }

    pub fn pending_install(&self) -> bool {
        self.pending_install.load(Ordering::Acquire)
    }
}
