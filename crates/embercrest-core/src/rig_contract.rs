use serde::{Deserialize, Serialize};

pub const BONE_COUNT: usize = 19;
pub const HORSE_BONE_COUNT: usize = 23;
pub const DRAKE_BONE_COUNT: usize = 37;
pub const SOCKET_COUNT: usize = 5;
pub const HERO_CLASS_COUNT: usize = 6;

/// 19-bone articulated chibi humanoid hierarchy (with explicit Elbow & Knee joints).
#[repr(u8)]
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum BoneId {
    Root = 0,
    Pelvis = 1,
    Torso = 2,
    Head = 3,
    CapeRoot = 4,
    ShoulderL = 5,
    UpperArmL = 6,
    ElbowL = 7,
    HandL = 8,
    ShoulderR = 9,
    UpperArmR = 10,
    ElbowR = 11,
    HandR = 12,
    HipL = 13,
    KneeL = 14,
    FootL = 15,
    HipR = 16,
    KneeR = 17,
    FootR = 18,
}

impl BoneId {
    pub const ALL: [BoneId; BONE_COUNT] = [
        BoneId::Root,
        BoneId::Pelvis,
        BoneId::Torso,
        BoneId::Head,
        BoneId::CapeRoot,
        BoneId::ShoulderL,
        BoneId::UpperArmL,
        BoneId::ElbowL,
        BoneId::HandL,
        BoneId::ShoulderR,
        BoneId::UpperArmR,
        BoneId::ElbowR,
        BoneId::HandR,
        BoneId::HipL,
        BoneId::KneeL,
        BoneId::FootL,
        BoneId::HipR,
        BoneId::KneeR,
        BoneId::FootR,
    ];

    pub const fn parent(self) -> Option<BoneId> {
        match self {
            BoneId::Root => None,
            BoneId::Pelvis => Some(BoneId::Root),
            BoneId::Torso => Some(BoneId::Pelvis),
            BoneId::Head => Some(BoneId::Torso),
            BoneId::CapeRoot => Some(BoneId::Torso),
            BoneId::ShoulderL => Some(BoneId::Torso),
            BoneId::UpperArmL => Some(BoneId::ShoulderL),
            BoneId::ElbowL => Some(BoneId::UpperArmL),
            BoneId::HandL => Some(BoneId::ElbowL),
            BoneId::ShoulderR => Some(BoneId::Torso),
            BoneId::UpperArmR => Some(BoneId::ShoulderR),
            BoneId::ElbowR => Some(BoneId::UpperArmR),
            BoneId::HandR => Some(BoneId::ElbowR),
            BoneId::HipL => Some(BoneId::Pelvis),
            BoneId::KneeL => Some(BoneId::HipL),
            BoneId::FootL => Some(BoneId::KneeL),
            BoneId::HipR => Some(BoneId::Pelvis),
            BoneId::KneeR => Some(BoneId::HipR),
            BoneId::FootR => Some(BoneId::KneeR),
        }
    }
}

/// 23-bone articulated chibi Warhorse mount rig (with MidTorso flex + Elbow/Knee joints).
#[repr(u8)]
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum HorseBoneId {
    Root = 0,
    Pelvis = 1,
    MidTorso = 2,
    Chest = 3,
    Neck1 = 4,
    Neck2 = 5,
    Head = 6,
    ManeRoot = 7,
    Tail1 = 8,
    Tail2 = 9,
    RiderSeat = 10,
    FrontShoulderL = 11,
    FrontElbowL = 12,
    FrontHoofL = 13,
    FrontShoulderR = 14,
    FrontElbowR = 15,
    FrontHoofR = 16,
    RearHipL = 17,
    RearKneeL = 18,
    RearHoofL = 19,
    RearHipR = 20,
    RearKneeR = 21,
    RearHoofR = 22,
}

impl HorseBoneId {
    pub const ALL: [HorseBoneId; HORSE_BONE_COUNT] = [
        HorseBoneId::Root,
        HorseBoneId::Pelvis,
        HorseBoneId::MidTorso,
        HorseBoneId::Chest,
        HorseBoneId::Neck1,
        HorseBoneId::Neck2,
        HorseBoneId::Head,
        HorseBoneId::ManeRoot,
        HorseBoneId::Tail1,
        HorseBoneId::Tail2,
        HorseBoneId::RiderSeat,
        HorseBoneId::FrontShoulderL,
        HorseBoneId::FrontElbowL,
        HorseBoneId::FrontHoofL,
        HorseBoneId::FrontShoulderR,
        HorseBoneId::FrontElbowR,
        HorseBoneId::FrontHoofR,
        HorseBoneId::RearHipL,
        HorseBoneId::RearKneeL,
        HorseBoneId::RearHoofL,
        HorseBoneId::RearHipR,
        HorseBoneId::RearKneeR,
        HorseBoneId::RearHoofR,
    ];

    pub const fn parent(self) -> Option<HorseBoneId> {
        match self {
            HorseBoneId::Root => None,
            HorseBoneId::Pelvis => Some(HorseBoneId::Root),
            HorseBoneId::MidTorso => Some(HorseBoneId::Pelvis),
            HorseBoneId::Chest => Some(HorseBoneId::MidTorso),
            HorseBoneId::Neck1 => Some(HorseBoneId::Chest),
            HorseBoneId::Neck2 => Some(HorseBoneId::Neck1),
            HorseBoneId::Head => Some(HorseBoneId::Neck2),
            HorseBoneId::ManeRoot => Some(HorseBoneId::Neck2),
            HorseBoneId::Tail1 => Some(HorseBoneId::Pelvis),
            HorseBoneId::Tail2 => Some(HorseBoneId::Tail1),
            HorseBoneId::RiderSeat => Some(HorseBoneId::MidTorso),
            HorseBoneId::FrontShoulderL => Some(HorseBoneId::Chest),
            HorseBoneId::FrontElbowL => Some(HorseBoneId::FrontShoulderL),
            HorseBoneId::FrontHoofL => Some(HorseBoneId::FrontElbowL),
            HorseBoneId::FrontShoulderR => Some(HorseBoneId::Chest),
            HorseBoneId::FrontElbowR => Some(HorseBoneId::FrontShoulderR),
            HorseBoneId::FrontHoofR => Some(HorseBoneId::FrontElbowR),
            HorseBoneId::RearHipL => Some(HorseBoneId::Pelvis),
            HorseBoneId::RearKneeL => Some(HorseBoneId::RearHipL),
            HorseBoneId::RearHoofL => Some(HorseBoneId::RearKneeL),
            HorseBoneId::RearHipR => Some(HorseBoneId::Pelvis),
            HorseBoneId::RearKneeR => Some(HorseBoneId::RearHipR),
            HorseBoneId::RearHoofR => Some(HorseBoneId::RearKneeR),
        }
    }
}

/// 37-bone Ember-Teal Sky-Drake rig (MidTorso flex, 3-seg neck+jaw, 5-seg tail, 6-bone wings).
#[repr(u8)]
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash, Serialize, Deserialize)]
pub enum DrakeBoneId {
    Pelvis = 0,
    MidTorso = 1,
    Chest = 2,
    Neck1 = 3,
    Neck2 = 4,
    Neck3 = 5,
    Head = 6,
    Jaw = 7,
    Tail1 = 8,
    Tail2 = 9,
    Tail3 = 10,
    Tail4 = 11,
    FlameTip = 12,
    WingShoulderL = 13,
    WingElbowL = 14,
    WingWristL = 15,
    WingFinger1L = 16,
    WingFinger2L = 17,
    WingFinger3L = 18,
    WingShoulderR = 19,
    WingElbowR = 20,
    WingWristR = 21,
    WingFinger1R = 22,
    WingFinger2R = 23,
    WingFinger3R = 24,
    FrontShoulderL = 25,
    FrontElbowL = 26,
    FrontClawL = 27,
    FrontShoulderR = 28,
    FrontElbowR = 29,
    FrontClawR = 30,
    RearHipL = 31,
    RearKneeL = 32,
    RearClawL = 33,
    RearHipR = 34,
    RearKneeR = 35,
    RearClawR = 36,
}

impl DrakeBoneId {
    pub const ALL: [DrakeBoneId; DRAKE_BONE_COUNT] = [
        DrakeBoneId::Pelvis,
        DrakeBoneId::MidTorso,
        DrakeBoneId::Chest,
        DrakeBoneId::Neck1,
        DrakeBoneId::Neck2,
        DrakeBoneId::Neck3,
        DrakeBoneId::Head,
        DrakeBoneId::Jaw,
        DrakeBoneId::Tail1,
        DrakeBoneId::Tail2,
        DrakeBoneId::Tail3,
        DrakeBoneId::Tail4,
        DrakeBoneId::FlameTip,
        DrakeBoneId::WingShoulderL,
        DrakeBoneId::WingElbowL,
        DrakeBoneId::WingWristL,
        DrakeBoneId::WingFinger1L,
        DrakeBoneId::WingFinger2L,
        DrakeBoneId::WingFinger3L,
        DrakeBoneId::WingShoulderR,
        DrakeBoneId::WingElbowR,
        DrakeBoneId::WingWristR,
        DrakeBoneId::WingFinger1R,
        DrakeBoneId::WingFinger2R,
        DrakeBoneId::WingFinger3R,
        DrakeBoneId::FrontShoulderL,
        DrakeBoneId::FrontElbowL,
        DrakeBoneId::FrontClawL,
        DrakeBoneId::FrontShoulderR,
        DrakeBoneId::FrontElbowR,
        DrakeBoneId::FrontClawR,
        DrakeBoneId::RearHipL,
        DrakeBoneId::RearKneeL,
        DrakeBoneId::RearClawL,
        DrakeBoneId::RearHipR,
        DrakeBoneId::RearKneeR,
        DrakeBoneId::RearClawR,
    ];

    pub const fn parent(self) -> Option<DrakeBoneId> {
        match self {
            DrakeBoneId::Pelvis => None,
            DrakeBoneId::MidTorso => Some(DrakeBoneId::Pelvis),
            DrakeBoneId::Chest => Some(DrakeBoneId::MidTorso),
            DrakeBoneId::Neck1 => Some(DrakeBoneId::Chest),
            DrakeBoneId::Neck2 => Some(DrakeBoneId::Neck1),
            DrakeBoneId::Neck3 => Some(DrakeBoneId::Neck2),
            DrakeBoneId::Head => Some(DrakeBoneId::Neck3),
            DrakeBoneId::Jaw => Some(DrakeBoneId::Head),
            DrakeBoneId::Tail1 => Some(DrakeBoneId::Pelvis),
            DrakeBoneId::Tail2 => Some(DrakeBoneId::Tail1),
            DrakeBoneId::Tail3 => Some(DrakeBoneId::Tail2),
            DrakeBoneId::Tail4 => Some(DrakeBoneId::Tail3),
            DrakeBoneId::FlameTip => Some(DrakeBoneId::Tail4),
            DrakeBoneId::WingShoulderL => Some(DrakeBoneId::Chest),
            DrakeBoneId::WingElbowL => Some(DrakeBoneId::WingShoulderL),
            DrakeBoneId::WingWristL => Some(DrakeBoneId::WingElbowL),
            DrakeBoneId::WingFinger1L => Some(DrakeBoneId::WingWristL),
            DrakeBoneId::WingFinger2L => Some(DrakeBoneId::WingWristL),
            DrakeBoneId::WingFinger3L => Some(DrakeBoneId::WingWristL),
            DrakeBoneId::WingShoulderR => Some(DrakeBoneId::Chest),
            DrakeBoneId::WingElbowR => Some(DrakeBoneId::WingShoulderR),
            DrakeBoneId::WingWristR => Some(DrakeBoneId::WingElbowR),
            DrakeBoneId::WingFinger1R => Some(DrakeBoneId::WingWristR),
            DrakeBoneId::WingFinger2R => Some(DrakeBoneId::WingWristR),
            DrakeBoneId::WingFinger3R => Some(DrakeBoneId::WingWristR),
            DrakeBoneId::FrontShoulderL => Some(DrakeBoneId::Chest),
            DrakeBoneId::FrontElbowL => Some(DrakeBoneId::FrontShoulderL),
            DrakeBoneId::FrontClawL => Some(DrakeBoneId::FrontElbowL),
            DrakeBoneId::FrontShoulderR => Some(DrakeBoneId::Chest),
            DrakeBoneId::FrontElbowR => Some(DrakeBoneId::FrontShoulderR),
            DrakeBoneId::FrontClawR => Some(DrakeBoneId::FrontElbowR),
            DrakeBoneId::RearHipL => Some(DrakeBoneId::Pelvis),
            DrakeBoneId::RearKneeL => Some(DrakeBoneId::RearHipL),
            DrakeBoneId::RearClawL => Some(DrakeBoneId::RearKneeL),
            DrakeBoneId::RearHipR => Some(DrakeBoneId::Pelvis),
            DrakeBoneId::RearKneeR => Some(DrakeBoneId::RearHipR),
            DrakeBoneId::RearClawR => Some(DrakeBoneId::RearKneeR),
        }
    }
}

/// Canonical attachment sockets for humanoid chibi characters.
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
