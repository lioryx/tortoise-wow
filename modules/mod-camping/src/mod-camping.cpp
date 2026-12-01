#include "scriptPCH.h"
#include "ScriptObjects.h"
#include "Config/Config.h"
#include "Database/DatabaseEnv.h"
#include "CampingData.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <mutex>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace
{
    constexpr char const* ADDON_PREFIX = "INF_CAMP";

    struct CampingConfig
    {
        bool   enabled             = true;
        float  campfireRadius      = 10.0f;
        float  minCampfireDistance = 20.0f;
        uint32 restRequiredSec     = 60;
        uint32 sharedCooldownSec   = 3600;
        uint32 maxPropsPerPlayer   = 1;
        bool   partyOnlyBuffs      = false;

        void Load()
        {
            enabled             = sConfig.GetBoolDefault("Camping.Enable", true);
            campfireRadius      = sConfig.GetFloatDefault("Camping.CampfireRadius", 10.0f);
            minCampfireDistance = sConfig.GetFloatDefault("Camping.MinCampfireDistance", 20.0f);
            restRequiredSec     = static_cast<uint32>(std::max(1, sConfig.GetIntDefault("Camping.RestRequiredSec", 60)));
            sharedCooldownSec   = static_cast<uint32>(std::max(0, sConfig.GetIntDefault("Camping.SharedCooldownSec", 3600)));
            maxPropsPerPlayer   = static_cast<uint32>(std::max(1, sConfig.GetIntDefault("Camping.MaxPropsPerPlayer", 1)));
            partyOnlyBuffs      = sConfig.GetBoolDefault("Camping.PartyOnlyBuffs", false);
        }
    };

    CampingConfig g_cfg;

    class CampingCooldownMgr
    {
    public:
        void LoadFromDB()
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_nextPlaceTime.clear();

            std::unique_ptr<QueryResult> result(CharacterDatabase.Query("SELECT guid, next_place_time FROM character_camping_cooldown"));
            if (!result)
                return;

            time_t const now = std::time(nullptr);
            do
            {
                Field* fields = result->Fetch();
                uint32 guidLow = fields[0].GetUInt32();
                time_t nextTime = static_cast<time_t>(fields[1].GetUInt64());
                if (nextTime > now)
                    m_nextPlaceTime[guidLow] = nextTime;
            } while (result->NextRow());
        }

        uint32 GetRemainingSec(uint32 guidLow) const
        {
            if (g_cfg.sharedCooldownSec == 0)
                return 0;

            std::lock_guard<std::mutex> lock(m_mutex);
            auto itr = m_nextPlaceTime.find(guidLow);
            if (itr == m_nextPlaceTime.end())
                return 0;

            time_t const now = std::time(nullptr);
            return (itr->second > now) ? static_cast<uint32>(itr->second - now) : 0;
        }

        void StartCooldown(uint32 guidLow)
        {
            if (g_cfg.sharedCooldownSec == 0)
                return;

            time_t const nextTime = std::time(nullptr) + static_cast<time_t>(g_cfg.sharedCooldownSec);
            {
                std::lock_guard<std::mutex> lock(m_mutex);
                m_nextPlaceTime[guidLow] = nextTime;
            }

            CharacterDatabase.PExecute(
                "REPLACE INTO character_camping_cooldown (guid, next_place_time) VALUES (%u, %llu)",
                guidLow, static_cast<unsigned long long>(nextTime));
        }

        void ResetCooldown(uint32 guidLow)
        {
            {
                std::lock_guard<std::mutex> lock(m_mutex);
                m_nextPlaceTime.erase(guidLow);
            }
            CharacterDatabase.PExecute("DELETE FROM character_camping_cooldown WHERE guid = %u", guidLow);
        }

    private:
        mutable std::mutex m_mutex;
        std::unordered_map<uint32, time_t> m_nextPlaceTime;
    };

    CampingCooldownMgr g_cooldownMgr;

    void GetForwardSpawnPosition(WorldObject* source, float distance, float& x, float& y, float& z, float& orientation, float& rot2, float& rot3)
    {
        source->GetSafePosition(x, y, z);
        x += distance * std::cos(source->GetOrientation());
        y += distance * std::sin(source->GetOrientation());
        orientation = remainderf(source->GetOrientation() + M_PI_F, M_PI_F * 2.0f);
        rot2 = std::sin(orientation / 2.0f);
        rot3 = std::cos(orientation / 2.0f);
    }

    bool IsBlockedCapitalOrIndoor(Player* player)
    {
        uint32 const zoneId = player->GetZoneId();
        bool const isCapital = (zoneId == 1519 || zoneId == 1637 || zoneId == 1497 ||
                                zoneId == 1537 || zoneId == 1657 || zoneId == 1638);
        if (isCapital || player->GetMap()->IsDungeon() || player->InBattleGround())
            return true;

        if (player->IsInWater() || !player->GetTerrain()->IsOutdoors(player->GetPositionX(), player->GetPositionY(), player->GetPositionZ()))
            return true;

        return false;
    }

    bool IsBusyForCampAction(Player* player)
    {
        return player->IsInCombat() || player->IsBeingTeleported() ||
               player->GetDeathState() == CORPSE || player->IsMoving() || player->IsMounted();
    }

    GameObject* FindNearestCampfire(WorldObject const* center, float range)
    {
        GameObject* bestGo = nullptr;
        float bestDist = range + 1.0f;

        for (auto const& cf : CampingData::kCampfires)
        {
            if (GameObject* go = center->FindNearestGameObject(cf.goEntry, range))
            {
                float const dist = center->GetDistance(go);
                if (dist < bestDist)
                {
                    bestDist = dist;
                    bestGo = go;
                }
            }
        }
        return bestGo;
    }

    std::string FormatMoney(uint32 copper)
    {
        uint32 const gold = copper / 10000;
        uint32 const silver = (copper / 100) - (gold * 100);
        uint32 const remCopper = copper - (gold * 10000) - (silver * 100);

        std::ostringstream oss;
        if (gold > 0)
            oss << gold << "g ";
        if (silver > 0)
            oss << silver << "s ";
        if (remCopper > 0 || (gold == 0 && silver == 0))
            oss << remCopper << "c";
        return oss.str();
    }

    const char* GetProfessionName(uint32 skillId)
    {
        switch (skillId)
        {
            case CampingData::SKILL_ID_BLACKSMITHING:  return "Blacksmithing";
            case CampingData::SKILL_ID_LEATHERWORKING: return "Leatherworking";
            case CampingData::SKILL_ID_ALCHEMY:        return "Alchemy";
            case CampingData::SKILL_ID_HERBALISM:      return "Herbalism";
            case CampingData::SKILL_ID_COOKING:        return "Cooking";
            case CampingData::SKILL_ID_MINING:         return "Mining";
            case CampingData::SKILL_ID_TAILORING:      return "Tailoring";
            case CampingData::SKILL_ID_ENGINEERING:    return "Engineering";
            case CampingData::SKILL_ID_ENCHANTING:     return "Enchanting";
            case CampingData::SKILL_ID_SKINNING:       return "Skinning";
            default:                                   return "Profession";
        }
    }

    //=========================================================================
    // Campfire GameObject AI
    //=========================================================================
    struct PlacedPropEntry
    {
        ObjectGuid                   goGuid;
        ObjectGuid                   botGuid;
        ObjectGuid                   placerGuid;
        CampingData::CampPropDef const* def = nullptr;
    };

    class go_camping_campfire_ai : public GameObjectAI
    {
    public:
        explicit go_camping_campfire_ai(GameObject* pGo)
            : GameObjectAI(pGo)
            , m_tierDef(CampingData::FindCampfireByGo(pGo->GetEntry()))
            , m_tickTimer(1000)
        {
            uint32 const dur = m_tierDef ? m_tierDef->durationSec : 900;
            m_expireTime = std::time(nullptr) + static_cast<time_t>(dur);
            m_ownerGuid = pGo->GetOwnerGuid();
        }

        ~go_camping_campfire_ai() override
        {
            NotifyLeavingAll();
            CleanupChildren();
        }

        void SetOwnerGuidExplicit(ObjectGuid ownerGuid)
        {
            m_ownerGuid = ownerGuid;
        }

        uint32 GetRemainingSeconds() const
        {
            time_t const now = std::time(nullptr);
            return (m_expireTime > now) ? static_cast<uint32>(m_expireTime - now) : 0;
        }

        uint32 GetUsedSlots() const
        {
            return static_cast<uint32>(m_props.size());
        }

        uint32 GetMaxSlots() const
        {
            return m_tierDef ? m_tierDef->maxProps : 3;
        }

        CampingData::CampfireTierDef const* GetTierDef() const
        {
            return m_tierDef;
        }

        std::vector<PlacedPropEntry> const& GetProps() const
        {
            return m_props;
        }

        void PruneExpiredProps()
        {
            if (!me || !me->IsInWorld())
                return;

            Map* map = me->GetMap();
            for (auto itr = m_props.begin(); itr != m_props.end();)
            {
                GameObject* childGo = map->GetGameObject(itr->goGuid);
                if (!childGo || !childGo->IsInWorld())
                {
                    if (!itr->botGuid.IsEmpty())
                    {
                        if (Creature* bot = map->GetCreature(itr->botGuid))
                            bot->ForcedDespawn();
                    }
                    itr = m_props.erase(itr);
                }
                else
                {
                    ++itr;
                }
            }
        }

        bool CanPlaceProp(Player* player, CampingData::CampPropDef const* propDef, std::string& errorOut)
        {
            PruneExpiredProps();

            if (!m_tierDef)
            {
                errorOut = "Invalid campfire.";
                return false;
            }

            if (m_props.size() >= m_tierDef->maxProps)
            {
                errorOut = "This campfire has reached its decoration capacity (" +
                           std::to_string(m_props.size()) + "/" + std::to_string(m_tierDef->maxProps) + ").";
                return false;
            }

            uint32 playerPropCount = 0;
            for (auto const& p : m_props)
            {
                if (p.placerGuid == player->GetObjectGuid())
                    ++playerPropCount;

                if (p.def && p.def->category == propDef->category && p.def->tier >= propDef->tier)
                {
                    errorOut = "An equal or stronger decoration of that type is already active at this campfire.";
                    return false;
                }
            }

            if (playerPropCount >= g_cfg.maxPropsPerPlayer)
            {
                errorOut = "You have already placed your maximum number of decorations at this campfire.";
                return false;
            }

            return true;
        }

        void RegisterProp(ObjectGuid goGuid, ObjectGuid botGuid, ObjectGuid placerGuid, CampingData::CampPropDef const* propDef)
        {
            PruneExpiredProps();
            m_props.push_back({ goGuid, botGuid, placerGuid, propDef });
            BroadcastCampStateToNearby(false);
        }

        void UpdateAI(uint32 const uiDiff) override
        {
            if (!g_cfg.enabled || !me || !me->IsInWorld())
                return;

            if (m_tickTimer > uiDiff)
            {
                m_tickTimer -= uiDiff;
                return;
            }
            m_tickTimer = 1000;

            PruneExpiredProps();

            uint32 const remainSec = GetRemainingSeconds();
            if (remainSec <= 1)
            {
                NotifyLeavingAll();
                CleanupChildren();
                return;
            }

            BroadcastCampStateToNearby(true);
        }

    private:
        bool IsEligibleForCamp(Player* target) const
        {
            if (!target || !target->IsAlive())
                return false;

            if (!g_cfg.partyOnlyBuffs || m_ownerGuid.IsEmpty())
                return true;

            if (target->GetObjectGuid() == m_ownerGuid)
                return true;

            if (Player* owner = me->GetMap()->GetPlayer(m_ownerGuid))
                return owner->IsInSameRaidWith(target);

            return true;
        }

        uint8 GetHighestTentTier() const
        {
            uint8 bestTier = 0;
            for (auto const& p : m_props)
            {
                if (p.def && p.def->category == CampingData::PropCategory::TentRested && p.def->tier > bestTier)
                    bestTier = p.def->tier;
            }
            return bestTier;
        }

        void ApplyRestedBonusTick(Player* player, uint8 tentTier) const
        {
            player->SetFlag(PLAYER_FLAGS, PLAYER_FLAGS_RESTING);

            float rateMult = 0.35f;
            float capFrac  = 0.05f;
            if (tentTier == 1)
            {
                rateMult = 1.5f;
                capFrac  = 0.10f;
            }
            else if (tentTier == 2)
            {
                rateMult = 2.5f;
                capFrac  = 0.25f;
            }
            else if (tentTier >= 3)
            {
                rateMult = 4.0f;
                capFrac  = 0.50f;
            }

            float const xpForLevel = static_cast<float>(sObjectMgr.GetXPForLevel(player->GetLevel()));
            player->AddRestBonus(xpForLevel * Player::RESTED_XP_TENT_RATE * rateMult, player->GetRestBonusCap(capFrac));
        }

        bool HasStrongerGroupAura(Player const* player, uint32 candidateSpellId) const
        {
            for (auto const& kv : player->GetSpellAuraHolderMap())
            {
                uint32 const existingSpellId = kv.first;
                if (existingSpellId == candidateSpellId)
                    continue;

                SpellGroup group;
                SpellGroupStackRule const rule = sSpellMgr.CheckSpellGroupStackRules(existingSpellId, candidateSpellId, group);
                if (rule == SPELL_GROUP_STACK_RULE_POWERFULL_CHAIN &&
                    sSpellMgr.IsMorePowerfulSpell(existingSpellId, candidateSpellId, group))
                {
                    return true;
                }
            }
            return false;
        }

        uint32 ApplyActiveCampBuffs(Player* player) const
        {
            // Pick highest tier prop per stat category (0..6)
            CampingData::CampPropDef const* bestByCategory[static_cast<size_t>(CampingData::PropCategory::Count)] = {};
            for (auto const& p : m_props)
            {
                if (!p.def || p.def->buffSpellId == 0)
                    continue;

                size_t const idx = static_cast<size_t>(p.def->category);
                if (!bestByCategory[idx] || p.def->tier > bestByCategory[idx]->tier)
                    bestByCategory[idx] = p.def;
            }

            uint32 appliedCount = 0;
            for (auto const* propDef : bestByCategory)
            {
                if (!propDef || propDef->buffSpellId == 0)
                    continue;

                if (HasStrongerGroupAura(player, propDef->buffSpellId))
                    continue;

                player->CastSpell(player, propDef->buffSpellId, true);
                ++appliedCount;
            }
            return appliedCount;
        }

        std::string BuildStatePayload() const
        {
            uint8 const tier = m_tierDef ? m_tierDef->tier : 1;
            char const* campName = m_tierDef ? m_tierDef->name : "Campfire";
            uint32 const usedSlots = GetUsedSlots();
            uint32 const maxSlots = GetMaxSlots();
            uint32 const remainSec = GetRemainingSeconds();

            std::ostringstream oss;
            oss << "STATE|" << static_cast<uint32>(tier)
                << "|" << campName
                << "|" << usedSlots
                << "|" << maxSlots
                << "|" << remainSec << "|";

            bool first = true;
            for (auto const& p : m_props)
            {
                if (!p.def)
                    continue;
                if (!first)
                    oss << ";";
                first = false;
                oss << p.def->name << "~" << static_cast<uint32>(p.def->tier) << "~" << p.def->hudSummary;
            }
            return oss.str();
        }

        void BroadcastCampStateToNearby(bool processRestTick)
        {
            std::list<Player*> nearbyPlayers;
            MaNGOS::AnyPlayerInObjectRangeCheck check(me, g_cfg.campfireRadius);
            MaNGOS::PlayerListSearcher<MaNGOS::AnyPlayerInObjectRangeCheck> searcher(nearbyPlayers, check);
            Cell::VisitWorldObjects(me, searcher, g_cfg.campfireRadius);

            std::string const stateMsg = BuildStatePayload();
            uint8 const tentTier = GetHighestTentTier();
            std::unordered_set<uint32> currentGuids;

            for (Player* pPlayer : nearbyPlayers)
            {
                if (!IsEligibleForCamp(pPlayer))
                    continue;

                uint32 const guidLow = pPlayer->GetGUIDLow();
                currentGuids.insert(guidLow);

                if (processRestTick)
                {
                    ApplyRestedBonusTick(pPlayer, tentTier);

                    uint8 const standState = pPlayer->GetStandState();
                    bool const isSitting = (standState == UNIT_STAND_STATE_SIT || standState == UNIT_STAND_STATE_SLEEP) &&
                                           !pPlayer->IsInCombat() && !pPlayer->IsMoving();

                    if (isSitting)
                    {
                        uint32& sitSec = m_sitSeconds[guidLow];
                        ++sitSec;

                        if (sitSec == g_cfg.restRequiredSec)
                        {
                            uint32 const buffed = ApplyActiveCampBuffs(pPlayer);
                            if (buffed > 0)
                                ChatHandler(pPlayer).PSendSysMessage("You feel refreshed by the campfire! Granted %u camp buff(s) for 1 hour.", buffed);
                            else
                                ChatHandler(pPlayer).SendSysMessage("You feel well rested by the warmth of the campfire.");
                        }
                        else if (sitSec > g_cfg.restRequiredSec && ((sitSec - g_cfg.restRequiredSec) % 30 == 0))
                        {
                            ApplyActiveCampBuffs(pPlayer);
                        }
                    }
                    else
                    {
                        m_sitSeconds[guidLow] = 0;
                    }
                }

                uint32 const rawSit = m_sitSeconds[guidLow];
                uint32 const shownSit = std::min(rawSit, g_cfg.restRequiredSec);
                uint32 const buffedFlag = (rawSit >= g_cfg.restRequiredSec) ? 1 : 0;

                pPlayer->SendAddonMessage(ADDON_PREFIX, stateMsg);

                std::ostringstream restOss;
                restOss << "REST|" << shownSit << "|" << g_cfg.restRequiredSec << "|" << buffedFlag;
                pPlayer->SendAddonMessage(ADDON_PREFIX, restOss.str());
            }

            // Notify players who walked out of range since last tick
            for (uint32 oldGuidLow : m_playersInRange)
            {
                if (currentGuids.find(oldGuidLow) == currentGuids.end())
                {
                    m_sitSeconds.erase(oldGuidLow);
                    if (Player* oldPlayer = sObjectMgr.GetPlayer(ObjectGuid(HIGHGUID_PLAYER, oldGuidLow)))
                    {
                        if (oldPlayer->IsInWorld())
                            oldPlayer->SendAddonMessage(ADDON_PREFIX, "LEAVE");
                    }
                }
            }

            m_playersInRange = std::move(currentGuids);
        }

        void NotifyLeavingAll()
        {
            for (uint32 guidLow : m_playersInRange)
            {
                if (Player* player = sObjectMgr.GetPlayer(ObjectGuid(HIGHGUID_PLAYER, guidLow)))
                {
                    if (player->IsInWorld())
                        player->SendAddonMessage(ADDON_PREFIX, "LEAVE");
                }
            }
            m_playersInRange.clear();
            m_sitSeconds.clear();
        }

        void CleanupChildren()
        {
            if (!me || !me->GetMap())
                return;

            Map* map = me->GetMap();
            for (auto const& p : m_props)
            {
                if (GameObject* childGo = map->GetGameObject(p.goGuid))
                {
                    childGo->SetRespawnTime(0);
                    childGo->Delete();
                }
                if (!p.botGuid.IsEmpty())
                {
                    if (Creature* bot = map->GetCreature(p.botGuid))
                        bot->ForcedDespawn();
                }
            }
            m_props.clear();
        }

        CampingData::CampfireTierDef const* m_tierDef;
        ObjectGuid m_ownerGuid;
        time_t m_expireTime;
        uint32 m_tickTimer;
        std::vector<PlacedPropEntry> m_props;
        std::unordered_map<uint32, uint32> m_sitSeconds;
        std::unordered_set<uint32> m_playersInRange;
    };

    class go_camping_campfire : public GameObjectScript
    {
    public:
        go_camping_campfire() : GameObjectScript("go_camping_campfire") {}

        GameObjectAI* GetAI(GameObject* go) const override
        {
            return new go_camping_campfire_ai(go);
        }
    };

    //=========================================================================
    // Cooking Feast Table GameObject Script
    //=========================================================================
    class go_camping_feast_table : public GameObjectScript
    {
    public:
        go_camping_feast_table() : GameObjectScript("go_camping_feast_table") {}

        bool OnGossipHello(Player* player, GameObject* go) override
        {
            if (!player || !go)
                return false;

            CampingData::CampPropDef const* propDef = CampingData::FindPropByGo(go->GetEntry());
            if (!propDef)
                return false;

            player->PlayerTalkClass->ClearMenus();
            std::string const label = "Take Conjured Camp Rations & Herbal Tea (Tier " + std::to_string(propDef->tier) + ")";
            player->ADD_GOSSIP_ITEM(GOSSIP_ICON_CHAT, label.c_str(), GOSSIP_SENDER_MAIN, GOSSIP_ACTION_INFO_DEF + propDef->tier);
            player->SEND_GOSSIP_MENU(player->GetGossipTextId(go), go->GetObjectGuid());
            return true;
        }

        bool OnGossipSelect(Player* player, GameObject* /*go*/, uint32 /*sender*/, uint32 action) override
        {
            player->CLOSE_GOSSIP_MENU();
            if (action < GOSSIP_ACTION_INFO_DEF + 1 || action > GOSSIP_ACTION_INFO_DEF + 3)
                return true;

            uint8 const tier = static_cast<uint8>(action - GOSSIP_ACTION_INFO_DEF);
            for (auto const& feast : CampingData::kFeastItems)
            {
                if (feast.tier == tier)
                    player->StoreNewItemInBestSlots(feast.itemId, 5);
            }
            ChatHandler(player).SendSysMessage("You help yourself to warm camp rations and herbal tea.");
            return true;
        }
    };

    //=========================================================================
    // SpellScript: Build Basic / Sturdy / Grand Campfire
    //=========================================================================
    struct spell_camping_campfire_impl : public SpellScript
    {
        SpellCastResult OnCheckCast(Spell* spell, bool /*strict*/) const override
        {
            if (!g_cfg.enabled)
                return SPELL_FAILED_DONT_REPORT;

            Player* player = spell->m_casterUnit ? spell->m_casterUnit->ToPlayer() : nullptr;
            if (!player)
                return SPELL_CAST_OK;

            CampingData::CampfireTierDef const* tierDef = CampingData::FindCampfireBySpell(spell->m_spellInfo->Id);
            if (!tierDef)
                return SPELL_FAILED_DONT_REPORT;

            if (IsBusyForCampAction(player) || IsBlockedCapitalOrIndoor(player))
            {
                player->GetSession()->SendNotification("You can only build a campsite outdoors away from major cities.");
                return SPELL_FAILED_DONT_REPORT;
            }

            if (player->GetSkillValue(SKILL_COOKING) < tierDef->reqCooking)
            {
                ChatHandler(player).PSendSysMessage("Requires Cooking skill %u.", tierDef->reqCooking);
                return SPELL_FAILED_DONT_REPORT;
            }

            if (FindNearestCampfire(player, g_cfg.minCampfireDistance) != nullptr)
            {
                player->GetSession()->SendNotification("You cannot build a campfire that close to another campsite.");
                return SPELL_FAILED_DONT_REPORT;
            }

            return SPELL_CAST_OK;
        }

        bool OnEffectExecute(Spell* spell, SpellEffectIndex effIdx) const override
        {
            if (effIdx != EFFECT_INDEX_0)
                return false;

            Player* player = spell->m_casterUnit ? spell->m_casterUnit->ToPlayer() : nullptr;
            if (!player)
                return false;

            CampingData::CampfireTierDef const* tierDef = CampingData::FindCampfireBySpell(spell->m_spellInfo->Id);
            if (!tierDef)
                return false;

            float x, y, z, orientation, rot2, rot3;
            GetForwardSpawnPosition(player, 2.5f, x, y, z, orientation, rot2, rot3);

            GameObject* go = player->SummonGameObject(
                tierDef->goEntry, x, y, z, orientation, 0.0f, 0.0f, rot2, rot3, tierDef->durationSec, false);

            if (go)
            {
                go->SetOwnerGuid(player->GetObjectGuid());
                if (auto* ai = dynamic_cast<go_camping_campfire_ai*>(go->AI()))
                    ai->SetOwnerGuidExplicit(player->GetObjectGuid());

                player->UpdateCraftSkill(spell->m_spellInfo->Id);
                ChatHandler(player).PSendSysMessage(
                    "%s built! Supports up to %u decorations. Sit nearby for %u sec to receive 1-hour camp buffs.",
                    tierDef->name, tierDef->maxProps, g_cfg.restRequiredSec);
            }
            return false;
        }
    };

    class spell_camping_campfire : public SpellScriptLoader
    {
    public:
        spell_camping_campfire() : SpellScriptLoader("spell_camping_campfire") {}
        SpellScript* GetSpellScript() const override { return new spell_camping_campfire_impl(); }
    };

    //=========================================================================
    // SpellScript: Craft Herbalism / Skinning Camp Props (Spellbook)
    //=========================================================================
    struct spell_camping_craft_prop_impl : public SpellScript
    {
        SpellCastResult OnCheckCast(Spell* spell, bool /*strict*/) const override
        {
            if (!g_cfg.enabled)
                return SPELL_FAILED_DONT_REPORT;

            Player* player = spell->m_casterUnit ? spell->m_casterUnit->ToPlayer() : nullptr;
            if (!player)
                return SPELL_CAST_OK;

            CampingData::CampPropDef const* propDef = CampingData::FindPropByCraftSpell(spell->m_spellInfo->Id);
            if (!propDef)
                return SPELL_FAILED_DONT_REPORT;

            if (!player->HasSkill(static_cast<uint16>(propDef->skillId)) ||
                player->GetSkillValue(static_cast<uint16>(propDef->skillId)) < propDef->reqSkill)
            {
                ChatHandler(player).PSendSysMessage(
                    "Requires %s skill %u.", GetProfessionName(propDef->skillId), propDef->reqSkill);
                return SPELL_FAILED_DONT_REPORT;
            }

            return SPELL_CAST_OK;
        }

        void OnSuccessfulFinish(Spell* spell) const override
        {
            if (Player* player = spell->m_casterUnit ? spell->m_casterUnit->ToPlayer() : nullptr)
                player->UpdateCraftSkill(spell->m_spellInfo->Id);
        }
    };

    class spell_camping_craft_prop : public SpellScriptLoader
    {
    public:
        spell_camping_craft_prop() : SpellScriptLoader("spell_camping_craft_prop") {}
        SpellScript* GetSpellScript() const override { return new spell_camping_craft_prop_impl(); }
    };

    //=========================================================================
    // SpellScript: Place Camp Decoration Prop near Active Campfire
    //=========================================================================
    struct spell_camping_place_prop_impl : public SpellScript
    {
        SpellCastResult OnCheckCast(Spell* spell, bool /*strict*/) const override
        {
            if (!g_cfg.enabled)
                return SPELL_FAILED_DONT_REPORT;

            Player* player = spell->m_casterUnit ? spell->m_casterUnit->ToPlayer() : nullptr;
            if (!player)
                return SPELL_CAST_OK;

            CampingData::CampPropDef const* propDef = CampingData::FindPropByPlaceSpell(spell->m_spellInfo->Id);
            if (!propDef)
                return SPELL_FAILED_DONT_REPORT;

            if (IsBusyForCampAction(player))
            {
                player->GetSession()->SendNotification("You cannot place camp decorations right now.");
                return SPELL_FAILED_DONT_REPORT;
            }

            uint32 const remCd = g_cooldownMgr.GetRemainingSec(player->GetGUIDLow());
            if (remCd > 0)
            {
                uint32 const mins = (remCd + 59) / 60;
                ChatHandler(player).PSendSysMessage(
                    "Your camp decoration deployment is on cooldown (%u min remaining).", mins);
                return SPELL_FAILED_DONT_REPORT;
            }

            GameObject* campfireGo = FindNearestCampfire(player, g_cfg.campfireRadius);
            if (!campfireGo)
            {
                player->GetSession()->SendNotification("Must be placed within 10 yards of an active Campfire.");
                return SPELL_FAILED_DONT_REPORT;
            }

            auto* campfireAi = dynamic_cast<go_camping_campfire_ai*>(campfireGo->AI());
            if (!campfireAi)
            {
                player->GetSession()->SendNotification("Target campfire is not a valid campsite.");
                return SPELL_FAILED_DONT_REPORT;
            }

            std::string err;
            if (!campfireAi->CanPlaceProp(player, propDef, err))
            {
                player->GetSession()->SendNotification(err.c_str());
                return SPELL_FAILED_DONT_REPORT;
            }

            // Prevent placing two props directly on top of one another
            for (auto const& existing : campfireAi->GetProps())
            {
                if (GameObject* existingGo = player->GetMap()->GetGameObject(existing.goGuid))
                {
                    if (player->GetDistance(existingGo) < 1.5f)
                    {
                        player->GetSession()->SendNotification("Move slightly away from other placed decorations.");
                        return SPELL_FAILED_DONT_REPORT;
                    }
                }
            }

            return SPELL_CAST_OK;
        }

        bool OnEffectExecute(Spell* spell, SpellEffectIndex effIdx) const override
        {
            if (effIdx != EFFECT_INDEX_0)
                return false;

            Player* player = spell->m_casterUnit ? spell->m_casterUnit->ToPlayer() : nullptr;
            if (!player)
                return false;

            CampingData::CampPropDef const* propDef = CampingData::FindPropByPlaceSpell(spell->m_spellInfo->Id);
            if (!propDef)
                return false;

            GameObject* campfireGo = FindNearestCampfire(player, g_cfg.campfireRadius);
            auto* campfireAi = campfireGo ? dynamic_cast<go_camping_campfire_ai*>(campfireGo->AI()) : nullptr;
            if (!campfireAi)
                return false;

            uint32 const remainSec = std::max<uint32>(30, campfireAi->GetRemainingSeconds());

            float x, y, z, orientation, rot2, rot3;
            GetForwardSpawnPosition(player, 1.8f, x, y, z, orientation, rot2, rot3);

            GameObject* propGo = player->SummonGameObject(
                propDef->goEntry, x, y, z, orientation, 0.0f, 0.0f, rot2, rot3, remainSec, false);

            if (!propGo)
                return false;

            ObjectGuid botGuid;
            if (propDef->botCreatureEntry != 0)
            {
                if (Creature* bot = player->SummonCreature(
                        propDef->botCreatureEntry, x + 0.8f, y + 0.8f, z, orientation,
                        TEMPSUMMON_TIMED_DESPAWN, remainSec * 1000, false, 0, nullptr, false))
                {
                    botGuid = bot->GetObjectGuid();
                }
            }

            campfireAi->RegisterProp(propGo->GetObjectGuid(), botGuid, player->GetObjectGuid(), propDef);
            g_cooldownMgr.StartCooldown(player->GetGUIDLow());

            ChatHandler(player).PSendSysMessage(
                "Placed %s (%s)! Campfire slots: %u/%u.",
                propDef->name, propDef->hudSummary, campfireAi->GetUsedSlots(), campfireAi->GetMaxSlots());
            return false;
        }
    };

    class spell_camping_place_prop : public SpellScriptLoader
    {
    public:
        spell_camping_place_prop() : SpellScriptLoader("spell_camping_place_prop") {}
        SpellScript* GetSpellScript() const override { return new spell_camping_place_prop_impl(); }
    };

    //=========================================================================
    // CreatureScript: Expedition Camp Outfitter (Recipe Trainer)
    //=========================================================================
    class npc_camping_outfitter : public CreatureScript
    {
    public:
        npc_camping_outfitter() : CreatureScript("npc_camping_outfitter") {}

        bool OnGossipHello(Player* player, Creature* creature) override
        {
            player->PlayerTalkClass->ClearMenus();

            // 1. Cooking Campfire upgrades
            if (player->HasSkill(SKILL_COOKING))
            {
                uint16 const cookVal = player->GetSkillValue(SKILL_COOKING);
                for (size_t i = 0; i < 3; ++i)
                {
                    auto const& cf = CampingData::kCampfires[i];
                    if (!player->HasSpell(cf.spellId))
                    {
                        uint32 const cost = (i == 0) ? 100 : (i == 1 ? 2500 : 15000);
                        std::ostringstream oss;
                        if (cookVal >= cf.reqCooking)
                        {
                            oss << "[Learn Campfire] " << cf.name << " (" << static_cast<uint32>(cf.maxProps)
                                << " slots) - " << FormatMoney(cost);
                            player->ADD_GOSSIP_ITEM(GOSSIP_ICON_TRAINER, oss.str().c_str(), GOSSIP_SENDER_MAIN, 100 + static_cast<uint32>(i));
                        }
                        else
                        {
                            oss << "[Locked] " << cf.name << " (Requires Cooking " << cf.reqCooking << ")";
                            player->ADD_GOSSIP_ITEM(GOSSIP_ICON_CHAT, oss.str().c_str(), GOSSIP_SENDER_MAIN, 999);
                        }
                    }
                }
            }

            // 2. Profession Camp Decoration recipes
            uint32 shownRecipes = 0;
            for (size_t idx = 0; idx < 30; ++idx)
            {
                auto const& prop = CampingData::kCampProps[idx];
                if (!player->HasSkill(static_cast<uint16>(prop.skillId)))
                    continue;
                if (player->HasSpell(prop.craftSpellId))
                    continue;

                uint16 const curSkill = player->GetSkillValue(static_cast<uint16>(prop.skillId));
                std::ostringstream oss;
                if (curSkill >= prop.reqSkill)
                {
                    oss << "[" << GetProfessionName(prop.skillId) << " " << prop.reqSkill << "] "
                        << prop.name << " (" << prop.hudSummary << ") - " << FormatMoney(prop.learnCostCopper);
                    player->ADD_GOSSIP_ITEM(GOSSIP_ICON_TRAINER, oss.str().c_str(), GOSSIP_SENDER_MAIN, 200 + static_cast<uint32>(idx));
                    ++shownRecipes;
                }
                else if (shownRecipes < 12)
                {
                    oss << "[Locked: " << GetProfessionName(prop.skillId) << " " << prop.reqSkill << "] " << prop.name;
                    player->ADD_GOSSIP_ITEM(GOSSIP_ICON_CHAT, oss.str().c_str(), GOSSIP_SENDER_MAIN, 999);
                    ++shownRecipes;
                }
            }

            player->ADD_GOSSIP_ITEM(GOSSIP_ICON_CHAT, "How does the Camping & Decoration system work?", GOSSIP_SENDER_MAIN, 900);
            player->SEND_GOSSIP_MENU(GOSSIP_TEXT_TRAIN, creature->GetObjectGuid());
            return true;
        }

        bool OnGossipSelect(Player* player, Creature* creature, uint32 /*sender*/, uint32 action) override
        {
            if (action == 900)
            {
                ChatHandler(player).SendSysMessage(
                    "|cff00ff99[Infinite Camping]|r Build a Cooking Campfire outdoors (3/5/10 slots at Cooking 1/90/200), "
                    "place Profession Decorations within 10 yards, and /sit for 60 seconds to earn powerful 1-hour party buffs!");
                return OnGossipHello(player, creature);
            }

            if (action == 999)
            {
                player->GetSession()->SendNotification("Raise your profession skill to unlock this camp recipe.");
                return OnGossipHello(player, creature);
            }

            // Learn Campfire Tier (100..102)
            if (action >= 100 && action < 103)
            {
                size_t const idx = action - 100;
                auto const& cf = CampingData::kCampfires[idx];
                uint32 const cost = (idx == 0) ? 100 : (idx == 1 ? 2500 : 15000);

                if (player->GetSkillValue(SKILL_COOKING) < cf.reqCooking)
                {
                    player->GetSession()->SendNotification("Your Cooking skill is too low.");
                }
                else if (player->GetMoney() < cost)
                {
                    player->GetSession()->SendNotification("Not enough money.");
                }
                else if (!player->HasSpell(cf.spellId))
                {
                    player->ModifyMoney(-static_cast<int32>(cost));
                    player->LearnSpell(cf.spellId, false);
                    ChatHandler(player).PSendSysMessage("Learned %s!", cf.name);
                }
                return OnGossipHello(player, creature);
            }

            // Learn Profession Prop Recipe (200..229)
            if (action >= 200 && action < 230)
            {
                size_t const idx = action - 200;
                auto const& prop = CampingData::kCampProps[idx];

                if (!player->HasSkill(static_cast<uint16>(prop.skillId)) ||
                    player->GetSkillValue(static_cast<uint16>(prop.skillId)) < prop.reqSkill)
                {
                    player->GetSession()->SendNotification("Your profession skill is too low.");
                }
                else if (player->GetMoney() < prop.learnCostCopper)
                {
                    player->GetSession()->SendNotification("Not enough money.");
                }
                else if (!player->HasSpell(prop.craftSpellId))
                {
                    player->ModifyMoney(-static_cast<int32>(prop.learnCostCopper));
                    player->LearnSpell(prop.craftSpellId, false);
                    ChatHandler(player).PSendSysMessage(
                        "Learned %s! (%s)",
                        prop.name,
                        prop.inTradeSkillWindow ? "Check your profession window" : "Check your Spellbook");
                }
                return OnGossipHello(player, creature);
            }

            player->CLOSE_GOSSIP_MENU();
            return true;
        }
    };

    //=========================================================================
    // CommandScript: .camp status / .camp resetcd
    //=========================================================================
    class camping_commandscript : public CommandScript
    {
    public:
        camping_commandscript() : CommandScript("camping_commandscript") {}

        static bool HandleCampStatusCommand(ChatHandler* handler, char* /*args*/)
        {
            Player* player = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
            if (!player)
                return false;

            uint32 const cd = g_cooldownMgr.GetRemainingSec(player->GetGUIDLow());
            handler->PSendSysMessage("[Camping] Your prop cooldown: %u sec.", cd);

            GameObject* cfGo = FindNearestCampfire(player, g_cfg.campfireRadius);
            if (!cfGo)
            {
                handler->SendSysMessage("[Camping] No active campsite within 10 yards.");
                return true;
            }

            if (auto* ai = dynamic_cast<go_camping_campfire_ai*>(cfGo->AI()))
            {
                handler->PSendSysMessage(
                    "[Camping] %s | Slots: %u/%u | Remaining: %u sec",
                    ai->GetTierDef() ? ai->GetTierDef()->name : "Campfire",
                    ai->GetUsedSlots(),
                    ai->GetMaxSlots(),
                    ai->GetRemainingSeconds());
            }
            return true;
        }

        static bool HandleCampResetCdCommand(ChatHandler* handler, char* /*args*/)
        {
            Player* sessionPlayer = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
            Player* target = handler->getSelectedPlayer();
            if (!target)
                target = sessionPlayer;
            if (!target)
                return false;

            g_cooldownMgr.ResetCooldown(target->GetGUIDLow());
            handler->PSendSysMessage("[Camping] Reset camp decoration cooldown for %s.", target->GetName());
            return true;
        }

        std::vector<ChatCommand> GetCommands() const override
        {
            static ChatCommand campSubTable[] = {
                { "status",  SEC_PLAYER,    false, nullptr, "Show nearby campsite status and your prop cooldown.", nullptr, 0, "", 0, &HandleCampStatusCommand },
                { "resetcd", SEC_MODERATOR, false, nullptr, "Reset camp decoration placement cooldown.",           nullptr, 0, "", 0, &HandleCampResetCdCommand },
                { nullptr,   0,             false, nullptr, "",                                                    nullptr, 0, "", 0, nullptr }
            };

            return {
                { "camp", SEC_PLAYER, false, nullptr, "Infinite Camping commands", campSubTable }
            };
        }
    };

    //=========================================================================
    // WorldScript: Config & Cooldown DB Loader
    //=========================================================================
    class CampingWorldScript : public WorldScript
    {
    public:
        CampingWorldScript()
            : WorldScript("mod_camping_world", { WORLDHOOK_ON_AFTER_CONFIG_LOAD, WORLDHOOK_ON_STARTUP })
        {
        }

        void OnAfterConfigLoad(bool /*reload*/) override
        {
            g_cfg.Load();
        }

        void OnStartup() override
        {
            g_cfg.Load();
            if (g_cfg.enabled)
            {
                g_cooldownMgr.LoadFromDB();
                sLog.outString("[mod-camping] Infinite Camping & Profession Decorations system initialized.");
            }
        }
    };
} // namespace

void Addmod_campingScripts()
{
    new CampingWorldScript();
    new go_camping_campfire();
    new go_camping_feast_table();
    new spell_camping_campfire();
    new spell_camping_craft_prop();
    new spell_camping_place_prop();
    new npc_camping_outfitter();
    new camping_commandscript();
}
