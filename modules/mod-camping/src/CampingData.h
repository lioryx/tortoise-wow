#ifndef MOD_CAMPING_DATA_H
#define MOD_CAMPING_DATA_H

#include <cstdint>
#include <cstddef>

namespace CampingData
{
    // Profession Skill IDs (Vanilla 1.12 SkillLine.dbc)
    constexpr uint32_t SKILL_ID_BLACKSMITHING  = 164;
    constexpr uint32_t SKILL_ID_LEATHERWORKING = 165;
    constexpr uint32_t SKILL_ID_ALCHEMY        = 171;
    constexpr uint32_t SKILL_ID_HERBALISM      = 182;
    constexpr uint32_t SKILL_ID_COOKING        = 185;
    constexpr uint32_t SKILL_ID_MINING         = 186;
    constexpr uint32_t SKILL_ID_TAILORING      = 197;
    constexpr uint32_t SKILL_ID_ENGINEERING    = 202;
    constexpr uint32_t SKILL_ID_ENCHANTING     = 333;
    constexpr uint32_t SKILL_ID_SKINNING       = 393;

    enum class PropCategory : uint8_t
    {
        LuteMotW       = 0, // Enchanting: Armor + All Stats + All Res (excl. Mark of the Wild)
        WellWisdom     = 1, // Alchemy: MP5 (excl. Blessing of Wisdom)
        CandleInt      = 2, // Herbalism: Intellect (excl. Arcane Intellect)
        BannerSpirit   = 3, // Tailoring: Spirit (excl. Divine Spirit)
        LodestoneMight = 4, // Mining: Melee AP (excl. Blessing of Might)
        WhetstoneStr   = 5, // Blacksmithing: Strength (excl. Strength of Earth)
        ChairCrit      = 6, // Skinning: +1%/+2%/+3% Physical & Spell Crit
        TentRested     = 7, // Leatherworking: Accelerated Rested XP
        FeastTable     = 8, // Cooking: Conjured Food & Herbal Tea Dispenser
        FieldBot       = 9, // Engineering: Tethered Reagent & Repair Bot
        Count          = 10
    };

    struct CampfireTierDef
    {
        uint8_t     tier;               // 1, 2, 3
        uint32_t    spellId;            // 71000..71002
        uint32_t    goEntry;            // 2100100..2100102
        uint32_t    goDisplayId;        // 192, 199, 200
        float       goSize;
        uint16_t    reqCooking;         // 1, 90, 200
        uint8_t     maxProps;           // 3, 5, 10
        uint32_t    durationSec;        // 900, 1200, 1800
        int32_t     reagentId;          // 4470, 4470, 11291
        uint32_t    reagentCount;       // 1, 2, 1
        uint16_t    skillLineAbilityId; // 60000..60002
        uint16_t    skillGreen;
        uint16_t    skillGrey;
        uint32_t    spellIconId;
        const char* name;
        const char* rankText;
        const char* description;
    };

    inline constexpr CampfireTierDef kCampfires[3] = {
        {
            1, 71000, 2100100, 192, 1.0f,
            1, 3, 900, 4470, 1,
            60000, 40, 75, 11,
            "Basic Campfire (Campsite)", "Tier I",
            "Builds a Basic Campfire that supports up to 3 camp decorations, allows cooking, and grants 1-hour camp buffs after resting nearby for 60 sec."
        },
        {
            2, 71001, 2100101, 199, 1.15f,
            90, 5, 1200, 4470, 2,
            60001, 130, 170, 11,
            "Sturdy Campfire", "Tier II",
            "Builds a Sturdy Campfire that supports up to 5 camp decorations, allows cooking, and grants 1-hour camp buffs after resting nearby for 60 sec."
        },
        {
            3, 71002, 2100102, 200, 1.25f,
            200, 10, 1800, 11291, 1,
            60002, 240, 280, 37,
            "Grand Campfire", "Tier III",
            "Builds a Grand Campfire that supports up to 10 camp decorations, allows cooking, and grants 1-hour camp buffs after resting nearby for 60 sec."
        }
    };

    struct CampBuffDef
    {
        uint32_t    spellId;        // 71070..71090
        uint8_t     tier;           // 1, 2, 3
        uint32_t    spellGroupId;   // tw_world.spell_group exclusivity group
        uint32_t    spellIconId;
        uint32_t    spellVisualId;
        uint32_t    effect1;
        uint32_t    effect2;
        uint32_t    effect3;
        uint32_t    aura1;
        uint32_t    aura2;
        uint32_t    aura3;
        int32_t     basePoints1;    // Actual displayed/applied value = basePoints + 1 when dieSides=1, baseDice=1
        int32_t     basePoints2;
        int32_t     basePoints3;
        int32_t     misc1;
        int32_t     misc2;
        int32_t     misc3;
        uint32_t    amplitude1;
        const char* name;
        const char* rankText;
        const char* description;
        const char* auraDescription;
    };

    inline constexpr CampBuffDef kCampBuffs[21] = {
        // Enchanting: Melody of the Wild I/II/III (excl. Mark of the Wild group 1056)
        { 71070, 1, 1056, 123, 212, 6, 6, 6, 22, 29, 143,  74,  2,  5, 1, -1, 126, 0,
          "Camp: Melody of the Wild", "Rank 1",
          "Increases armor by $s1, all attributes by $s2, and all resistances by $s3 for $d. Does not stack with Mark of the Wild.",
          "Increases armor by $s1, all attributes by $s2, and all resistances by $s3." },
        { 71071, 2, 1056, 123, 212, 6, 6, 6, 22, 29, 143, 179,  7, 13, 1, -1, 126, 0,
          "Camp: Melody of the Wild", "Rank 2",
          "Increases armor by $s1, all attributes by $s2, and all resistances by $s3 for $d. Does not stack with Mark of the Wild.",
          "Increases armor by $s1, all attributes by $s2, and all resistances by $s3." },
        { 71072, 3, 1056, 123, 212, 6, 6, 6, 22, 29, 143, 307, 12, 21, 1, -1, 126, 0,
          "Camp: Melody of the Wild", "Rank 3",
          "Increases armor by $s1, all attributes by $s2, and all resistances by $s3 for $d. Does not stack with Mark of the Wild.",
          "Increases armor by $s1, all attributes by $s2, and all resistances by $s3." },

        // Alchemy: Wellspring Wisdom I/II/III (excl. Blessing of Wisdom group 1047)
        { 71073, 1, 1047, 1805, 5400, 6, 0, 0, 24, 0, 0,  7, 0, 0, 0, 0, 0, 5000,
          "Camp: Wellspring Wisdom", "Rank 1",
          "Restores $s1 mana every 5 seconds for $d. Does not stack with Blessing of Wisdom.",
          "Restores $s1 mana every 5 seconds." },
        { 71074, 2, 1047, 1805, 5400, 6, 0, 0, 24, 0, 0, 17, 0, 0, 0, 0, 0, 5000,
          "Camp: Wellspring Wisdom", "Rank 2",
          "Restores $s1 mana every 5 seconds for $d. Does not stack with Blessing of Wisdom.",
          "Restores $s1 mana every 5 seconds." },
        { 71075, 3, 1047, 1805, 5400, 6, 0, 0, 24, 0, 0, 28, 0, 0, 0, 0, 0, 5000,
          "Camp: Wellspring Wisdom", "Rank 3",
          "Restores $s1 mana every 5 seconds for $d. Does not stack with Blessing of Wisdom.",
          "Restores $s1 mana every 5 seconds." },

        // Herbalism: Soothing Incense I/II/III (excl. Arcane Intellect group 1060)
        { 71076, 1, 1060, 1694, 158, 6, 0, 0, 29, 0, 0,  5, 0, 0, 3, 0, 0, 0,
          "Camp: Soothing Incense", "Rank 1",
          "Increases Intellect by $s1 for $d. Does not stack with Arcane Intellect.",
          "Increases Intellect by $s1." },
        { 71077, 2, 1060, 1694, 158, 6, 0, 0, 29, 0, 0, 14, 0, 0, 3, 0, 0, 0,
          "Camp: Soothing Incense", "Rank 2",
          "Increases Intellect by $s1 for $d. Does not stack with Arcane Intellect.",
          "Increases Intellect by $s1." },
        { 71078, 3, 1060, 1694, 158, 6, 0, 0, 29, 0, 0, 24, 0, 0, 3, 0, 0, 0,
          "Camp: Soothing Incense", "Rank 3",
          "Increases Intellect by $s1 for $d. Does not stack with Arcane Intellect.",
          "Increases Intellect by $s1." },

        // Tailoring: Rallying Spirit I/II/III (excl. Divine Spirit group 1057)
        { 71079, 1, 1057, 1870, 193, 6, 0, 0, 29, 0, 0,  7, 0, 0, 4, 0, 0, 0,
          "Camp: Rallying Spirit", "Rank 1",
          "Increases Spirit by $s1 for $d. Does not stack with Divine Spirit.",
          "Increases Spirit by $s1." },
        { 71080, 2, 1057, 1870, 193, 6, 0, 0, 29, 0, 0, 18, 0, 0, 4, 0, 0, 0,
          "Camp: Rallying Spirit", "Rank 2",
          "Increases Spirit by $s1 for $d. Does not stack with Divine Spirit.",
          "Increases Spirit by $s1." },
        { 71081, 3, 1057, 1870, 193, 6, 0, 0, 29, 0, 0, 31, 0, 0, 4, 0, 0, 0,
          "Camp: Rallying Spirit", "Rank 3",
          "Increases Spirit by $s1 for $d. Does not stack with Divine Spirit.",
          "Increases Spirit by $s1." },

        // Mining: Magnetic Might I/II/III (excl. Blessing of Might group 1045)
        { 71082, 1, 1045, 1802, 152, 6, 0, 0, 99, 0, 0, 24, 0, 0, 0, 0, 0, 0,
          "Camp: Magnetic Might", "Rank 1",
          "Increases melee attack power by $s1 for $d. Does not stack with Blessing of Might.",
          "Increases melee attack power by $s1." },
        { 71083, 2, 1045, 1802, 152, 6, 0, 0, 99, 0, 0, 54, 0, 0, 0, 0, 0, 0,
          "Camp: Magnetic Might", "Rank 2",
          "Increases melee attack power by $s1 for $d. Does not stack with Blessing of Might.",
          "Increases melee attack power by $s1." },
        { 71084, 3, 1045, 1802, 152, 6, 0, 0, 99, 0, 0, 89, 0, 0, 0, 0, 0, 0,
          "Camp: Magnetic Might", "Rank 3",
          "Increases melee attack power by $s1 for $d. Does not stack with Blessing of Might.",
          "Increases melee attack power by $s1." },

        // Blacksmithing: Tempered Strength I/II/III (excl. Strength of Earth group 1080)
        { 71085, 1, 1080, 691, 366, 6, 0, 0, 29, 0, 0,  7, 0, 0, 0, 0, 0, 0,
          "Camp: Tempered Strength", "Rank 1",
          "Increases Strength by $s1 for $d. Does not stack with Strength of Earth.",
          "Increases Strength by $s1." },
        { 71086, 2, 1080, 691, 366, 6, 0, 0, 29, 0, 0, 19, 0, 0, 0, 0, 0, 0,
          "Camp: Tempered Strength", "Rank 2",
          "Increases Strength by $s1 for $d. Does not stack with Strength of Earth.",
          "Increases Strength by $s1." },
        { 71087, 3, 1080, 691, 366, 6, 0, 0, 29, 0, 0, 33, 0, 0, 0, 0, 0, 0,
          "Camp: Tempered Strength", "Rank 3",
          "Increases Strength by $s1 for $d. Does not stack with Strength of Earth.",
          "Increases Strength by $s1." },

        // Skinning: Hunter's Focus I/II/III (+1% / +2% / +3% Physical & Spell Dual Crit, group 2101)
        { 71088, 1, 2101, 312, 212, 6, 6, 0, 52, 57, 0,  0,  0, 0, 0, 0, 0, 0,
          "Camp: Hunter's Focus", "Rank 1",
          "Increases melee, ranged, and spell critical strike chance by $s1% for $d.",
          "Increases chance for a melee, ranged, or spell critical by $s1%." },
        { 71089, 2, 2101, 312, 212, 6, 6, 0, 52, 57, 0,  1,  1, 0, 0, 0, 0, 0,
          "Camp: Hunter's Focus", "Rank 2",
          "Increases melee, ranged, and spell critical strike chance by $s1% for $d.",
          "Increases chance for a melee, ranged, or spell critical by $s1%." },
        { 71090, 3, 2101, 312, 212, 6, 6, 0, 52, 57, 0,  2,  2, 0, 0, 0, 0, 0,
          "Camp: Hunter's Focus", "Rank 3",
          "Increases melee, ranged, and spell critical strike chance by $s1% for $d.",
          "Increases chance for a melee, ranged, or spell critical by $s1%." }
    };

    struct CampPropDef
    {
        PropCategory category;
        uint8_t      tier;               // 1, 2, 3
        uint32_t     skillId;            // Profession Skill ID
        uint16_t     reqSkill;           // 20, 140, 300
        bool         inTradeSkillWindow; // true = TradeSkill UI, false = Spellbook active spell (Herbalism/Skinning)
        uint16_t     skillLineAbilityId; // 60003..60032
        uint16_t     skillGreen;
        uint16_t     skillGrey;
        uint32_t     craftSpellId;       // 71010..71039
        uint32_t     itemId;             // 95100..95129
        uint32_t     itemDisplayId;
        uint8_t      itemQuality;        // 1=Common, 2=Uncommon, 3=Rare
        uint32_t     buyPrice;
        uint32_t     sellPrice;
        uint32_t     placeSpellId;       // 71040..71069
        uint32_t     goEntry;            // 2100110..2100139
        uint8_t      goType;             // 5=Generic, 1=Button/Gossip, 7=Chair, 14=MapObject
        uint32_t     goDisplayId;
        float        goSize;
        uint32_t     buffSpellId;        // 0 for functional props, 71070..71090 for stat props
        uint32_t     botCreatureEntry;   // Non-zero for Engineering Field Bots (95101..95103)
        uint32_t     spellIconId;
        int32_t      reagent1;
        uint32_t     reagentCount1;
        int32_t      reagent2;
        uint32_t     reagentCount2;
        int32_t      reagent3;
        uint32_t     reagentCount3;
        uint32_t     learnCostCopper;
        const char*  name;
        const char*  itemDescription;
        const char*  placeDescription;
        const char*  hudSummary;         // Shown in InfiniteCamping floating HUD
    };

    inline constexpr CampPropDef kCampProps[30] = {
        // 1. Enchanting (333) - Lutes -> Melody of the Wild
        { PropCategory::LuteMotW, 1, SKILL_ID_ENCHANTING, 20, true, 60003, 55, 85,
          71010, 95100, 21402, 1, 800, 200, 71040, 2100110, 5, 2091, 0.45f, 71070, 0, 123,
          10940, 2, 10938, 1, 4470, 1, 500,
          "Simple Enchanted Lute",
          "Place near a Campfire to serenade resting adventurers.",
          "Places a Simple Enchanted Lute near a Campfire (+75 Armor, +3 All Stats, +6 All Res after 60s rest).",
          "+3 Stats, +75 Armor, +6 Res" },
        { PropCategory::LuteMotW, 2, SKILL_ID_ENCHANTING, 140, true, 60004, 175, 205,
          71011, 95101, 21402, 2, 4000, 1000, 71041, 2100111, 5, 2091, 0.55f, 71071, 0, 123,
          11137, 2, 11135, 1, 4470, 2, 5000,
          "Harmonious Lute",
          "Place near a Campfire to weave a soothing arcane melody.",
          "Places a Harmonious Lute near a Campfire (+180 Armor, +8 All Stats, +14 All Res after 60s rest).",
          "+8 Stats, +180 Armor, +14 Res" },
        { PropCategory::LuteMotW, 3, SKILL_ID_ENCHANTING, 300, true, 60005, 310, 320,
          71012, 95102, 21402, 3, 20000, 5000, 71042, 2100112, 5, 2091, 0.65f, 71072, 0, 123,
          16204, 3, 16203, 1, 11291, 1, 25000,
          "Enchanted Lute",
          "Masterwork camp instrument humming with nature and arcane harmony.",
          "Places an Enchanted Lute near a Campfire (+308 Armor, +13 All Stats, +22 All Res after 60s rest).",
          "+13 Stats, +308 Armor, +22 Res" },

        // 2. Alchemy (171) - Mana Wells -> Wellspring Wisdom
        { PropCategory::WellWisdom, 1, SKILL_ID_ALCHEMY, 20, true, 60006, 55, 85,
          71013, 95103, 18084, 1, 800, 200, 71043, 2100113, 5, 90, 0.45f, 71073, 0, 1805,
          3371, 1, 159, 2, 2447, 2, 500,
          "Minor Mana Well",
          "Place near a Campfire to condense ambient mana vapors.",
          "Places a Minor Mana Well near a Campfire (+8 MP5 for 1 hr after 60s rest).",
          "+8 Mana per 5 sec" },
        { PropCategory::WellWisdom, 2, SKILL_ID_ALCHEMY, 140, true, 60007, 175, 205,
          71014, 95104, 18084, 2, 4000, 1000, 71044, 2100114, 5, 299, 0.60f, 71074, 0, 1805,
          3372, 1, 3827, 1, 3356, 2, 5000,
          "Magic Well",
          "Place near a Campfire to sustain spellcasters with ley-infused waters.",
          "Places a Magic Well near a Campfire (+18 MP5 for 1 hr after 60s rest).",
          "+18 Mana per 5 sec" },
        { PropCategory::WellWisdom, 3, SKILL_ID_ALCHEMY, 300, true, 60008, 310, 320,
          71015, 95105, 18084, 3, 20000, 5000, 71045, 2100115, 5, 299, 0.80f, 71075, 0, 1805,
          8925, 1, 13444, 1, 13463, 2, 25000,
          "Alchemical Well",
          "Distilled arcane font prized by expeditionary mages and healers.",
          "Places an Alchemical Well near a Campfire (+29 MP5 for 1 hr after 60s rest).",
          "+29 Mana per 5 sec" },

        // 3. Herbalism (182) - Incense Candles (Spellbook craft) -> Soothing Incense
        { PropCategory::CandleInt, 1, SKILL_ID_HERBALISM, 20, false, 60009, 55, 85,
          71016, 95106, 28859, 1, 800, 200, 71046, 2100116, 5, 100, 1.0f, 71076, 0, 1694,
          2447, 2, 765, 2, 0, 0, 500,
          "Herbal Incense Candle",
          "A hand-rolled herbal candle that clears the mind around a Campfire.",
          "Places a Herbal Incense Candle near a Campfire (+6 Intellect for 1 hr after 60s rest).",
          "+6 Intellect" },
        { PropCategory::CandleInt, 2, SKILL_ID_HERBALISM, 140, false, 60010, 175, 205,
          71017, 95107, 28860, 2, 4000, 1000, 71047, 2100117, 5, 113, 0.8f, 71077, 0, 1694,
          3356, 2, 3820, 2, 0, 0, 5000,
          "Fragrant Incense Candle",
          "Aromatic botanical candle that sharpens memory and focus.",
          "Places a Fragrant Incense Candle near a Campfire (+15 Intellect for 1 hr after 60s rest).",
          "+15 Intellect" },
        { PropCategory::CandleInt, 3, SKILL_ID_HERBALISM, 300, false, 60011, 310, 320,
          71018, 95108, 28861, 3, 20000, 5000, 71048, 2100118, 5, 113, 1.0f, 71078, 0, 1694,
          13464, 2, 13463, 2, 0, 0, 25000,
          "Incense Candle",
          "Rare high-altitude flora pressed into a serene camp censer.",
          "Places an Incense Candle near a Campfire (+25 Intellect for 1 hr after 60s rest).",
          "+25 Intellect" },

        // 4. Tailoring (197) - Camp Banners -> Rallying Spirit
        { PropCategory::BannerSpirit, 1, SKILL_ID_TAILORING, 20, true, 60012, 55, 85,
          71019, 95109, 6748, 1, 800, 200, 71049, 2100119, 5, 5772, 0.75f, 71079, 0, 1870,
          2589, 4, 2320, 1, 4470, 1, 500,
          "Linen Camp Banner",
          "A stitched camp standard that bolsters morale around the fire.",
          "Places a Linen Camp Banner near a Campfire (+8 Spirit for 1 hr after 60s rest).",
          "+8 Spirit" },
        { PropCategory::BannerSpirit, 2, SKILL_ID_TAILORING, 140, true, 60013, 175, 205,
          71020, 95110, 23520, 2, 4000, 1000, 71050, 2100120, 5, 5772, 0.90f, 71080, 0, 1870,
          4306, 4, 2321, 2, 4470, 1, 5000,
          "Silk Camp Banner",
          "Embroidered silk pennant that uplifts weary travelers.",
          "Places a Silk Camp Banner near a Campfire (+19 Spirit for 1 hr after 60s rest).",
          "+19 Spirit" },
        { PropCategory::BannerSpirit, 3, SKILL_ID_TAILORING, 300, true, 60014, 310, 320,
          71021, 95111, 7111, 3, 20000, 5000, 71051, 2100121, 5, 2933, 1.0f, 71081, 0, 1870,
          14047, 4, 14342, 1, 14341, 2, 25000,
          "Faction Camp Banner",
          "Radiant mooncloth-trimmed standard inspiring unshakeable resolve.",
          "Places a Faction Camp Banner near a Campfire (+32 Spirit for 1 hr after 60s rest).",
          "+32 Spirit" },

        // 5. Mining (186) - Lodestones -> Magnetic Might
        { PropCategory::LodestoneMight, 1, SKILL_ID_MINING, 20, true, 60015, 55, 85,
          71022, 95112, 1659, 1, 800, 200, 71052, 2100122, 5, 2971, 0.65f, 71082, 0, 1802,
          2835, 3, 2770, 2, 0, 0, 500,
          "Rough Lodestone",
          "A magnetized ore core that energizes nearby weapons.",
          "Places a Rough Lodestone near a Campfire (+25 Melee Attack Power for 1 hr after 60s rest).",
          "+25 Attack Power" },
        { PropCategory::LodestoneMight, 2, SKILL_ID_MINING, 140, true, 60016, 175, 205,
          71023, 95113, 6006, 2, 4000, 1000, 71053, 2100123, 5, 2972, 0.80f, 71083, 0, 1802,
          2838, 3, 2772, 2, 0, 0, 5000,
          "Heavy Lodestone",
          "Resonant iron-veined lodestone humming with kinetic force.",
          "Places a Heavy Lodestone near a Campfire (+55 Melee Attack Power for 1 hr after 60s rest).",
          "+55 Attack Power" },
        { PropCategory::LodestoneMight, 3, SKILL_ID_MINING, 300, true, 60017, 310, 320,
          71024, 95114, 7205, 3, 20000, 5000, 71054, 2100124, 5, 2973, 0.95f, 71084, 0, 1802,
          12365, 4, 7911, 2, 0, 0, 25000,
          "Lodestone",
          "Pure geomagnetic crystal empowering martial strikes across the camp.",
          "Places a Lodestone near a Campfire (+90 Melee Attack Power for 1 hr after 60s rest).",
          "+90 Attack Power" },

        // 6. Blacksmithing (164) - Whetstone Rigs -> Tempered Strength
        { PropCategory::WhetstoneStr, 1, SKILL_ID_BLACKSMITHING, 20, true, 60018, 55, 85,
          71025, 95115, 7391, 1, 800, 200, 71055, 2100125, 5, 166, 0.65f, 71085, 0, 691,
          2840, 3, 2835, 3, 0, 0, 500,
          "Rough Camp Whetstone",
          "Portable field grindstone for conditioning arms and muscles.",
          "Places a Rough Camp Whetstone near a Campfire (+8 Strength for 1 hr after 60s rest).",
          "+8 Strength" },
        { PropCategory::WhetstoneStr, 2, SKILL_ID_BLACKSMITHING, 140, true, 60019, 175, 205,
          71026, 95116, 7391, 2, 4000, 1000, 71056, 2100126, 5, 273, 0.75f, 71086, 0, 691,
          3575, 3, 2838, 3, 0, 0, 5000,
          "Heavy Camp Whetstone",
          "Reinforced iron sharpening rig for veteran frontline warriors.",
          "Places a Heavy Camp Whetstone near a Campfire (+20 Strength for 1 hr after 60s rest).",
          "+20 Strength" },
        { PropCategory::WhetstoneStr, 3, SKILL_ID_BLACKSMITHING, 300, true, 60020, 310, 320,
          71027, 95117, 35596, 3, 20000, 5000, 71057, 2100127, 5, 209, 0.75f, 71087, 0, 691,
          12359, 4, 12365, 4, 0, 0, 25000,
          "Masterwork Camp Whetstone",
          "Thorium-forged camp anvil and whetstone station.",
          "Places a Masterwork Camp Whetstone near a Campfire (+34 Strength for 1 hr after 60s rest).",
          "+34 Strength" },

        // 7. Skinning (393) - Camp Chairs (Spellbook craft, GO type 7 Chair!) -> +1% / +2% / +3% Dual Crit
        { PropCategory::ChairCrit, 1, SKILL_ID_SKINNING, 20, false, 60021, 55, 85,
          71028, 95118, 7382, 1, 800, 200, 71058, 2100128, 7, 39, 1.0f, 71088, 0, 312,
          2934, 3, 2318, 2, 4470, 1, 500,
          "Rugged Camp Chair",
          "A hide-slung camp chair. Sit to rest comfortably by the fire.",
          "Places a Rugged Camp Chair near a Campfire (+1% Physical & Spell Crit for 1 hr after 60s rest).",
          "+1% Phys & Spell Crit" },
        { PropCategory::ChairCrit, 2, SKILL_ID_SKINNING, 140, false, 60022, 175, 205,
          71029, 95119, 7382, 2, 4000, 1000, 71059, 2100129, 7, 91, 1.0f, 71089, 0, 312,
          4232, 1, 4234, 3, 4470, 2, 5000,
          "Sturdy Camp Chair",
          "Supple cured-hide camp chair that steadies aim and spellwork.",
          "Places a Sturdy Camp Chair near a Campfire (+2% Physical & Spell Crit for 1 hr after 60s rest).",
          "+2% Phys & Spell Crit" },
        { PropCategory::ChairCrit, 3, SKILL_ID_SKINNING, 300, false, 60023, 310, 320,
          71030, 95120, 7382, 3, 20000, 5000, 71060, 2100130, 7, 91, 1.15f, 71090, 0, 312,
          8169, 1, 8170, 4, 11291, 1, 25000,
          "Master Camp Chair",
          "Trophy-hide hunter's throne granting lethal poise after a camp rest.",
          "Places a Master Camp Chair near a Campfire (+3% Physical & Spell Crit for 1 hr after 60s rest).",
          "+3% Phys & Spell Crit" },

        // 8. Leatherworking (165) - Camp Tents -> Accelerated Rested XP
        { PropCategory::TentRested, 1, SKILL_ID_LEATHERWORKING, 20, true, 60024, 55, 85,
          71031, 95121, 66152, 1, 800, 200, 71061, 2100131, 5, 25775, 0.9f, 0, 0, 162,
          2318, 4, 2320, 2, 4470, 2, 500,
          "Simple Camp Tent",
          "Shelters the campsite, replenishing Rested XP up to 10% of current level.",
          "Pitches a Simple Camp Tent near a Campfire (1.5x Rested XP rate, up to 10% level cap).",
          "Rested XP (1.5x, 10% Cap)" },
        { PropCategory::TentRested, 2, SKILL_ID_LEATHERWORKING, 140, true, 60025, 175, 205,
          71032, 95122, 66152, 2, 4000, 1000, 71062, 2100132, 14, 33257, 1.0f, 0, 0, 162,
          4234, 4, 2321, 2, 4470, 3, 5000,
          "Outrider's Camp Tent",
          "Weatherproof hide tent, replenishing Rested XP up to 25% of current level.",
          "Pitches an Outrider's Camp Tent near a Campfire (2.5x Rested XP rate, up to 25% level cap).",
          "Rested XP (2.5x, 25% Cap)" },
        { PropCategory::TentRested, 3, SKILL_ID_LEATHERWORKING, 300, true, 60026, 310, 320,
          71033, 95123, 66152, 3, 20000, 5000, 71063, 2100133, 14, 33258, 1.15f, 0, 0, 162,
          8170, 6, 14341, 2, 11291, 2, 25000,
          "Expedition Pavilion",
          "Spacious expedition tent rapidly restoring Rested XP up to 50% of current level.",
          "Pitches an Expedition Pavilion near a Campfire (4.0x Rested XP rate, up to 50% level cap).",
          "Rested XP (4.0x, 50% Cap)" },

        // 9. Cooking (185) - Feast Tables (GO type 1 Button/Gossip) -> Dispenses Conjured Food & Tea
        { PropCategory::FeastTable, 1, SKILL_ID_COOKING, 20, true, 60027, 55, 85,
          71034, 95124, 6399, 1, 800, 200, 71064, 2100134, 1, 151, 0.65f, 0, 0, 11,
          2679, 3, 159, 3, 4470, 1, 500,
          "Traveler's Snack Table",
          "Set near a Campfire to share warm trail rations and spring tea.",
          "Sets a Traveler's Snack Table near a Campfire so allies can take conjured rations & tea.",
          "Conjured Trail Rations & Tea" },
        { PropCategory::FeastTable, 2, SKILL_ID_COOKING, 140, true, 60028, 175, 205,
          71035, 95125, 6399, 2, 4000, 1000, 71065, 2100135, 1, 151, 0.80f, 0, 0, 11,
          3727, 3, 1645, 3, 4470, 2, 5000,
          "Hearty Banquet Table",
          "Set near a Campfire to serve savory roasts and refreshing herbal tea.",
          "Sets a Hearty Banquet Table near a Campfire so allies can take hearty food & tea.",
          "Conjured Roast & Herbal Tea" },
        { PropCategory::FeastTable, 3, SKILL_ID_COOKING, 300, true, 60029, 310, 320,
          71036, 95126, 68212, 3, 20000, 5000, 71066, 2100136, 1, 151, 0.95f, 0, 0, 11,
          13928, 3, 8766, 3, 11291, 1, 25000,
          "Grand Feast Table",
          "Lavish camp banquet table laden with expedition delicacies and restorative tea.",
          "Sets a Grand Feast Table near a Campfire so allies can take grand feast rations & tea.",
          "Conjured Grand Feast & Tea" },

        // 10. Engineering (202) - Field Bots -> Spawns Tethered Reagent & Repair Bots
        { PropCategory::FieldBot, 1, SKILL_ID_ENGINEERING, 20, true, 60030, 55, 85,
          71037, 95127, 19503, 1, 800, 200, 71067, 2100137, 5, 2091, 0.45f, 0, 95101, 1,
          4359, 4, 2840, 2, 0, 0, 500,
          "Scrap Reagent Dispenser",
          "Deploys a camp supply unit selling basic reagents, vials, and ammunition.",
          "Deploys a Scrap Reagent Dispenser near a Campfire with basic reagents and ammo.",
          "Camp Reagent & Ammo Bot" },
        { PropCategory::FieldBot, 2, SKILL_ID_ENGINEERING, 140, true, 60031, 175, 205,
          71038, 95128, 19503, 2, 4000, 1000, 71068, 2100138, 5, 2091, 0.55f, 0, 95102, 1,
          4371, 2, 4382, 1, 3575, 2, 5000,
          "Camp Field Repair Bot",
          "Deploys a camp automaton offering full equipment repair and trade supplies.",
          "Deploys a Camp Field Repair Bot near a Campfire for equipment repair and supplies.",
          "Field Equipment Repair Bot" },
        { PropCategory::FieldBot, 3, SKILL_ID_ENGINEERING, 300, true, 60032, 310, 320,
          71039, 95129, 19503, 3, 20000, 5000, 71069, 2100139, 5, 2091, 0.65f, 0, 95103, 1,
          15994, 2, 16000, 1, 12359, 2, 25000,
          "Master Tinkering Rig",
          "Deploys an advanced camp steward bot offering repairs, reagents, and high-grade ammo.",
          "Deploys a Master Tinkering Rig near a Campfire for full repair and endgame reagents.",
          "Master Repair & Reagent Bot" }
    };

    // Conjured Feast Food & Tea items dispensed by Cooking Feast Tables (I / II / III)
    struct CampFeastItemDef
    {
        uint32_t    itemId;       // 95130..95135
        uint8_t     tier;         // 1, 2, 3
        bool        isDrink;      // false = Food, true = Tea/Drink
        uint32_t    displayId;
        uint8_t     reqLevel;
        uint32_t    spellId;      // 433/435/1127 (Food) or 430/432/1137 (Drink)
        uint32_t    spellCat;     // 11 (Food) or 59 (Drink)
        const char* name;
        const char* description;
    };

    inline constexpr CampFeastItemDef kFeastItems[6] = {
        { 95130, 1, false,  6399,  1,  433, 11, "Warm Camp Bread",       "Conjured at a Traveler's Snack Table." },
        { 95131, 1, true,  18084,  1,  430, 59, "Springleaf Camp Tea",   "Conjured at a Traveler's Snack Table." },
        { 95132, 2, false,  6399, 20,  435, 11, "Hearty Camp Roast",     "Conjured at a Hearty Banquet Table." },
        { 95133, 2, true,  18084, 20,  432, 59, "Briarthorn Camp Tea",   "Conjured at a Hearty Banquet Table." },
        { 95134, 3, false, 68212, 40, 1127, 11, "Grand Expedition Feast","Conjured at a Grand Feast Table." },
        { 95135, 3, true,  18084, 40, 1137, 59, "Nightwatch Herbal Tea", "Conjured at a Grand Feast Table." }
    };

    constexpr uint32_t NPC_CAMP_OUTFITTER = 95100;

    inline const CampfireTierDef* FindCampfireBySpell(uint32_t spellId)
    {
        for (const auto& c : kCampfires)
            if (c.spellId == spellId)
                return &c;
        return nullptr;
    }

    inline const CampfireTierDef* FindCampfireByGo(uint32_t goEntry)
    {
        for (const auto& c : kCampfires)
            if (c.goEntry == goEntry)
                return &c;
        return nullptr;
    }

    inline const CampPropDef* FindPropByCraftSpell(uint32_t spellId)
    {
        for (const auto& p : kCampProps)
            if (p.craftSpellId == spellId)
                return &p;
        return nullptr;
    }

    inline const CampPropDef* FindPropByPlaceSpell(uint32_t spellId)
    {
        for (const auto& p : kCampProps)
            if (p.placeSpellId == spellId)
                return &p;
        return nullptr;
    }

    inline const CampPropDef* FindPropByGo(uint32_t goEntry)
    {
        for (const auto& p : kCampProps)
            if (p.goEntry == goEntry)
                return &p;
        return nullptr;
    }
}

#endif // MOD_CAMPING_DATA_H
