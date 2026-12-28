use serde::{Deserialize, Serialize};

pub const BONE_COUNT: usize = 15;
pub const SOCKET_COUNT: usize = 5;
pub const HERO_CLASS_COUNT: usize = 6;

/// Canonical 15-bone chibi hierarchy from ARCHITECTURE.md (1:2.2 head-to-body ratio).
#[repr(u8)]
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum BoneId {
    Root = 0,
    Pelvis = 1,
    Torso = 2,
    Head = 3,
    ShoulderL = 4,
    ArmL = 5,
    HandL = 6,
    ShoulderR = 7,
    ArmR = 8,
    HandR = 9,
    HipL = 10,
    FootL = 11,
    HipR = 12,
    FootR = 13,
    CapeRoot = 14,
}

impl BoneId {
    pub const ALL: [BoneId; BONE_COUNT] = [
        BoneId::Root,
        BoneId::Pelvis,
        BoneId::Torso,
        BoneId::Head,
        BoneId::ShoulderL,
        BoneId::ArmL,
        BoneId::HandL,
        BoneId::ShoulderR,
        BoneId::ArmR,
        BoneId::HandR,
        BoneId::HipL,
        BoneId::FootL,
        BoneId::HipR,
        BoneId::FootR,
        BoneId::CapeRoot,
    ];

    pub const fn parent(self) -> Option<BoneId> {
        match self {
            BoneId::Root => None,
            BoneId::Pelvis => Some(BoneId::Root),
            BoneId::Torso => Some(BoneId::Pelvis),
            BoneId::Head => Some(BoneId::Torso),
            BoneId::ShoulderL => Some(BoneId::Torso),
            BoneId::ArmL => Some(BoneId::ShoulderL),
            BoneId::HandL => Some(BoneId::ArmL),
            BoneId::ShoulderR => Some(BoneId::Torso),
            BoneId::ArmR => Some(BoneId::ShoulderR),
            BoneId::HandR => Some(BoneId::ArmR),
            BoneId::HipL => Some(BoneId::Pelvis),
            BoneId::FootL => Some(BoneId::HipL),
            BoneId::HipR => Some(BoneId::Pelvis),
            BoneId::FootR => Some(BoneId::HipR),
            BoneId::CapeRoot => Some(BoneId::Torso),
        }
    }
}

/// Canonical attachment sockets from ARCHITECTURE.md.
#[repr(u8)]
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum SocketId {
    HeadgearSocket = 0,
    CapeRootSocket = 1,
    WeaponSocket = 2,
    OffhandSocket = 3,
    MountSeatSocket = 4,
}

impl SocketId {
    pub const ALL: [SocketId; SOCKET_COUNT] = [
        SocketId::HeadgearSocket,
        SocketId::CapeRootSocket,
        SocketId::WeaponSocket,
        SocketId::OffhandSocket,
        SocketId::MountSeatSocket,
    ];

    pub const fn host_bone(self) -> BoneId {
        match self {
            SocketId::HeadgearSocket => BoneId::Head,
            SocketId::CapeRootSocket => BoneId::CapeRoot,
            SocketId::WeaponSocket => BoneId::HandR,
            SocketId::OffhandSocket => BoneId::HandL,
            SocketId::MountSeatSocket => BoneId::Pelvis,
        }
    }
}

/// Canonical playable chibi hero class identifiers.
#[repr(u8)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum HeroClassId {
    #[default]
    VanguardKnight = 0,
    DuelistStriker = 1,
    ForestRanger = 2,
    ElementalArcanist = 3,
    SunCleric = 4,
    SkaldBard = 5,
}

impl HeroClassId {
    pub const ALL: [HeroClassId; HERO_CLASS_COUNT] = [
        HeroClassId::VanguardKnight,
        HeroClassId::DuelistStriker,
        HeroClassId::ForestRanger,
        HeroClassId::ElementalArcanist,
        HeroClassId::SunCleric,
        HeroClassId::SkaldBard,
    ];

    pub const fn from_u8(id: u8) -> Self {
        match id {
            1 => HeroClassId::DuelistStriker,
            2 => HeroClassId::ForestRanger,
            3 => HeroClassId::ElementalArcanist,
            4 => HeroClassId::SunCleric,
            5 => HeroClassId::SkaldBard,
            _ => HeroClassId::VanguardKnight,
        }
    }
}
