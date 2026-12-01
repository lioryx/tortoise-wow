#include "CampingData.h"
#include <StormLib.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;

namespace
{
#pragma pack(push, 1)
    struct DbcHeader
    {
        char     magic[4];        // 'WDBC'
        uint32_t recordCount;
        uint32_t fieldCount;
        uint32_t recordSize;
        uint32_t stringBlockSize;
    };
#pragma pack(pop)

    constexpr uint32_t SPELL_DBC_FIELDS              = 173;
    constexpr uint32_t SKILL_LINE_ABILITY_DBC_FIELDS = 15;
    constexpr uint32_t DEFAULT_LOCALE_FLAGS          = 4128894;

    struct DbcImage
    {
        DbcHeader                         header{};
        std::vector<std::vector<uint32_t>> rows;
        std::vector<char>                 stringBlock;
        std::unordered_map<std::string, uint32_t> stringCache;

        static DbcImage Parse(std::vector<uint8_t> const& raw, uint32_t expectedFields, char const* debugName)
        {
            if (raw.size() < sizeof(DbcHeader))
                throw std::runtime_error(std::string(debugName) + ": file too small for DBC header");

            DbcImage img;
            std::memcpy(&img.header, raw.data(), sizeof(DbcHeader));
            if (std::memcmp(img.header.magic, "WDBC", 4) != 0)
                throw std::runtime_error(std::string(debugName) + ": invalid WDBC magic");

            if (img.header.fieldCount != expectedFields || img.header.recordSize != expectedFields * 4)
            {
                throw std::runtime_error(
                    std::string(debugName) + ": unexpected fieldCount=" + std::to_string(img.header.fieldCount) +
                    " recordSize=" + std::to_string(img.header.recordSize));
            }

            size_t const recordsBytes = static_cast<size_t>(img.header.recordCount) * img.header.recordSize;
            if (sizeof(DbcHeader) + recordsBytes + img.header.stringBlockSize > raw.size())
                throw std::runtime_error(std::string(debugName) + ": truncated DBC data");

            img.rows.resize(img.header.recordCount, std::vector<uint32_t>(expectedFields, 0));
            uint8_t const* recPtr = raw.data() + sizeof(DbcHeader);
            for (uint32_t r = 0; r < img.header.recordCount; ++r)
            {
                std::memcpy(img.rows[r].data(), recPtr + static_cast<size_t>(r) * img.header.recordSize, img.header.recordSize);
            }

            char const* strPtr = reinterpret_cast<char const*>(recPtr + recordsBytes);
            img.stringBlock.assign(strPtr, strPtr + img.header.stringBlockSize);
            if (img.stringBlock.empty())
                img.stringBlock.push_back('\0');
            img.stringCache[""] = 0;
            return img;
        }

        uint32_t AddString(std::string const& s)
        {
            if (s.empty())
                return 0;

            auto itr = stringCache.find(s);
            if (itr != stringCache.end())
                return itr->second;

            uint32_t const offset = static_cast<uint32_t>(stringBlock.size());
            stringBlock.insert(stringBlock.end(), s.begin(), s.end());
            stringBlock.push_back('\0');
            stringCache[s] = offset;
            return offset;
        }

        char const* GetString(uint32_t offset) const
        {
            if (offset >= stringBlock.size())
                throw std::runtime_error("DBC string offset out of bounds");
            return stringBlock.data() + offset;
        }

        std::vector<uint32_t> const* FindRowById(uint32_t id) const
        {
            for (auto const& r : rows)
                if (!r.empty() && r[0] == id)
                    return &r;
            return nullptr;
        }

        void UpsertRow(std::vector<uint32_t> row)
        {
            for (auto& existing : rows)
            {
                if (existing[0] == row[0])
                {
                    existing = std::move(row);
                    return;
                }
            }
            rows.push_back(std::move(row));
        }

        std::vector<uint8_t> Serialize()
        {
            std::sort(rows.begin(), rows.end(), [](auto const& a, auto const& b) { return a[0] < b[0]; });
            header.recordCount = static_cast<uint32_t>(rows.size());
            header.stringBlockSize = static_cast<uint32_t>(stringBlock.size());

            size_t const recordsBytes = rows.size() * header.recordSize;
            std::vector<uint8_t> out(sizeof(DbcHeader) + recordsBytes + stringBlock.size());

            std::memcpy(out.data(), &header, sizeof(DbcHeader));
            uint8_t* dst = out.data() + sizeof(DbcHeader);
            for (auto const& r : rows)
            {
                std::memcpy(dst, r.data(), header.recordSize);
                dst += header.recordSize;
            }
            std::memcpy(dst, stringBlock.data(), stringBlock.size());
            return out;
        }
    };

    uint32_t FloatBits(float f)
    {
        uint32_t u = 0;
        std::memcpy(&u, &f, sizeof(uint32_t));
        return u;
    }

    int32_t AsInt32(uint32_t u)
    {
        int32_t i = 0;
        std::memcpy(&i, &u, sizeof(int32_t));
        return i;
    }

    uint32_t AsUInt32(int32_t i)
    {
        uint32_t u = 0;
        std::memcpy(&u, &i, sizeof(uint32_t));
        return u;
    }

    std::string SqlEscape(std::string const& s)
    {
        std::string out;
        out.reserve(s.size() + 8);
        for (char c : s)
        {
            if (c == '\'')
                out += "''";
            else if (c == '\\')
                out += "\\\\";
            else
                out += c;
        }
        return out;
    }

    // Unified Spell Row Builder for BOTH Spell.dbc (173 cols) and world.spell_template
    struct UnifiedSpellRecord
    {
        uint32_t    dbc[SPELL_DBC_FIELDS]{};
        std::string name;
        std::string rank;
        std::string description;
        std::string auraDescription;
        std::string scriptName;

        UnifiedSpellRecord()
        {
            // Defaults matching standard 1.12 Spell.dbc rows
            dbc[25]  = 101;                // procChance
            dbc[36]  = 1;                  // rangeIndex (Self)
            dbc[58]  = AsUInt32(-1);       // EquippedItemClass
            dbc[128] = DEFAULT_LOCALE_FLAGS;
            dbc[137] = DEFAULT_LOCALE_FLAGS;
            dbc[146] = DEFAULT_LOCALE_FLAGS;
            dbc[155] = DEFAULT_LOCALE_FLAGS;
            dbc[166] = AsUInt32(-1);       // StanceBarOrder
            dbc[167] = FloatBits(1.0f);    // DmgMultiplier[0]
            dbc[168] = FloatBits(1.0f);    // DmgMultiplier[1]
            dbc[169] = FloatBits(1.0f);    // DmgMultiplier[2]
        }

        void FinalizeStringsInto(DbcImage& spellDbc)
        {
            uint32_t const nameOff = spellDbc.AddString(name);
            uint32_t const rankOff = spellDbc.AddString(rank);
            uint32_t const descOff = spellDbc.AddString(description);
            uint32_t const auraOff = spellDbc.AddString(auraDescription);

            // Populate enUS (0) and zhCN (4) string slots so both English and Chinese locale clients see English text cleanly
            for (int loc = 0; loc < 8; ++loc)
            {
                dbc[120 + loc] = (loc == 0 || loc == 4) ? nameOff : 0;
                dbc[129 + loc] = (loc == 0 || loc == 4) ? rankOff : 0;
                dbc[138 + loc] = (loc == 0 || loc == 4) ? descOff : 0;
                dbc[147 + loc] = (loc == 0 || loc == 4) ? auraOff : 0;
            }
        }
    };

    std::vector<UnifiedSpellRecord> BuildAllCampingSpells()
    {
        std::vector<UnifiedSpellRecord> out;

        // 1. 3 Campfire Tiers (71000..71002)
        for (auto const& cf : CampingData::kCampfires)
        {
            UnifiedSpellRecord s;
            s.dbc[0]   = cf.spellId;
            s.dbc[6]   = 65568; // SPELL_ATTR_TRADESPELL | SPELL_ATTR_NOT_SHAPESHIFT
            s.dbc[18]  = 7;     // 3.0s cast time
            s.dbc[19]  = 60000; // 1 min cooldown
            s.dbc[21]  = 15;    // Interrupt on move/damage
            s.dbc[29]  = 1;     // spellLevel
            s.dbc[42]  = AsUInt32(cf.reagentId);
            s.dbc[50]  = cf.reagentCount;
            s.dbc[61]  = 3;     // SPELL_EFFECT_DUMMY (handled by spell_camping_campfire)
            s.dbc[64]  = 1;
            s.dbc[67]  = 1;
            s.dbc[82]  = 1;     // TARGET_UNIT_CASTER
            s.dbc[115] = 703;   // Campfire visual
            s.dbc[117] = cf.spellIconId;
            s.name            = cf.name;
            s.rank            = cf.rankText;
            s.description     = cf.description;
            s.auraDescription = "";
            s.scriptName      = "spell_camping_campfire";
            out.push_back(std::move(s));
        }

        // 2. 30 Profession Crafting Spells (71010..71039)
        for (auto const& prop : CampingData::kCampProps)
        {
            UnifiedSpellRecord s;
            s.dbc[0]  = prop.craftSpellId;
            // TradeSkill window crafts get SPELL_ATTR_TRADESPELL (0x20) | NOT_SHAPESHIFT (0x10000 = 65536).
            // Herbalism & Skinning Spellbook crafts omit SPELL_ATTR_TRADESPELL so they show in the Spellbook!
            s.dbc[6]  = prop.inTradeSkillWindow ? 65568u : 65536u;
            s.dbc[18] = 7;  // 3.0s craft time
            s.dbc[21] = 15; // Interrupt flags
            s.dbc[42] = AsUInt32(prop.reagent1);
            s.dbc[43] = AsUInt32(prop.reagent2);
            s.dbc[44] = AsUInt32(prop.reagent3);
            s.dbc[50] = prop.reagentCount1;
            s.dbc[51] = prop.reagentCount2;
            s.dbc[52] = prop.reagentCount3;
            s.dbc[61] = 24; // SPELL_EFFECT_CREATE_ITEM
            s.dbc[64] = 1;  // DieSides = 1
            s.dbc[67] = 1;  // BaseDice = 0, BasePoints = 0 -> 1 item created when DieSides=1, BaseDice=1, BasePoints=0
            s.dbc[76] = 0;  // EffectBasePoints[0] = 0 -> 1 item
            s.dbc[82] = 1;  // TARGET_UNIT_CASTER
            s.dbc[103] = prop.itemId; // EffectItemType[0]
            s.dbc[115] = 4439;        // Craft visual
            s.dbc[117] = prop.spellIconId;

            s.name        = prop.name;
            s.rank        = prop.tier == 1 ? "Tier I" : (prop.tier == 2 ? "Tier II" : "Tier III");
            s.description = std::string("Crafts ") + prop.name + ". " + prop.placeDescription;
            s.scriptName  = prop.inTradeSkillWindow ? "" : "spell_camping_craft_prop";
            out.push_back(std::move(s));
        }

        // 3. 30 Camp Prop Placement Spells (71040..71069)
        for (auto const& prop : CampingData::kCampProps)
        {
            UnifiedSpellRecord s;
            s.dbc[0]   = prop.placeSpellId;
            s.dbc[6]   = 268500992u; // SPELL_ATTR_NOT_SHAPESHIFT | SPELL_ATTR_CANT_USED_IN_COMBAT
            s.dbc[18]  = 5;          // 2.0s cast time
            s.dbc[21]  = 15;         // Interrupt on move/damage
            s.dbc[61]  = 3;          // SPELL_EFFECT_DUMMY
            s.dbc[82]  = 1;          // TARGET_UNIT_CASTER
            s.dbc[115] = 5499;       // Tent/Deploy visual
            s.dbc[117] = prop.spellIconId;
            s.name        = std::string("Place ") + prop.name;
            s.rank        = prop.tier == 1 ? "Tier I" : (prop.tier == 2 ? "Tier II" : "Tier III");
            s.description = prop.placeDescription;
            s.scriptName  = "spell_camping_place_prop";
            out.push_back(std::move(s));
        }

        // 4. 21 1-Hour Camp Stat Buff Spells (71070..71090)
        for (auto const& b : CampingData::kCampBuffs)
        {
            UnifiedSpellRecord s;
            s.dbc[0]   = b.spellId;
            s.dbc[1]   = 0;
            s.dbc[4]   = 1;     // Magic dispel
            s.dbc[6]   = 65536; // Positive buff
            s.dbc[18]  = 1;     // Instant
            s.dbc[30]  = 42;    // DurationIndex 42 = 3600000 ms (1 hour!)
            s.dbc[36]  = 5;     // 40 yd range
            s.dbc[61]  = b.effect1;
            s.dbc[62]  = b.effect2;
            s.dbc[63]  = b.effect3;
            s.dbc[64]  = b.effect1 ? 1u : 0u;
            s.dbc[65]  = b.effect2 ? 1u : 0u;
            s.dbc[66]  = b.effect3 ? 1u : 0u;
            s.dbc[67]  = b.effect1 ? 1u : 0u;
            s.dbc[68]  = b.effect2 ? 1u : 0u;
            s.dbc[69]  = b.effect3 ? 1u : 0u;
            s.dbc[76]  = AsUInt32(b.basePoints1);
            s.dbc[77]  = AsUInt32(b.basePoints2);
            s.dbc[78]  = AsUInt32(b.basePoints3);
            s.dbc[82]  = b.effect1 ? 21u : 0u; // TARGET_UNIT_FRIEND
            s.dbc[83]  = b.effect2 ? 21u : 0u;
            s.dbc[84]  = b.effect3 ? 21u : 0u;
            s.dbc[91]  = b.aura1;
            s.dbc[92]  = b.aura2;
            s.dbc[93]  = b.aura3;
            s.dbc[94]  = b.amplitude1;
            s.dbc[106] = AsUInt32(b.misc1);
            s.dbc[107] = AsUInt32(b.misc2);
            s.dbc[108] = AsUInt32(b.misc3);
            s.dbc[115] = b.spellVisualId;
            s.dbc[117] = b.spellIconId;
            s.dbc[164] = 1; // DmgClass Magic
            s.dbc[165] = 1; // PreventionType
            s.name            = b.name;
            s.rank            = b.rankText;
            s.description     = b.description;
            s.auraDescription = b.auraDescription;
            out.push_back(std::move(s));
        }

        return out;
    }

    struct SkillAbilityRecord
    {
        uint16_t id;
        uint32_t skillId;
        uint32_t spellId;
        uint32_t reqSkillValue;
        uint32_t maxVal; // grey
        uint32_t minVal; // green
    };

    std::vector<SkillAbilityRecord> BuildAllSkillAbilities()
    {
        std::vector<SkillAbilityRecord> out;
        for (auto const& cf : CampingData::kCampfires)
        {
            out.push_back({ cf.skillLineAbilityId, CampingData::SKILL_ID_COOKING, cf.spellId, cf.reqCooking, cf.skillGrey, cf.skillGreen });
        }
        for (auto const& prop : CampingData::kCampProps)
        {
            out.push_back({ prop.skillLineAbilityId, prop.skillId, prop.craftSpellId, prop.reqSkill, prop.skillGrey, prop.skillGreen });
        }
        return out;
    }

    std::vector<uint8_t> ReadFileFromClientMpqs(fs::path const& dataDir, char const* archivedPath)
    {
        static char const* const kArchiveOrder[] = {
            "dbc.MPQ",
            "patch.MPQ",
            "patch-2.MPQ",
            "patch-3.mpq",
            "patch-4.mpq",
            "patch-5.mpq",
            "patch-6.mpq",
            "patch-7.mpq",
            "patch-8.mpq",
            "patch-9.mpq"
        };

        std::vector<uint8_t> latestData;
        std::string foundIn;

        for (char const* mpqName : kArchiveOrder)
        {
            fs::path mpqPath = dataDir / mpqName;
            if (!fs::exists(mpqPath))
                continue;

            HANDLE hMpq = nullptr;
            std::string const pathStr = mpqPath.string();
            if (!SFileOpenArchive(pathStr.c_str(), 0, MPQ_OPEN_READ_ONLY, &hMpq))
                continue;

            if (SFileHasFile(hMpq, archivedPath))
            {
                HANDLE hFile = nullptr;
                if (SFileOpenFileEx(hMpq, archivedPath, 0, &hFile))
                {
                    DWORD sizeHigh = 0;
                    DWORD sizeLow = SFileGetFileSize(hFile, &sizeHigh);
                    if (sizeLow != SFILE_INVALID_SIZE && sizeLow > 0)
                    {
                        latestData.resize(sizeLow);
                        DWORD bytesRead = 0;
                        if (SFileReadFile(hFile, latestData.data(), sizeLow, &bytesRead, nullptr) && bytesRead == sizeLow)
                            foundIn = mpqName;
                    }
                    SFileCloseFile(hFile);
                }
            }
            SFileCloseArchive(hMpq);
        }

        if (latestData.empty())
            throw std::runtime_error(std::string("Could not find ") + archivedPath + " in " + dataDir.string());

        std::cout << "[DBC] Loaded authoritative " << archivedPath << " from " << foundIn
                  << " (" << latestData.size() << " bytes)\n";
        return latestData;
    }

    void EmitWorldSql(fs::path const& sqlPath)
    {
        fs::create_directories(sqlPath.parent_path());
        std::ofstream out(sqlPath, std::ios::binary);
        if (!out)
            throw std::runtime_error("Cannot open SQL output path: " + sqlPath.string());

        auto const spells = BuildAllCampingSpells();
        auto const abilities = BuildAllSkillAbilities();

        out << "-- =====================================================================\n";
        out << "-- Infinite Camping & Profession Decorations Module (mod-camping)\n";
        out << "-- Auto-generated from CampingData.h to match Data/patch-c.mpq 100%\n";
        out << "-- =====================================================================\n\n";
        out << "SET NAMES utf8mb4;\n\n";

        // 1. spell_template
        out << "DELETE FROM `spell_template` WHERE `entry` BETWEEN 71000 AND 71149;\n";
        out << "INSERT INTO `spell_template` (\n"
            << "  `entry`, `school`, `category`, `castUI`, `dispel`, `mechanic`,\n"
            << "  `attributes`, `attributesEx`, `attributesEx2`, `attributesEx3`, `attributesEx4`,\n"
            << "  `stances`, `stancesNot`, `targets`, `targetCreatureType`, `requiresSpellFocus`,\n"
            << "  `casterAuraState`, `targetAuraState`, `castingTimeIndex`, `recoveryTime`, `categoryRecoveryTime`,\n"
            << "  `interruptFlags`, `auraInterruptFlags`, `channelInterruptFlags`, `procFlags`, `procChance`, `procCharges`,\n"
            << "  `maxLevel`, `baseLevel`, `spellLevel`, `durationIndex`, `powerType`,\n"
            << "  `manaCost`, `manCostPerLevel`, `manaPerSecond`, `manaPerSecondPerLevel`, `rangeIndex`, `speed`,\n"
            << "  `modelNextSpell`, `stackAmount`, `totem1`, `totem2`,\n"
            << "  `reagent1`, `reagent2`, `reagent3`, `reagent4`, `reagent5`, `reagent6`, `reagent7`, `reagent8`,\n"
            << "  `reagentCount1`, `reagentCount2`, `reagentCount3`, `reagentCount4`, `reagentCount5`, `reagentCount6`, `reagentCount7`, `reagentCount8`,\n"
            << "  `equippedItemClass`, `equippedItemSubClassMask`, `equippedItemInventoryTypeMask`,\n"
            << "  `effect1`, `effect2`, `effect3`, `effectDieSides1`, `effectDieSides2`, `effectDieSides3`,\n"
            << "  `effectBaseDice1`, `effectBaseDice2`, `effectBaseDice3`,\n"
            << "  `effectBasePoints1`, `effectBasePoints2`, `effectBasePoints3`,\n"
            << "  `effectImplicitTargetA1`, `effectImplicitTargetA2`, `effectImplicitTargetA3`,\n"
            << "  `effectApplyAuraName1`, `effectApplyAuraName2`, `effectApplyAuraName3`,\n"
            << "  `effectAmplitude1`, `effectItemType1`, `effectMiscValue1`, `effectMiscValue2`, `effectMiscValue3`,\n"
            << "  `spellVisual1`, `spellIconId`, `name`, `nameFlags`, `nameSubtext`, `nameSubtextFlags`,\n"
            << "  `description`, `descriptionFlags`, `auraDescription`, `auraDescriptionFlags`,\n"
            << "  `dmgClass`, `preventionType`, `stanceBarOrder`, `dmgMultiplier1`, `dmgMultiplier2`, `dmgMultiplier3`, `script_name`\n"
            << ") VALUES\n";

        for (size_t i = 0; i < spells.size(); ++i)
        {
            auto const& s = spells[i];
            out << "("
                << s.dbc[0] << ", " << s.dbc[1] << ", " << s.dbc[2] << ", " << s.dbc[3] << ", " << s.dbc[4] << ", " << s.dbc[5] << ", "
                << s.dbc[6] << ", " << s.dbc[7] << ", " << s.dbc[8] << ", " << s.dbc[9] << ", " << s.dbc[10] << ", "
                << s.dbc[11] << ", " << s.dbc[12] << ", " << s.dbc[13] << ", " << s.dbc[14] << ", " << s.dbc[15] << ", "
                << s.dbc[16] << ", " << s.dbc[17] << ", " << s.dbc[18] << ", " << s.dbc[19] << ", " << s.dbc[20] << ", "
                << s.dbc[21] << ", " << s.dbc[22] << ", " << s.dbc[23] << ", " << s.dbc[24] << ", " << s.dbc[25] << ", " << s.dbc[26] << ", "
                << s.dbc[27] << ", " << s.dbc[28] << ", " << s.dbc[29] << ", " << s.dbc[30] << ", " << s.dbc[31] << ", "
                << s.dbc[32] << ", " << s.dbc[33] << ", " << s.dbc[34] << ", " << s.dbc[35] << ", " << s.dbc[36] << ", 0, "
                << s.dbc[38] << ", " << s.dbc[39] << ", " << s.dbc[40] << ", " << s.dbc[41] << ", "
                << AsInt32(s.dbc[42]) << ", " << AsInt32(s.dbc[43]) << ", " << AsInt32(s.dbc[44]) << ", 0, 0, 0, 0, 0, "
                << s.dbc[50] << ", " << s.dbc[51] << ", " << s.dbc[52] << ", 0, 0, 0, 0, 0, "
                << AsInt32(s.dbc[58]) << ", 0, 0, "
                << s.dbc[61] << ", " << s.dbc[62] << ", " << s.dbc[63] << ", "
                << AsInt32(s.dbc[64]) << ", " << AsInt32(s.dbc[65]) << ", " << AsInt32(s.dbc[66]) << ", "
                << s.dbc[67] << ", " << s.dbc[68] << ", " << s.dbc[69] << ", "
                << AsInt32(s.dbc[76]) << ", " << AsInt32(s.dbc[77]) << ", " << AsInt32(s.dbc[78]) << ", "
                << s.dbc[82] << ", " << s.dbc[83] << ", " << s.dbc[84] << ", "
                << s.dbc[91] << ", " << s.dbc[92] << ", " << s.dbc[93] << ", "
                << s.dbc[94] << ", " << s.dbc[103] << ", "
                << AsInt32(s.dbc[106]) << ", " << AsInt32(s.dbc[107]) << ", " << AsInt32(s.dbc[108]) << ", "
                << s.dbc[115] << ", " << s.dbc[117] << ", "
                << "'" << SqlEscape(s.name) << "', " << DEFAULT_LOCALE_FLAGS << ", "
                << "'" << SqlEscape(s.rank) << "', " << DEFAULT_LOCALE_FLAGS << ", "
                << "'" << SqlEscape(s.description) << "', " << DEFAULT_LOCALE_FLAGS << ", "
                << "'" << SqlEscape(s.auraDescription) << "', " << DEFAULT_LOCALE_FLAGS << ", "
                << s.dbc[164] << ", " << s.dbc[165] << ", -1, 1, 1, 1, '" << SqlEscape(s.scriptName) << "')"
                << (i + 1 == spells.size() ? ";\n\n" : ",\n");
        }

        // 2. Class-Buff Mutual Exclusion Spell Groups (2101..2107, SPELL_GROUP_STACK_RULE_POWERFULL_CHAIN = 3)
        out << "DELETE FROM `spell_group` WHERE `group_id` BETWEEN 2101 AND 2107;\n";
        out << "DELETE FROM `spell_group_stack_rules` WHERE `group_id` BETWEEN 2101 AND 2107;\n";
        out << "INSERT INTO `spell_group_stack_rules` (`group_id`, `stack_rule`) VALUES\n"
            << "(2101, 3), (2102, 3), (2103, 3), (2104, 3), (2105, 3), (2106, 3), (2107, 3);\n\n";

        out << "INSERT INTO `spell_group` (`group_id`, `group_spell_id`, `spell_id`) VALUES\n"
            // 2101: Skinning Hunter's Focus (+1% < +2% < +3% Dual Crit)
            << "(2101, 0, 71088), (2101, 1, 71089), (2101, 2, 71090),\n"
            // 2102: Mark/Gift of the Wild + Enchanted Lute (ascending power)
            << "(2102, 0, 1126), (2102, 1, 5232), (2102, 2, 71070), (2102, 3, 6756), (2102, 4, 5234),\n"
            << "(2102, 5, 71071), (2102, 6, 8907), (2102, 7, 9884), (2102, 8, 21849), (2102, 9, 9885), (2102, 10, 21850), (2102, 11, 71072),\n"
            // 2103: Blessing/Greater Blessing of Wisdom + Mana Well
            << "(2103, 0, 71073), (2103, 1, 19742), (2103, 2, 19850), (2103, 3, 71074), (2103, 4, 19852),\n"
            << "(2103, 5, 19853), (2103, 6, 71075), (2103, 7, 19854), (2103, 8, 25894), (2103, 9, 25290), (2103, 10, 25918),\n"
            // 2104: Arcane Intellect / Brilliance + Incense Candle
            << "(2104, 0, 1459), (2104, 1, 71076), (2104, 2, 1460), (2104, 3, 71077), (2104, 4, 1461),\n"
            << "(2104, 5, 10156), (2104, 6, 71078), (2104, 7, 10157), (2104, 8, 23028),\n"
            // 2105: Divine Spirit / Prayer of Spirit + Camp Banner
            << "(2105, 0, 71079), (2105, 1, 14752), (2105, 2, 71080), (2105, 3, 14818), (2105, 4, 71081),\n"
            << "(2105, 5, 14819), (2105, 6, 27841), (2105, 7, 27681),\n"
            // 2106: Blessing/Greater Blessing of Might + Lodestone
            << "(2106, 0, 19740), (2106, 1, 71082), (2106, 2, 19834), (2106, 3, 19835), (2106, 4, 71083),\n"
            << "(2106, 5, 19836), (2106, 6, 71084), (2106, 7, 19837), (2106, 8, 19838), (2106, 9, 25782), (2106, 10, 25291), (2106, 11, 25916),\n"
            // 2107: Strength of Earth + Camp Whetstone
            << "(2107, 0, 71085), (2107, 1, 8076), (2107, 2, 71086), (2107, 3, 8162), (2107, 4, 71087),\n"
            << "(2107, 5, 8163), (2107, 6, 10441), (2107, 7, 25362);\n\n";

        // 3. skill_line_ability (60000..60032)
        out << "DELETE FROM `skill_line_ability` WHERE `id` BETWEEN 60000 AND 60049;\n";
        out << "INSERT INTO `skill_line_ability` (`id`, `skill_id`, `spell_id`, `race_mask`, `class_mask`, `req_skill_value`, `superseded_by_spell`, `learn_on_get_skill`, `max_value`, `min_value`, `req_train_points`) VALUES\n";
        for (size_t i = 0; i < abilities.size(); ++i)
        {
            auto const& a = abilities[i];
            out << "(" << a.id << ", " << a.skillId << ", " << a.spellId << ", 0, 0, "
                << a.reqSkillValue << ", 0, 0, " << a.maxVal << ", " << a.minVal << ", 0)"
                << (i + 1 == abilities.size() ? ";\n\n" : ",\n");
        }

        // 4. item_template (95100..95135)
        out << "DELETE FROM `item_template` WHERE `entry` BETWEEN 95100 AND 95149;\n";
        out << "INSERT INTO `item_template` (\n"
            << "  `entry`, `class`, `subclass`, `name`, `description`, `display_id`, `quality`, `flags`,\n"
            << "  `buy_count`, `buy_price`, `sell_price`, `inventory_type`, `allowable_class`, `allowable_race`,\n"
            << "  `item_level`, `required_level`, `required_skill`, `required_skill_rank`, `max_count`, `stackable`,\n"
            << "  `spellid_1`, `spelltrigger_1`, `spellcharges_1`, `spellcooldown_1`, `spellcategory_1`, `spellcategorycooldown_1`,\n"
            << "  `bonding`, `material`\n"
            << ") VALUES\n";

        for (auto const& p : CampingData::kCampProps)
        {
            uint32_t const ilvl = (p.tier == 1) ? 15 : (p.tier == 2 ? 35 : 60);
            out << "(" << p.itemId << ", 0, 0, '" << SqlEscape(p.name) << "', '" << SqlEscape(p.itemDescription) << "', "
                << p.itemDisplayId << ", " << static_cast<uint32_t>(p.itemQuality) << ", 64, "
                << "1, " << p.buyPrice << ", " << p.sellPrice << ", 0, -1, -1, "
                << ilvl << ", 1, 0, 0, 0, 5, "
                << p.placeSpellId << ", 0, -1, 1000, 0, -1, 0, 1),\n";
        }
        for (size_t i = 0; i < 6; ++i)
        {
            auto const& f = CampingData::kFeastItems[i];
            // flags = 2 (Conjured item), spellcharges_1 = -1 (consumed on eat/drink)
            out << "(" << f.itemId << ", 0, 0, '" << SqlEscape(f.name) << "', '" << SqlEscape(f.description) << "', "
                << f.displayId << ", 1, 66, "
                << "5, 0, 0, 0, -1, -1, "
                << static_cast<uint32_t>(f.reqLevel + 5) << ", " << static_cast<uint32_t>(f.reqLevel) << ", 0, 0, 0, 20, "
                << f.spellId << ", 0, -1, 0, " << f.spellCat << ", 1000, 0, -1)"
                << (i + 1 == 6 ? ";\n\n" : ",\n");
        }

        // 5. gameobject_template (2100100..2100139)
        out << "DELETE FROM `gameobject_template` WHERE `entry` BETWEEN 2100100 AND 2100149;\n";
        out << "INSERT INTO `gameobject_template` (`entry`, `type`, `displayId`, `name`, `faction`, `flags`, `size`, `data0`, `data1`, `script_name`) VALUES\n";
        for (auto const& cf : CampingData::kCampfires)
        {
            // type = 8 (GAMEOBJECT_TYPE_SPELL_FOCUS), data0 = 4 (Cooking Fire focus), data1 = 10 (radius)
            out << "(" << cf.goEntry << ", 8, " << cf.goDisplayId << ", '" << SqlEscape(cf.name) << "', 0, 0, "
                << cf.goSize << ", 4, 10, 'go_camping_campfire'),\n";
        }
        for (size_t i = 0; i < 30; ++i)
        {
            auto const& p = CampingData::kCampProps[i];
            uint32_t data0 = 0;
            uint32_t data1 = 0;
            char const* script = "";
            if (p.goType == 7) // Chair: 1 slot, height 2 -> clicking sits character down!
            {
                data0 = 1;
                data1 = 2;
            }
            else if (p.category == CampingData::PropCategory::FeastTable)
            {
                script = "go_camping_feast_table";
            }
            out << "(" << p.goEntry << ", " << static_cast<uint32_t>(p.goType) << ", " << p.goDisplayId
                << ", '" << SqlEscape(p.name) << "', 0, 0, " << p.goSize << ", "
                << data0 << ", " << data1 << ", '" << script << "')"
                << (i + 1 == 30 ? ";\n\n" : ",\n");
        }

        // 6. creature_template, creature spawns, and npc_vendor (95100..95103)
        out << "DELETE FROM `creature_template` WHERE `entry` BETWEEN 95100 AND 95103;\n";
        out << "INSERT INTO `creature_template` (\n"
            << "  `entry`, `display_id1`, `name`, `subname`, `level_min`, `level_max`,\n"
            << "  `health_min`, `health_max`, `faction`, `npc_flags`, `scale`, `unit_class`, `type`, `civilian`, `script_name`\n"
            << ") VALUES\n"
            << "(95100, 14612, 'Marshal Vance', 'Expedition Camp Outfitter', 45, 45, 2500, 2500, 35, 1, 1.0, 1, 7, 1, 'npc_camping_outfitter'),\n"
            << "(95101, 14379, 'Scrap Reagent Dispenser', 'Camp Supply Unit', 20, 20, 800, 800, 35, 5, 0.8, 1, 9, 1, ''),\n"
            << "(95102, 14379, 'Camp Field Repair Bot', 'Camp Repair & Supply Unit', 40, 40, 1600, 1600, 35, 16389, 0.95, 1, 9, 1, ''),\n"
            << "(95103, 1097,  'Master Tinkering Rig', 'Master Camp Steward', 60, 60, 3200, 3200, 35, 16389, 1.1, 1, 9, 1, '');\n\n";

        out << "DELETE FROM `npc_vendor` WHERE `entry` BETWEEN 95101 AND 95103;\n";
        out << "INSERT INTO `npc_vendor` (`entry`, `slot`, `item`, `maxcount`, `incrtime`, `itemflags`, `condition_id`) VALUES\n"
            // Tier I Bot: Simple Wood, Vials, Thread, Salt, Basic Ammo
            << "(95101, 1, 4470, 0, 0, 0, 0), (95101, 2, 3371, 0, 0, 0, 0), (95101, 3, 2320, 0, 0, 0, 0), (95101, 4, 2512, 0, 0, 0, 0), (95101, 5, 2516, 0, 0, 0, 0),\n"
            // Tier II Bot: + Leaded Vial, Fine Thread, Heavy Shot / Razor Arrow
            << "(95102, 1, 4470, 0, 0, 0, 0), (95102, 2, 3372, 0, 0, 0, 0), (95102, 3, 2321, 0, 0, 0, 0), (95102, 4, 3030, 0, 0, 0, 0), (95102, 5, 3033, 0, 0, 0, 0),\n"
            // Tier III Bot: + Star Wood, Crystal Vial, Rune Thread, Thorium Headed Arrow / Thorium Shells, Arcane Powder, Sacred Candle
            << "(95103, 1, 4470, 0, 0, 0, 0), (95103, 2, 11291, 0, 0, 0, 0), (95103, 3, 8925, 0, 0, 0, 0), (95103, 4, 14341, 0, 0, 0, 0),\n"
            << "(95103, 5, 17020, 0, 0, 0, 0), (95103, 6, 17029, 0, 0, 0, 0), (95103, 7, 18042, 0, 0, 0, 0), (95103, 8, 15997, 0, 0, 0, 0);\n\n";

        // Spawn Expedition Camp Outfitter in Goldshire, Stormwind, Razor Hill, Orgrimmar, and Thunder Bluff
        out << "DELETE FROM `creature` WHERE `guid` BETWEEN 2700001 AND 2700005;\n";
        out << "INSERT INTO `creature` (`guid`, `id`, `map`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecsmin`, `spawntimesecsmax`) VALUES\n"
            << "(2700001, 95100, 0, -9464.50,    22.80,  56.95, 1.50, 300, 300),\n" // Goldshire Inn
            << "(2700002, 95100, 0, -8612.20,   366.10,  99.71, 0.78, 300, 300),\n" // Stormwind Old Town (Cooking Trainer)
            << "(2700003, 95100, 1,   338.50, -4688.00,  16.55, 4.18, 300, 300),\n" // Razor Hill Inn
            << "(2700004, 95100, 1,  1770.80, -4484.20,  45.55, 1.80, 300, 300),\n" // Orgrimmar Drag (Cooking Trainer)
            << "(2700005, 95100, 1, -1218.00,   -11.20, 165.95, 5.37, 300, 300);\n"; // Thunder Bluff (Cooking Trainer)

        out.close();
        std::cout << "[SQL] Generated world SQL migration at " << sqlPath.string()
                  << " (" << spells.size() << " spells, " << abilities.size() << " skill abilities)\n";
    }

    void BuildClientPatchMpq(fs::path const& clientDir)
    {
        fs::path const dataDir = clientDir / "Data";
        if (!fs::exists(dataDir))
            throw std::runtime_error("Client Data directory not found: " + dataDir.string());

        // 1. Load authoritative Spell.dbc & SkillLineAbility.dbc from base MPQs (excluding patch-c.mpq)
        auto rawSpell = ReadFileFromClientMpqs(dataDir, "DBFilesClient\\Spell.dbc");
        auto rawSkill = ReadFileFromClientMpqs(dataDir, "DBFilesClient\\SkillLineAbility.dbc");

        DbcImage spellDbc = DbcImage::Parse(rawSpell, SPELL_DBC_FIELDS, "Spell.dbc");
        DbcImage skillDbc = DbcImage::Parse(rawSkill, SKILL_LINE_ABILITY_DBC_FIELDS, "SkillLineAbility.dbc");

        // Sanity-check field layout against known Vanilla Spell 818 ("Basic Campfire")
        auto const* basicCampfire = spellDbc.FindRowById(818);
        if (!basicCampfire)
            throw std::runtime_error("Sanity check failed: Spell 818 (Basic Campfire) not found in Spell.dbc");
        std::string const spell818Name = spellDbc.GetString((*basicCampfire)[120]);
        if (spell818Name != "Basic Campfire")
        {
            throw std::runtime_error("Sanity check failed: Spell 818 name at col 120 was '" + spell818Name + "', expected 'Basic Campfire'");
        }

        // 2. Append / upsert all mod-camping Spell.dbc rows
        auto spells = BuildAllCampingSpells();
        for (auto& s : spells)
        {
            s.FinalizeStringsInto(spellDbc);
            std::vector<uint32_t> row(s.dbc, s.dbc + SPELL_DBC_FIELDS);
            spellDbc.UpsertRow(std::move(row));
        }

        // 3. Append / upsert all SkillLineAbility.dbc rows
        auto abilities = BuildAllSkillAbilities();
        for (auto const& a : abilities)
        {
            std::vector<uint32_t> row(SKILL_LINE_ABILITY_DBC_FIELDS, 0);
            row[0]  = a.id;
            row[1]  = a.skillId;
            row[2]  = a.spellId;
            row[7]  = a.reqSkillValue;
            row[10] = a.maxVal;
            row[11] = a.minVal;
            skillDbc.UpsertRow(std::move(row));
        }

        auto outSpellBytes = spellDbc.Serialize();
        auto outSkillBytes = skillDbc.Serialize();

        // Write temporary DBC files, then pack into Data/patch-c.mpq via StormLib
        fs::path const tempDir = fs::temp_directory_path() / "tortoise_camping_dbc";
        fs::create_directories(tempDir);
        fs::path const tmpSpell = tempDir / "Spell.dbc";
        fs::path const tmpSkill = tempDir / "SkillLineAbility.dbc";

        {
            std::ofstream f1(tmpSpell, std::ios::binary);
            f1.write(reinterpret_cast<char const*>(outSpellBytes.data()), static_cast<std::streamsize>(outSpellBytes.size()));
            std::ofstream f2(tmpSkill, std::ios::binary);
            f2.write(reinterpret_cast<char const*>(outSkillBytes.data()), static_cast<std::streamsize>(outSkillBytes.size()));
        }

        fs::path const patchMpqPath = dataDir / "patch-c.mpq";
        if (fs::exists(patchMpqPath))
            fs::remove(patchMpqPath);

        HANDLE hOutMpq = nullptr;
        std::string const mpqPathStr = patchMpqPath.string();
        if (!SFileCreateArchive(mpqPathStr.c_str(), MPQ_CREATE_ARCHIVE_V1, 64, &hOutMpq))
            throw std::runtime_error("StormLib SFileCreateArchive failed for " + mpqPathStr);

        if (!SFileAddFileEx(hOutMpq, tmpSpell.string().c_str(), "DBFilesClient\\Spell.dbc",
                            MPQ_FILE_COMPRESS | MPQ_FILE_REPLACEEXISTING, MPQ_COMPRESSION_ZLIB, MPQ_COMPRESSION_ZLIB))
        {
            SFileCloseArchive(hOutMpq);
            throw std::runtime_error("StormLib SFileAddFileEx failed for Spell.dbc");
        }

        if (!SFileAddFileEx(hOutMpq, tmpSkill.string().c_str(), "DBFilesClient\\SkillLineAbility.dbc",
                            MPQ_FILE_COMPRESS | MPQ_FILE_REPLACEEXISTING, MPQ_COMPRESSION_ZLIB, MPQ_COMPRESSION_ZLIB))
        {
            SFileCloseArchive(hOutMpq);
            throw std::runtime_error("StormLib SFileAddFileEx failed for SkillLineAbility.dbc");
        }

        SFileFlushArchive(hOutMpq);
        SFileCloseArchive(hOutMpq);

        std::cout << "[MPQ] Successfully built " << mpqPathStr
                  << " (Spell.dbc rows: " << spellDbc.header.recordCount
                  << ", SkillLineAbility.dbc rows: " << skillDbc.header.recordCount << ")\n";
    }

    void VerifyClientPatchMpq(fs::path const& clientDir)
    {
        fs::path const patchMpqPath = clientDir / "Data" / "patch-c.mpq";
        if (!fs::exists(patchMpqPath))
            throw std::runtime_error("Missing patch-c.mpq at " + patchMpqPath.string());

        HANDLE hMpq = nullptr;
        if (!SFileOpenArchive(patchMpqPath.string().c_str(), 0, MPQ_OPEN_READ_ONLY, &hMpq))
            throw std::runtime_error("Failed to reopen patch-c.mpq");

        auto readArchived = [&](char const* name) {
            HANDLE hFile = nullptr;
            if (!SFileOpenFileEx(hMpq, name, 0, &hFile))
                throw std::runtime_error(std::string("Missing file in patch-c.mpq: ") + name);
            DWORD sz = SFileGetFileSize(hFile, nullptr);
            std::vector<uint8_t> buf(sz);
            DWORD rd = 0;
            if (!SFileReadFile(hFile, buf.data(), sz, &rd, nullptr) || rd != sz)
            {
                SFileCloseFile(hFile);
                throw std::runtime_error(std::string("Read failed in patch-c.mpq: ") + name);
            }
            SFileCloseFile(hFile);
            return buf;
        };

        auto spellBuf = readArchived("DBFilesClient\\Spell.dbc");
        auto skillBuf = readArchived("DBFilesClient\\SkillLineAbility.dbc");
        SFileCloseArchive(hMpq);

        DbcImage spellDbc = DbcImage::Parse(spellBuf, SPELL_DBC_FIELDS, "patch-c Spell.dbc");
        DbcImage skillDbc = DbcImage::Parse(skillBuf, SKILL_LINE_ABILITY_DBC_FIELDS, "patch-c SkillLineAbility.dbc");

        auto expectedSpells = BuildAllCampingSpells();
        for (auto const& s : expectedSpells)
        {
            auto const* row = spellDbc.FindRowById(s.dbc[0]);
            if (!row)
                throw std::runtime_error("Verify failed: missing spell " + std::to_string(s.dbc[0]));
            if (std::string(spellDbc.GetString((*row)[120])) != s.name)
                throw std::runtime_error("Verify failed: spell name mismatch for " + std::to_string(s.dbc[0]));
        }

        // Explicitly verify Skinning Hunter's Focus I/II/III (+1%/+2%/+3% Dual Crit -> basePoints 0/1/2 on aura 52 & 57)
        for (int t = 0; t < 3; ++t)
        {
            auto const* critRow = spellDbc.FindRowById(71088 + t);
            if (!critRow || (*critRow)[91] != 52 || (*critRow)[92] != 57 ||
                AsInt32((*critRow)[76]) != t || AsInt32((*critRow)[77]) != t)
            {
                throw std::runtime_error("Verify failed: Hunter's Focus dual crit mismatch on tier " + std::to_string(t + 1));
            }
        }

        auto expectedSkills = BuildAllSkillAbilities();
        for (auto const& a : expectedSkills)
        {
            auto const* row = skillDbc.FindRowById(a.id);
            if (!row || (*row)[1] != a.skillId || (*row)[2] != a.spellId)
                throw std::runtime_error("Verify failed: missing/mismatched SkillLineAbility " + std::to_string(a.id));
        }

        std::cout << "[VERIFY] PASSED! Verified " << expectedSpells.size() << " custom spells and "
                  << expectedSkills.size() << " trade-skill abilities inside " << patchMpqPath.string() << "\n";
    }
} // namespace

int main(int argc, char* argv[])
{
    try
    {
        if (argc < 3)
        {
            std::cerr << "Usage:\n"
                      << "  camping_patch_builder --emit-sql <world_sql_path>\n"
                      << "  camping_patch_builder --client <client_dir>\n"
                      << "  camping_patch_builder --verify <client_dir>\n";
            return 1;
        }

        std::string const mode = argv[1];
        fs::path const target = argv[2];

        if (mode == "--emit-sql")
            EmitWorldSql(target);
        else if (mode == "--client")
            BuildClientPatchMpq(target);
        else if (mode == "--verify")
            VerifyClientPatchMpq(target);
        else
            throw std::runtime_error("Unknown option: " + mode);

        return 0;
    }
    catch (std::exception const& ex)
    {
        std::cerr << "[ERROR] " << ex.what() << "\n";
        return 1;
    }
}
