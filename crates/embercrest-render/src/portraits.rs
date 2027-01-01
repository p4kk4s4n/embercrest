use embercrest_core::rig_contract::{HeroClassId, HERO_CLASS_COUNT};
use image::ImageFormat;

use crate::world_textures::RgbaImageData;

const HERO_PORTRAIT_BYTES: [&[u8]; HERO_CLASS_COUNT] = [
    include_bytes!("../../../assets/portraits/hero_knight.png"),
    include_bytes!("../../../assets/portraits/hero_duelist.png"),
    include_bytes!("../../../assets/portraits/hero_ranger.png"),
    include_bytes!("../../../assets/portraits/hero_arcanist.png"),
    include_bytes!("../../../assets/portraits/hero_cleric.png"),
    include_bytes!("../../../assets/portraits/hero_bard.png"),
];

/// Decoded bank of the 6 embedded 128x128 HUD hero portraits.
#[derive(Clone, Debug)]
pub struct PortraitBank {
    portraits: [RgbaImageData; HERO_CLASS_COUNT],
}

impl PortraitBank {
    pub fn load_embedded() -> Result<Self, String> {
        let mut decoded = Vec::with_capacity(HERO_CLASS_COUNT);
        for (i, &bytes) in HERO_PORTRAIT_BYTES.iter().enumerate() {
            let img = image::load_from_memory_with_format(bytes, ImageFormat::Png)
                .map_err(|e| format!("Failed to decode portrait {i}: {e}"))?
                .to_rgba8();
            decoded.push(RgbaImageData {
                width: img.width(),
                height: img.height(),
                pixels: img.into_raw(),
            });
        }
        let portraits: [RgbaImageData; HERO_CLASS_COUNT] = decoded
            .try_into()
            .map_err(|_| "Expected exactly 6 hero portraits".to_string())?;
        Ok(Self { portraits })
    }

    pub fn get(&self, class_id: HeroClassId) -> &RgbaImageData {
        &self.portraits[class_id as usize]
    }
}
