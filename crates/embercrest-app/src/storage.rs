#[cfg(not(target_arch = "wasm32"))]
use embercrest_core::config::DEFAULT_SAVE_FILE;

#[cfg(target_arch = "wasm32")]
const WEB_SAVE_KEY: &str = "embercrest_save_v1";

/// Saves a JSON string to disk on desktop or `localStorage` on `wasm32`.
pub fn save_string(key_or_path: &str, contents: &str) -> Result<(), String> {
    #[cfg(not(target_arch = "wasm32"))]
    {
        std::fs::write(key_or_path, contents).map_err(|e| format!("Save write failed: {e}"))
    }
    #[cfg(target_arch = "wasm32")]
    {
        let window = web_sys::window().ok_or_else(|| "No browser window".to_string())?;
        let storage = window
            .local_storage()
            .map_err(|_| "localStorage unavailable".to_string())?
            .ok_or_else(|| "localStorage is None".to_string())?;
        storage
            .set_item(key_or_path, contents)
            .map_err(|_| "localStorage set_item failed".to_string())
    }
}

/// Loads a JSON string from disk on desktop or `localStorage` on `wasm32`.
pub fn load_string(key_or_path: &str) -> Result<String, String> {
    #[cfg(not(target_arch = "wasm32"))]
    {
        std::fs::read_to_string(key_or_path).map_err(|e| format!("Save read failed: {e}"))
    }
    #[cfg(target_arch = "wasm32")]
    {
        let window = web_sys::window().ok_or_else(|| "No browser window".to_string())?;
        let storage = window
            .local_storage()
            .map_err(|_| "localStorage unavailable".to_string())?
            .ok_or_else(|| "localStorage is None".to_string())?;
        storage
            .get_item(key_or_path)
            .map_err(|_| "localStorage get_item failed".to_string())?
            .ok_or_else(|| "No saved data found".to_string())
    }
}

pub fn default_save_slot() -> &'static str {
    #[cfg(not(target_arch = "wasm32"))]
    {
        DEFAULT_SAVE_FILE
    }
    #[cfg(target_arch = "wasm32")]
    {
        WEB_SAVE_KEY
    }
}
