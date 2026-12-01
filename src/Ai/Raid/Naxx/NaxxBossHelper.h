/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_NAXXBOSSHELPER_H
#define PLAYERBOTS_NAXXBOSSHELPER_H

#include "AiObject.h"
#include "EventMap.h"
#include "G3D/Vector3.h"
#include "Group.h"
#include "Log.h"
#include "MotionMaster.h"
#include "MoveSplineInitArgs.h"
#include "NamedObjectContext.h"
#include "NaxxSpellIds.h"
#include "ObjectAccessor.h"
#include "ObjectGuid.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "ScriptedCreature.h"
#include "SharedDefines.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "ThreatManager.h"
#include "Timer.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

class Aura;

const uint32 NAXX_MAP_ID = 533;

// mod-individual-progression runs its Naxxramas 40 as raid difficulty 2 (10-man heroic).
inline bool IsNaxx40(Player const* bot)
{
    return bot && bot->GetMapId() == NAXX_MAP_ID && bot->GetMap() &&
           bot->GetMap()->GetDifficulty() == RAID_DIFFICULTY_10MAN_HEROIC;
}

// The living assist tank index of the bot when it is below slots, else -1.
inline int32 GetAssistTankSlot(Player* bot, uint8 slots)
{
    for (uint8 index = 0; index < slots; ++index)
    {
        if (PlayerbotAI::IsAssistTankOfIndex(bot, index, true))
            return index;
    }
    return -1;
}

// Locust Swarm is a 3 s cast and then a 16 s self aura. Impale is a 1 s generic cast too, so only the spell counts.
inline bool IsAnubrekhanLocustSwarm(Unit* boss)
{
    if (NaxxSpellIds::HasAnyAura(boss, {NaxxSpellIds::LocustSwarm10, NaxxSpellIds::LocustSwarm25}))
        return true;

    Spell const* spell = boss ? boss->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
    return spell && NaxxSpellIds::MatchesAnySpellId(spell->m_spellInfo,
                                                    {NaxxSpellIds::LocustSwarm10, NaxxSpellIds::LocustSwarm25});
}

namespace Anubrekhan40
{
// The stock 45 yd tank ring runs into the walls and the slime pool of this room: 505 of its 1152 points
// have no floor and 161 are in slime. The 37 yd ring is dry all the way round.
static constexpr float RoomX = 3272.49f;
static constexpr float RoomY = -3476.27f;
static constexpr float RoomRadius = 50.0f;
static constexpr float TankRingRadius = 37.0f;
// The spacing that took the archive runs through every swarm without a death.
static constexpr float SafeDistance = 18.0f;
static constexpr float BacklineDistance = 22.0f;
static constexpr float MaxPathLength = 36.0f;
static constexpr float MaxHeightStep = 2.0f;

inline bool IsActive(Player const* bot, Unit const* boss)
{
    return IsNaxx40(bot) && boss && boss->IsAlive() && boss->IsInCombat();
}
}  // namespace Anubrekhan40

// The Arachnid Quarter trash of Naxx 40, between the entrance and Maexxna, and the Necropolis Acolytes that also
// stand there and in the Military Quarter.
namespace SpiderTrash40
{
static constexpr uint32 NPC_DREAD_CREEPER = 351010;
static constexpr uint32 NPC_CARRION_SPINNER = 351011;
static constexpr uint32 NPC_VENOM_STALKER = 351012;
static constexpr uint32 NPC_INFECTIOUS_SKITTERER = 351013;
static constexpr uint32 NPC_CRYPT_REAVER = 351014;
static constexpr uint32 NPC_NAXXRAMAS_CULTIST = 351016;
static constexpr uint32 NPC_NAXXRAMAS_ACOLYTE = 351017;
static constexpr uint32 NPC_NECROPOLIS_ACOLYTE = 351070;
static constexpr uint32 SPELL_SHADOW_BOLT_VOLLEY = 28448;
static constexpr uint32 SPELL_ARCANE_EXPLOSION = 28450;

static constexpr float EngageRange = 45.0f;
// A Necropolis Acolyte on the floor above or below is another pack.
static constexpr float AcolyteFloorBand = 5.0f;

inline bool IsAcolyte(uint32 entry) { return entry == NPC_NAXXRAMAS_ACOLYTE || entry == NPC_NECROPOLIS_ACOLYTE; }

// Kill order, first to last. Acolytes' volleys and explosions hit the whole pack; a Crypt Reaver nobody
// tanks runs through the healers.
enum Rank : uint8
{
    RANK_ACOLYTE,
    RANK_VENOM_STALKER,
    RANK_LOOSE_REAVER,
    RANK_SPINNER,
    RANK_TANKED_REAVER,
    RANK_DREAD_CREEPER,
    RANK_CULTIST,
    RANK_SKITTERER,
    RANK_NONE
};

// In combat in Naxx 40 with no boss engaged. The ranked units below stand only in the Arachnid Quarter, and the
// Necropolis Acolytes in the Military Quarter too, so no area check is needed.
inline bool IsFight(Player* bot)
{
    if (!IsNaxx40(bot) || !bot->IsInCombat() || !bot->GetGroup())
        return false;

    InstanceScript* instance = bot->GetInstanceScript();
    return instance && !instance->IsEncounterInProgress();
}

inline Rank RankOf(Player* bot, Unit const* unit)
{
    if (!unit)
        return RANK_NONE;

    switch (unit->GetEntry())
    {
        case NPC_NAXXRAMAS_ACOLYTE:
        case NPC_NECROPOLIS_ACOLYTE:
            return RANK_ACOLYTE;
        case NPC_VENOM_STALKER:
            return RANK_VENOM_STALKER;
        case NPC_CRYPT_REAVER:
        {
            Unit* victim = unit->GetVictim();
            Player* tank = victim ? victim->ToPlayer() : nullptr;
            bool const tanked =
                !victim || (tank && tank->GetGroup() == bot->GetGroup() && PlayerbotAI::IsTank(tank));
            return tanked ? RANK_TANKED_REAVER : RANK_LOOSE_REAVER;
        }
        case NPC_CARRION_SPINNER:
            return RANK_SPINNER;
        case NPC_DREAD_CREEPER:
            return RANK_DREAD_CREEPER;
        case NPC_NAXXRAMAS_CULTIST:
            return RANK_CULTIST;
        case NPC_INFECTIOUS_SKITTERER:
            return RANK_SKITTERER;
        default:
            return RANK_NONE;
    }
}

// The Acolyte's cast worth stopping, or null.
inline SpellInfo const* AcolyteCast(Unit const* unit)
{
    if (!unit || !IsAcolyte(unit->GetEntry()) || !unit->IsAlive())
        return nullptr;

    Spell const* spell = unit->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    SpellInfo const* info = spell ? spell->GetSpellInfo() : nullptr;
    return info && (info->Id == SPELL_ARCANE_EXPLOSION || info->Id == SPELL_SHADOW_BOLT_VOLLEY) ? info : nullptr;
}

// Whether the bot can fight this unit now: alive, in a fight, in reach and in sight, and a Necropolis Acolyte on
// the bot's own floor.
inline bool CanEngage(Player* bot, Unit* unit)
{
    if (unit->GetEntry() == NPC_NECROPOLIS_ACOLYTE &&
        std::abs(unit->GetPositionZ() - bot->GetPositionZ()) > AcolyteFloorBand)
        return false;

    return unit->IsAlive() && unit->IsInCombat() && !unit->HasUnitState(UNIT_STATE_EVADE) &&
           bot->GetExactDist(unit) <= EngageRange && bot->IsValidAttackTarget(unit) && bot->IsWithinLOSInMap(unit);
}
}  // namespace SpiderTrash40

// The Military Quarter trash of Naxx 40. Deathknight Captains whirl (28335) every few seconds, Unholy Axes whirl
// under an aura (24236) that ticks 15589, and the packs stand close enough that a pet sent at the wrong one pulls it.
namespace MilitaryTrash40
{
static constexpr uint32 NPC_DEATHKNIGHT_CAPTAIN = 351048;
static constexpr uint32 NPC_UNHOLY_AXE = 351061;
static constexpr uint32 SPELL_CAPTAIN_WHIRLWIND = 28335;
static constexpr uint32 SPELL_AXE_WHIRLWIND_AURA = 24236;
static constexpr uint32 SPELL_AXE_WHIRLWIND_DAMAGE = 15589;
static constexpr float WhirlwindSearch = 40.0f;
static constexpr float FloorBand = 5.0f;
static constexpr float RangedGap = 2.0f;  // ranged and healers keep this far outside every whirl
static constexpr float MeleeGap = 1.0f;   // melee keep this far outside a whirl they cannot share

// Includes the unmodified Death Touched Warrior and Death Lord spawns in the lower corridor.
bool IsTrash(Unit const* unit);

// A pet goes only at a mob a group member is already fighting: one fighting a pet alone is an unclaimed pack.
bool PetMayAttack(Player* owner, Unit const* target);

struct WhirlwindSource
{
    Unit const* unit;
    float radius;
    bool active;  // an Axe under its whirl aura
};

// The Captains and Axes this bot fights, within WhirlwindSearch. Empty for tanks and outside Naxx 40.
std::vector<WhirlwindSource> WhirlwindSources(PlayerbotAI* botAI, Player* bot);

// Ranged and healers keep clear of every whirl from the start; melee keep out of the overlap of two and away from
// a single Axe while its aura ticks.
bool NeedsRangedSpace(Player* bot);
float WhirlwindGap(std::vector<WhirlwindSource> const& sources, bool ranged, float x, float y, float z);
inline float WhirlwindGap(std::vector<WhirlwindSource> const& sources, bool ranged, WorldObject const* at)
{
    return WhirlwindGap(sources, ranged, at->GetPositionX(), at->GetPositionY(), at->GetPositionZ());
}
inline float MinimumGap(bool ranged) { return ranged ? RangedGap : MeleeGap; }
}  // namespace MilitaryTrash40

namespace Faerlina40
{
static constexpr float WorshipperHoldDistance = 8.0f;  // inside Widow's Embrace's 15 yd with room to spare

inline bool IsWorshipper(PlayerbotAI* botAI, Unit const* unit)
{
    return unit && botAI->EqualLowercaseName(unit->GetName(), "naxxramas worshipper");
}

inline bool IsFollower(PlayerbotAI* botAI, Unit const* unit)
{
    return unit && botAI->EqualLowercaseName(unit->GetName(), "naxxramas follower");
}

// Area damage further than this from every Worshipper leaves them alive. Covers Blizzard, Rain of Fire and
// the other ground spells around a target, and Whirlwind, Cleave and Consecration around the bot.
static constexpr float WorshipperAoeClearance = 12.0f;

// The encounter rules start with the pull. Before it the raid clears the trash around her like any other.
inline bool IsEngaged(Unit const* boss) { return boss && boss->IsInCombat(); }
}  // namespace Faerlina40

namespace Maexxna40
{
static constexpr uint32 NpcWebWrap = 351079;
static constexpr float HotRange = 40.0f;
static constexpr uint32 WebSprayIntervalMs = 40000;
static constexpr uint32 WebSprayPrepMs = 4000;
static constexpr uint32 WebSprayLateMs = 3000;  // past this the spray is taken as missed, e.g. while dead
}  // namespace Maexxna40

namespace Noth40
{
static constexpr uint32 Encounter = 3;  // BOSS_NOTH
static constexpr uint32 NpcPlaguedGuardian = 351085;
static constexpr uint32 NpcPlaguedChampion = 351086;
static constexpr uint32 NpcPlaguedWarrior = 351087;
static constexpr uint32 SpellCurseOfThePlaguebringer = 29213;
static constexpr float RoomX = 2684.8f;
static constexpr float RoomY = -3502.5f;
static constexpr float RoomRadius = 80.0f;  // Noth evades past this
static constexpr uint32 ThreatResetHoldMs = 4000;

inline bool IsActive(Player* bot)
{
    if (!IsNaxx40(bot) || bot->GetDistance2d(RoomX, RoomY) > RoomRadius)
        return false;
    InstanceScript* instance = bot->GetInstanceScript();
    return instance && instance->GetBossState(Encounter) == IN_PROGRESS;
}

inline bool IsAdd(Unit const* unit)
{
    if (!unit)
        return false;
    uint32 const entry = unit->GetEntry();
    return entry == NpcPlaguedWarrior || entry == NpcPlaguedChampion || entry == NpcPlaguedGuardian;
}

// On the balcony Noth is unselectable; the caller passes null when it cannot find him at all.
inline bool IsOnBalcony(Unit const* noth) { return !noth || noth->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE); }

inline bool IsDecurser(Player* player)
{
    uint8 const playerClass = player->getClass();
    return (playerClass == CLASS_MAGE || playerClass == CLASS_DRUID) && !PlayerbotAI::IsTank(player);
}

// Blink wipes Noth's threat list, so damage holds until a tank has him again, at most ThreatResetHoldMs.
class ThreatResetWindow
{
public:
    bool IsHolding(Unit* noth)
    {
        uint32 const now = getMSTime();
        // Not asked for a while: what was seen then says nothing about now.
        if (_lastAskedMs && getMSTimeDiff(_lastAskedMs, now) > ObservationGapMs)
            _untankedSinceMs = 0;
        _lastAskedMs = now;

        Unit* victim = IsOnBalcony(noth) ? nullptr : noth->GetVictim();
        Player* player = victim ? victim->ToPlayer() : nullptr;
        if (!victim || (player && PlayerbotAI::IsTank(player)))
        {
            _untankedSinceMs = 0;
            return false;
        }

        if (!_untankedSinceMs)
            _untankedSinceMs = now;
        return getMSTimeDiff(_untankedSinceMs, now) < ThreatResetHoldMs;
    }

private:
    static constexpr uint32 ObservationGapMs = 1000;

    uint32 _lastAskedMs = 0;
    uint32 _untankedSinceMs = 0;
};
}  // namespace Noth40

// At 40 s Heigan teleports three non-tanks (29273) to the far end of his exit tunnel. The exit door stays shut
// until he dies and the tunnel holds Eye Stalks (Mind Flay, 19 yd aggro) and Maggots, so walking back is death.
// They hold in the corridor south of the tunnel, out of every spawn's reach, until the fight is over.
namespace Heigan40
{
static constexpr uint32 Encounter = 4;  // BOSS_HEIGAN
static constexpr float TunnelMinX = 2740.0f;
static constexpr float TunnelMaxX = 2935.0f;
static constexpr float TunnelMinY = -3860.0f;  // the Plagued Ghouls before Loatheb stand at y -3878
static constexpr float TunnelMaxY = -3740.0f;  // the exit door is at y -3737
static constexpr float HoldX = 2907.6f;
static constexpr float HoldY = -3828.0f;
static constexpr float HoldZ = 275.3f;
static constexpr float HoldRadius = 20.0f;
static constexpr float FightRadius = 15.0f;  // enemies this close to the hold spot are fought

inline bool IsInTunnel(Player const* bot)
{
    float const x = bot->GetPositionX();
    float const y = bot->GetPositionY();
    return IsNaxx40(bot) && x >= TunnelMinX && x <= TunnelMaxX && y >= TunnelMinY && y <= TunnelMaxY;
}

inline bool IsTrapped(Player* bot)
{
    if (!IsInTunnel(bot) || !bot->IsAlive())
        return false;
    InstanceScript* instance = bot->GetInstanceScript();
    return instance && instance->GetBossState(Encounter) == IN_PROGRESS;
}

inline bool IsNearHold(WorldObject const* object, float radius)
{
    return object && object->GetDistance2d(HoldX, HoldY) <= radius;
}
}  // namespace Heigan40

// Hateful Strike (every 1.2 s) hits the higher-HP of the 2nd and 3rd units in melee range by threat, never the 1st,
// and adds 500 threat to the top 3. The main tank and up to three assist tanks (the soakers) hold those spots; a melee
// DPS stands in melee range only while enough tanks in melee are well above its threat.
namespace Patchwerk40
{
static constexpr uint32 Encounter = 0;  // BOSS_PATCHWERK
static constexpr uint8 SoakerSlots = 3;
static constexpr uint8 ShieldTanks = 3;  // tanks above a melee DPS that keep it out of the 2nd and 3rd spots
static constexpr float SafeThreatRatio = 0.8f;
static constexpr float StepOutMargin = 4.0f;  // past melee range, with the 2.66 yd leeway of moving units
static constexpr uint32 RefreshMs = 500;

inline bool IsActive(Player* bot)
{
    if (!IsNaxx40(bot) || !bot->IsAlive())
        return false;
    InstanceScript* instance = bot->GetInstanceScript();
    return instance && instance->GetBossState(Encounter) == IN_PROGRESS;
}

inline bool IsSoaker(Player* bot) { return GetAssistTankSlot(bot, SoakerSlots) >= 0; }

inline bool IsMeleeDps(Player* bot) { return !PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsRanged(bot); }

class ThreatGate
{
public:
    // True while the bot's threat is too close to the tanks' for it to stand in melee range.
    bool MustStayOut(Player* bot, Unit* patchwerk)
    {
        uint32 const now = getMSTime();
        if (_refreshedMs && getMSTimeDiff(_refreshedMs, now) < RefreshMs)
            return _mustStayOut;
        _refreshedMs = now;
        _mustStayOut = Compute(bot, patchwerk);
        return _mustStayOut;
    }

private:
    static bool Compute(Player* bot, Unit* patchwerk)
    {
        Group* group = bot->GetGroup();
        if (!group || !patchwerk)
            return false;

        std::array<float, ShieldTanks> top{};  // highest tank threats in melee range, descending
        uint8 tanks = 0;
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || member == bot || !member->IsAlive() || !member->IsInMap(bot) ||
                !PlayerbotAI::IsTank(member) || !patchwerk->IsWithinMeleeRange(member))
                continue;

            float threat = patchwerk->GetThreatMgr().GetThreat(member);
            for (float& slot : top)
            {
                if (threat > slot)
                    std::swap(threat, slot);
            }
            ++tanks;
        }
        // No tank in melee yet: a melee DPS would be the only target.
        if (!tanks)
            return true;

        float const shield = top[std::min<uint8>(tanks, ShieldTanks) - 1];
        return patchwerk->GetThreatMgr().GetThreat(bot) >= shield * SafeThreatRatio;
    }

    uint32 _refreshedMs = 0;
    bool _mustStayOut = true;
};
}  // namespace Patchwerk40

// Grobbulus 40 drops a Poison Cloud as a triggered cast 15 s after the pull and every 15 s, so there is no cast bar to
// wait for. Slime Spray (every 20 s) hits a 24 degree cone towards his victim up to 45 yd and spawns a Fallout Slime
// on every player it hits. Mutating Injection explodes for 20 yd when it expires or is dispelled.
namespace Grobbulus40
{
static constexpr uint32 Encounter = 1;  // BOSS_GROBBULUS
static constexpr uint32 NpcCloud = 16363;
static constexpr uint32 NpcCloud40 = 351089;
static constexpr uint32 SpellMutatingInjection = 28169;
static constexpr uint32 FirstCloudMs = 15000;
static constexpr uint32 CloudIntervalMs = 15000;
static constexpr int32 CloudWatchLeadMs = 1000;
static constexpr int32 CloudLateMs = 2500;  // rotate without a seen cloud after this
static constexpr float CloudSearchRadius = 5.0f;
static constexpr float CenterX = 3281.23f;  // the room center "grobbulus move center" gathers the ranged at
static constexpr float CenterY = -3310.38f;
static constexpr float SprayRange = 45.0f;
static constexpr float SprayDangerArc = static_cast<float>(M_PI) / 3.0f;  // 60 degrees for the 24 degree cone
static constexpr float InjectionSafeDistance = 30.0f;                     // the explosion reaches 20 yd

inline bool IsActive(Player* bot)
{
    if (!IsNaxx40(bot) || !bot->IsAlive())
        return false;
    InstanceScript* instance = bot->GetInstanceScript();
    return instance && instance->GetBossState(Encounter) == IN_PROGRESS;
}

inline bool InSprayPath(Unit* grobbulus, Position const& pos)
{
    return grobbulus->GetExactDist2d(pos) <= SprayRange + grobbulus->GetCombatReach() &&
           grobbulus->HasInArc(SprayDangerArc, &pos);
}

// Poison Clouds: where they are and how far they reach by their next tick. Watched during the fight, and after the
// kill on the room floor until the last one fades.
struct Cloud
{
    G3D::Vector3 center;
    float radius;
};

// The arena floor, where clouds still stand after the kill.
bool OnRoomFloor(Player const* bot);

// The clouds the bot must keep out of, or nullptr when none apply. Shared by the bots of an instance for 250 ms.
std::vector<Cloud> const* ObserveClouds(Player* bot);

// The cloud the point is deepest in, or nullptr.
Cloud const* DeepestCloud(G3D::Vector3 const& point, std::vector<Cloud> const& clouds);

// Whether walking the segment enters a cloud. A walk that starts inside may lead outward.
bool SegmentEntersCloud(G3D::Vector3 const& from, G3D::Vector3 const& to, std::vector<Cloud> const& clouds);

// In a cloud, or on a move that ends in or crosses one.
bool NeedsEscape(Player* bot, std::vector<Cloud> const& clouds);
}  // namespace Grobbulus40

// Razuvious hits far too hard for a player tank. Two priests each Mind Control one Understudy, and the two take turns
// with Taunt and Bone Barrier, so he always fights a controlled Understudy. Assist tanks hold the spare Understudies
// until he dies: they replace an Understudy that dies, and killing them early only adds elites in the raid.
namespace Razuvious40
{
static constexpr uint32 Encounter = 10;  // BOSS_RAZUVIOUS
static constexpr uint32 NpcUnderstudy = 16803;
static constexpr uint32 NpcUnderstudy25 = 29941;
static constexpr uint32 NpcUnderstudy40 = 351084;  // "Deathknight Understudy" in mod-individual-progression
static constexpr uint32 SpellMindControl = 605;
static constexpr uint32 SpellTaunt = 29060;
static constexpr uint32 SpellBoneBarrier = 29061;
static constexpr uint32 TauntCooldownMs = 20000;
static constexpr uint32 TauntDurationMs = 20000;
static constexpr uint32 BoneBarrierCooldownMs = 30000;
static constexpr uint8 PriestCount = 2;
static constexpr float MindControlRange = 18.0f;  // the spell reaches 20 yd
static constexpr float ManaBurnRadius = 30.0f;    // 26046, every 25 s, 4050-4950 mana

inline bool IsActive(Player* bot)
{
    if (!IsNaxx40(bot) || !bot->IsAlive())
        return false;
    InstanceScript* instance = bot->GetInstanceScript();
    return instance && instance->GetBossState(Encounter) == IN_PROGRESS;
}

inline bool IsUnderstudy(Unit const* unit)
{
    if (!unit || !unit->IsAlive())
        return false;
    uint32 const entry = unit->GetEntry();
    return entry == NpcUnderstudy || entry == NpcUnderstudy25 || entry == NpcUnderstudy40;
}

inline bool IsMindControlled(Unit const* unit) { return IsUnderstudy(unit) && unit->GetCharmerGUID().IsPlayer(); }

// A controlled Understudy or a tank has him, so he is not killing a healer or a DPS.
inline bool IsHeld(Unit* razuvious)
{
    Unit* victim = razuvious ? razuvious->GetVictim() : nullptr;
    if (!victim)
        return false;
    if (IsUnderstudy(victim))
        return IsMindControlled(victim);
    Player* player = victim->ToPlayer();
    return player && PlayerbotAI::IsTank(player);
}

// The burn reaches past 30 yd by both bounding radii; 2 yd more for his movement.
inline float ManaBurnSafeDistance(Unit* razuvious) { return ManaBurnRadius + razuvious->GetCombatReach() + 2.0f; }

inline bool CanTauntNow(Unit* understudy, Unit* razuvious)
{
    return IsMindControlled(understudy) && !understudy->HasSpellCooldown(SpellTaunt) &&
           understudy->IsWithinMeleeRange(razuvious);
}

// The bot priests that control the Understudies: non-healers first, then the last healers in group order.
class MindControlRoster
{
public:
    std::vector<ObjectGuid> const& Get(Player* bot)
    {
        uint32 const now = getMSTime();
        if (_refreshedMs && getMSTimeDiff(_refreshedMs, now) < RefreshMs)
            return _priests;
        _refreshedMs = now;
        _priests.clear();

        Group* group = bot->GetGroup();
        if (!group)
            return _priests;

        std::vector<ObjectGuid> healers;
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || member->getClass() != CLASS_PRIEST || !member->IsAlive() || !member->IsInMap(bot) ||
                !GET_PLAYERBOT_AI(member) || !member->HasSpell(SpellMindControl))
                continue;

            if (PlayerbotAI::IsHeal(member))
                healers.push_back(member->GetGUID());
            else if (_priests.size() < PriestCount)
                _priests.push_back(member->GetGUID());
        }
        for (auto healer = healers.rbegin(); healer != healers.rend() && _priests.size() < PriestCount; ++healer)
            _priests.push_back(*healer);
        return _priests;
    }

    bool IsPriest(Player* bot)
    {
        if (bot->getClass() != CLASS_PRIEST)
            return false;
        std::vector<ObjectGuid> const& priests = Get(bot);
        return std::find(priests.begin(), priests.end(), bot->GetGUID()) != priests.end();
    }

    // The Understudies the roster priests control right now.
    std::vector<Unit*> Controlled(Player* bot)
    {
        std::vector<Unit*> understudies;
        for (ObjectGuid const guid : Get(bot))
        {
            Player* priest = ObjectAccessor::GetPlayer(*bot, guid);
            Unit* charm = priest ? priest->GetCharm() : nullptr;
            if (IsMindControlled(charm))
                understudies.push_back(charm);
        }
        return understudies;
    }

    bool AnyCanTaunt(Player* bot, Unit* razuvious)
    {
        for (Unit* understudy : Controlled(bot))
        {
            if (CanTauntNow(understudy, razuvious))
                return true;
        }
        return false;
    }

private:
    static constexpr uint32 RefreshMs = 1000;

    uint32 _refreshedMs = 0;
    std::vector<ObjectGuid> _priests;
};
}  // namespace Razuvious40

namespace Kelthuzad40
{
static constexpr uint32 Encounter = 14;          // BOSS_KELTHUZAD
static constexpr uint32 NpcGuardian40 = 351076;  // "Guardian of Icecrown" in mod-individual-progression
static constexpr uint8 PriestCount = 3;
static constexpr float ShackleRange = 28.0f;     // the spell reaches 30 yd
static constexpr int32 ShackleRefreshMs = 6000;  // recast with the 1.5 s cast and a missed cast to spare
static constexpr std::array<uint32, 3> SpellShackle = {9484, 9485, 10955};

inline bool IsActive(Player* bot)
{
    if (!IsNaxx40(bot) || !bot->IsAlive())
        return false;
    InstanceScript* instance = bot->GetInstanceScript();
    return instance && instance->GetBossState(Encounter) == IN_PROGRESS;
}

inline bool IsGuardian(Unit const* unit) { return unit && unit->IsAlive() && unit->GetEntry() == NpcGuardian40; }

// Any rank, from any caster; null when not shackled.
inline Aura* GetShackle(Unit* unit, ObjectGuid caster = ObjectGuid::Empty)
{
    for (uint32 const spell : SpellShackle)
    {
        if (Aura* aura = unit->GetAura(spell, caster))
            return aura;
    }
    return nullptr;
}

// Damage breaks Shackle Undead, so nobody attacks a shackled Guardian.
inline bool IsShackledGuardian(Unit* unit) { return IsGuardian(unit) && GetShackle(unit); }

inline bool KnowsShackle(Player* player)
{
    for (uint32 const spell : SpellShackle)
    {
        if (player->HasSpell(spell))
            return true;
    }
    return false;
}

// The bot priests that keep the Guardians shackled: non-healers first, then the last healers in group order.
// Each takes the Guardian of its slot in spawn (GUID) order; Guardians past the roster go to the assist tanks.
class ShackleRoster
{
public:
    std::vector<ObjectGuid> const& Get(Player* bot)
    {
        uint32 const now = getMSTime();
        if (_refreshedMs && getMSTimeDiff(_refreshedMs, now) < RefreshMs)
            return _priests;
        _refreshedMs = now;
        _priests.clear();

        Group* group = bot->GetGroup();
        if (!group)
            return _priests;

        std::vector<ObjectGuid> healers;
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || member->getClass() != CLASS_PRIEST || !member->IsAlive() || !member->IsInMap(bot) ||
                !GET_PLAYERBOT_AI(member) || !KnowsShackle(member))
                continue;

            if (PlayerbotAI::IsHeal(member))
                healers.push_back(member->GetGUID());
            else if (_priests.size() < PriestCount)
                _priests.push_back(member->GetGUID());
        }
        for (auto healer = healers.rbegin(); healer != healers.rend() && _priests.size() < PriestCount; ++healer)
            _priests.push_back(*healer);
        return _priests;
    }

    // The roster slot of the bot, or -1 when it is not on the roster.
    int32 Slot(Player* bot)
    {
        if (bot->getClass() != CLASS_PRIEST)
            return -1;
        std::vector<ObjectGuid> const& priests = Get(bot);
        auto const self = std::find(priests.begin(), priests.end(), bot->GetGUID());
        return self == priests.end() ? -1 : static_cast<int32>(self - priests.begin());
    }

private:
    static constexpr uint32 RefreshMs = 1000;

    uint32 _refreshedMs = 0;
    std::vector<ObjectGuid> _priests;
};

static constexpr uint32 NpcSoulWeaver40 = 351075;
static constexpr uint32 SpellFrostBlast = 27808;

// A Shadow Fissure summoned by the boss within its 5.5 yd warning range, read directly: it erupts after 2 s.
Creature* NearestFissure(Player* bot, Unit* boss);
// A dry path from the bot to `end` inside the 44 yd arena, no longer than `lengthLimit`. With a fissure, no point
// gets closer to it than the bot already is. Empty when there is none.
Movement::PointsArray CheckedEscape(Player* bot, Position const& end, Position const& center, float lengthLimit,
                                    Unit const* fissure);
// The nearest member frozen by Frost Blast while carrying Detonate Mana within 12.5 yd; it cannot walk away.
Player* FrozenManaCarrier(Player* bot, Unit* boss, int32& remainingMs);
// The healer's most urgent Frost Blast target under 65% HP, in reach; the boss's own target counts 15% lower.
Player* UrgentFrostBlastTarget(Player* bot, Unit* boss);
// The ranged dps target in phase two: a Soul Weaver already on its victim first, then the most wounded one.
Unit* EngagedSoulWeaver(Player* bot, Unit* boss);
}  // namespace Kelthuzad40

template <class BossAiType>
class GenericBossHelper : public AiObject
{
public:
    GenericBossHelper(PlayerbotAI* botAI, std::string name) : AiObject(botAI), _name(name) {}
    virtual bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            _unit = nullptr;

        if (_unit && (!_unit->IsInWorld() || !_unit->IsAlive()))
            _unit = nullptr;

        if (!_unit)
        {
            _unit = AI_VALUE2(Unit*, "find target", _name);
            if (!_unit)
                return false;

            _target = _unit->ToCreature();
            if (!_target)
                return false;

            _ai = dynamic_cast<BossAiType*>(_target->GetAI());
            if (!_ai)
                return false;

            _event_map = &_ai->events;
            if (!_event_map)
                return false;
        }
        if (!_event_map)
            return false;

        _timer = getMSTime();
        return true;
    }
    virtual void Reset()
    {
        _unit = nullptr;
        _target = nullptr;
        _ai = nullptr;
        _event_map = nullptr;
        _timer = 0;
    }

protected:
    std::string _name;
    Unit* _unit = nullptr;
    Creature* _target = nullptr;
    BossAiType* _ai = nullptr;
    EventMap* _event_map = nullptr;
    uint32 _timer = 0;
};

// Heigan the Unclean ("safety dance").
//
// Everything here is derived from observable state only; the core boss script (boss_heigan.cpp) is not touched.
// The fight is fully periodic:
//   * slow dance (starts on pull, 90s): eruptions at 15s then every 10s (8 eruptions);
//   * fast dance (45s): Heigan teleports onto his platform and channels Plague Cloud (29350, 45s aura, 1s after
//     the teleport), eruptions at 7s then every 4s (10 eruptions); then back to the slow dance.
// The eruption itself is cast by the floor gameobjects (never by the boss), so it cannot be seen as a boss cast;
// instead the safe spot is computed from the phase clock. In each phase the safe section walks
// waypoint 0 -> 1 -> 2 -> 3 -> 2 -> 1 -> 0 -> ... (the core's sections 3,2,1,0,1,2,3,...).
// The phase clock is exact during the fast dance (Plague Cloud remaining duration) and derived from that for the
// following slow dances; only the very first slow dance is anchored on the moment the raid saw the pull.
// The clock is shared between all bots fighting the same Heigan so a bot that died and got resurrected mid-fight
// (or joined late) picks the schedule up again.
class HeiganBossHelper : public AiObject
{
public:
    static constexpr uint32 WaypointCount = 4;
    // Section centres, index 0 is the section that is safe at the first eruption of every phase.
    static constexpr std::array<float, WaypointCount> WaypointX = {2794.88f, 2775.49f, 2762.30f, 2755.99f};
    static constexpr std::array<float, WaypointCount> WaypointY = {-3668.12f, -3674.43f, -3684.59f, -3703.96f};
    // Heigan's platform: ranged/healers stand here during the slow dance, nobody may be near it during the fast one.
    static constexpr float PlatformX = 2794.26f;
    static constexpr float PlatformY = -3706.67f;
    static constexpr float PlatformZ = 276.54f;
    static constexpr float PlatformRadius = 10.0f;

    static constexpr uint32 SlowFirstEruptionMs = 15000;
    static constexpr uint32 SlowEruptionIntervalMs = 10000;
    static constexpr uint32 SlowEruptionCount = 8;
    static constexpr uint32 SlowPhaseDurationMs = 90000;
    static constexpr uint32 FastFirstEruptionMs = 7000;
    static constexpr uint32 FastEruptionIntervalMs = 4000;
    static constexpr uint32 FastEruptionCount = 10;
    static constexpr uint32 FastPhaseDurationMs = 45000;
    static constexpr uint32 PlagueCloudDelayMs = 1000;    // Plague Cloud is cast 1s after the teleport
    // Do not leave the current safe spot until this long after the computed eruption time (scheduler jitter).
    static constexpr uint32 EruptionSafetyMarginMs = 300;
    static constexpr float SafeSpotTolerance = 4.0f;

    struct FightState
    {
        bool fastPhase = false;
        uint32 phaseStartMs = 0;
        bool exact = false;   // phaseStartMs derived from the Plague Cloud aura (directly or via the phase length)
        uint32 lastSeenMs = 0;
    };

    explicit HeiganBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}

    // Finds Heigan and refreshes the shared fight clock. False when the bot is not fighting Heigan.
    bool UpdateBossAI();
    Unit* GetBoss() const { return _unit; }
    bool IsFastPhase() const { return _fastPhase; }
    uint32 GetPhaseElapsedMs() const { return _phaseElapsedMs; }
    // Number of eruptions of the current phase that already happened (safety margin applied).
    uint32 GetEruptionIndex() const;
    // Waypoint (0..3) the bot has to stand at right now.
    uint32 GetSafeWaypoint() const;
    uint32 GetMsUntilNextEruption() const;
    bool IsAtWaypoint(uint32 index, float tolerance = SafeSpotTolerance) const;
    // Ranged bots wait on the platform during the slow dance until its last eruption is over, then head to the
    // first fast-dance spot.
    bool ShouldRangedHoldPlatform() const { return !_fastPhase && GetEruptionIndex() < SlowEruptionCount; }
    // Melee always dance, ranged only during the fast dance. A main tank without aggro is free to go get it.
    bool ShouldDance();
    // Safe to stand still (e.g. cast) for the given time without missing the next move.
    bool CanStandStillFor(uint32 ms);

private:
    void Reset()
    {
        _unit = nullptr;
        _fastPhase = false;
        _phaseElapsedMs = 0;
    }

    // Decide from the boss state whether the fast dance is on right now.
    bool DetectFastPhase(FightState const& state, bool plagueCloudUp, bool idleOnPlatform, bool firstObservation,
                         uint32 elapsed) const;
    // Move the shared clock to the phase we just observed.
    static void UpdateFightState(FightState& state, bool fast, Aura const* plagueCloud, bool firstObservation,
                                 uint32 now);

    Unit* _unit = nullptr;
    bool _fastPhase = false;
    uint32 _phaseElapsedMs = 0;
};

class KelthuzadBossHelper : public AiObject
{
public:
    KelthuzadBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}
    const std::pair<float, float> center = {3716.19f, -5106.58f};
    const std::pair<float, float> tank_pos = {3709.19f, -5104.86f};
    const std::pair<float, float> assist_tank_pos = {3746.05f, -5112.74f};
    // Naxx 40 seeds every alcove with a pack (8 soldiers, 3 abominations, a weaver) that aggroes on sight; its
    // nearest members wander ~48yd from the center, so phase one is fought inside this radius.
    static constexpr float Naxx40HoldRadius = 24.0f;
    bool IsInsideNaxx40Hold(Unit const* unit) const
    {
        return unit->GetDistance2d(center.first, center.second) <= Naxx40HoldRadius;
    }
    bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            Reset();

        if (_unit && (!_unit->IsInWorld() || !_unit->IsAlive()))
            Reset();

        if (!_unit)
            _unit = AI_VALUE2(Unit*, "find target", "kel'thuzad");

        return _unit != nullptr;
    }
    Unit* GetBoss() const { return _unit; }
    bool IsPhaseOne() { return _unit && _unit->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE); }
    bool IsPhaseTwo() { return _unit && !_unit->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE); }
    Unit* GetAnyShadowFissure()
    {
        Unit* shadow_fissure = nullptr;
        GuidVector units = *context->GetValue<GuidVector>("nearest triggers");
        for (auto i = units.begin(); i != units.end(); i++)
        {
            Unit* unit = botAI->GetUnit(*i);
            if (!unit)
                continue;
            if (botAI->EqualLowercaseName(unit->GetName(), "shadow fissure"))
                shadow_fissure = unit;
        }
        return shadow_fissure;
    }

private:
    void Reset() { _unit = nullptr; }

    Unit* _unit = nullptr;
};

class RazuviousBossHelper : public AiObject
{
public:
    RazuviousBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}
    bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            Reset();

        if (_unit && (!_unit->IsInWorld() || !_unit->IsAlive()))
            Reset();

        if (!_unit)
            _unit = AI_VALUE2(Unit*, "find target", "instructor razuvious");

        return _unit != nullptr;
    }

private:
    void Reset() { _unit = nullptr; }

    Unit* _unit = nullptr;
};

// Naxx 40 Sapphiron. Blizzard hits for 3-4k, so its creature and the Chill patches each pulse leaves are avoided
// before the Chill aura lands. In the air the raid spreads, then shelters once the whole Icebolt volley is down,
// one seat per bot behind every block, and holds cover until landing. One observation per instance, 200 ms old at
// most, shared by the raid.
namespace Sapphiron40
{
struct Zone
{
    Position center;
    float radius;
};

struct Observation
{
    uint32 instanceId = 0;
    ObjectGuid bossGuid;
    uint32 sampledAt = 0;
    uint32 liftedAt = 0;
    uint32 finalBlockAt = 0;
    bool sheltering = false;
    std::vector<ObjectGuid> blocks;  // the frozen members, kept until landing even if they die
    std::vector<Zone> blizzards;
};

Observation const& Observe(Creature& boss);
bool NearBlizzard(Position const& pos, Observation const& state);
// Out of the Blizzard or the Chill patch the bot stands in, on a dry path; false when not in one or no way out.
bool EscapeBlizzard(Player* bot, Creature const& boss, Observation const& state, Position& dest);
// A block stands between Sapphiron and the bot.
bool HasCover(Player const* bot, Creature const& boss, Observation const& state);
bool FindShelter(Player* bot, Creature const& boss, Observation const& state, uint32 slot, Position& dest);
// Before the volley: three rings around the boss's home, 40 seats.
Position SpreadPosition(Creature const& boss, uint32 slot);
// Ranged and healers on the flank, 94-116 degrees from the boss's facing, clear of Cleave and Tail Sweep.
bool InGroundFlank(Creature const& boss, Position const& pos);
bool FindRangedFlank(Player* bot, Creature const& boss, Observation const& state, uint32 slot, Position& dest);
}  // namespace Sapphiron40

class SapphironBossHelper : public AiObject
{
public:
    const std::pair<float, float> mainTankPos = {3512.07f, -5274.06f};
    const std::pair<float, float> center = {3517.31f, -5253.74f};
    const float GENERIC_HEIGHT = 137.29f;
    SapphironBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}
    bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            Reset();

        if (_unit && (!_unit->IsInWorld() || !_unit->IsAlive()))
            Reset();

        if (!_unit)
        {
            _unit = AI_VALUE2(Unit*, "find target", "sapphiron");
            if (!_unit)
                return false;
        }
        bool now_flying = _unit->IsFlying();
        if (_was_flying && !now_flying)
            _last_land_ms = getMSTime();

        _was_flying = now_flying;
        return true;
    }
    Unit* GetBoss() const { return _unit; }
    bool IsPhaseGround() { return _unit && !_unit->IsFlying(); }
    bool IsPhaseFlight() { return _unit && _unit->IsFlying(); }
    bool JustLanded()
    {
        if (!_last_land_ms)
            return false;

        return getMSTime() - _last_land_ms <= POSITION_TIME_AFTER_LANDED;
    }
    // In the air with at least one ice block standing: Frost Breath is coming.
    bool InIceboltWindow();
    // The spot behind the nearest ice block, seen from Sapphiron.
    bool FindHideSpot(Position& dest);
    bool IsFrozen() const { return NaxxSpellIds::HasAnyAura(bot, {NaxxSpellIds::Icebolt10, NaxxSpellIds::Icebolt25}); }
    // A melee spot on Sapphiron's flank, out of Cleave and Tail Sweep; false when already on one.
    bool FindFlankSpot(Position& dest);
    bool FindPosToAvoidChill(std::vector<float>& dest)
    {
        Aura* aura = NaxxSpellIds::GetAnyAura(bot, {NaxxSpellIds::Chill10, NaxxSpellIds::Chill25});
        if (!aura)
        {
            // Fallback to name for custom spell data.
            aura = botAI->GetAura("chill", bot);
        }
        if (!aura)
            return false;

        DynamicObject* dyn_obj = aura->GetDynobjOwner();
        if (!dyn_obj)
            return false;

        Unit* currentTarget = AI_VALUE(Unit*, "current target");
        float angle = 0;
        uint32 index = botAI->GetGroupSlotIndex(bot);
        if (currentTarget)
        {
            if (PlayerbotAI::IsRanged(bot))
            {
                if (bot->GetExactDist2d(currentTarget) <= 45.0f)
                    angle = bot->GetAngle(dyn_obj) - M_PI + (rand_norm() - 0.5) * M_PI / 2;
                else
                {
                    if (index % 2 == 0)
                        angle = bot->GetAngle(currentTarget) + M_PI / 2;
                    else
                        angle = bot->GetAngle(currentTarget) - M_PI / 2;
                }
            }
            else
            {
                if (index % 3 == 0)
                    angle = bot->GetAngle(currentTarget);
                else if (index % 3 == 1)
                    angle = bot->GetAngle(currentTarget) + M_PI / 2;
                else
                    angle = bot->GetAngle(currentTarget) - M_PI / 2;
            }
        }
        else
            angle = bot->GetAngle(dyn_obj) - M_PI + (rand_norm() - 0.5) * M_PI / 2;

        dest = {bot->GetPositionX() + cos(angle) * 5.0f, bot->GetPositionY() + sin(angle) * 5.0f, bot->GetPositionZ()};
        return true;
    }

private:
    void Reset()
    {
        _unit = nullptr;
        _was_flying = false;
        _last_land_ms = 0;
        _iceBlocks.clear();
        _iceBlocksCheckMs = 0;
    }
    void RefreshIceBlocks();

    static constexpr uint32 ICE_BLOCK_CHECK_INTERVAL_MS = 250;
    std::vector<Position> _iceBlocks;
    uint32 _iceBlocksCheckMs = 0;
    const uint32 POSITION_TIME_AFTER_LANDED = 5000;
    Unit* _unit = nullptr;
    bool _was_flying = false;
    uint32 _last_land_ms = 0;
};

class GluthBossHelper : public AiObject
{
public:
    const std::pair<float, float> mainTankPos25 = {3331.48f, -3109.06f};
    const std::pair<float, float> mainTankPos10 = {3278.29f, -3162.06f};
    const std::pair<float, float> beforeDecimatePos = {3267.34f, -3175.68f};
    const std::pair<float, float> leftSlowDownPos = {3290.68f, -3141.65f};
    const std::pair<float, float> rightSlowDownPos = {3300.78f, -3151.98f};
    const std::pair<float, float> rangedPos = {3301.45f, -3139.29f};
    const std::pair<float, float> healPos = {3303.09f, -3135.24f};

    const float decimatedZombiePct = 10.0f;
    GluthBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}
    // 25-man layout: the tank far from all three zombie spawns, hunters trapping the lanes. Naxx 40 needs it
    // too: its Gluth eats any chow within 10yd every 3s, and the 10-man tank spot is 14yd from a spawn.
    bool UseLargeLayout() const { return bot->GetRaidDifficulty() == RAID_DIFFICULTY_25MAN_NORMAL || IsNaxx40(bot); }
    bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            Reset();

        if (_unit && (!_unit->IsInWorld() || !_unit->IsAlive()))
            Reset();

        if (!_unit)
        {
            _unit = AI_VALUE2(Unit*, "find target", "gluth");
            if (!_unit)
                return false;
        }
        if (_unit->IsInCombat())
        {
            if (_combat_start_ms == 0)
                _combat_start_ms = getMSTime();
        }
        else
            _combat_start_ms = 0;

        return true;
    }
    bool BeforeDecimate()
    {
        if (!_unit || !_unit->HasUnitState(UNIT_STATE_CASTING))
            return false;

        Spell* spell = _unit->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (!spell)
            spell = _unit->GetCurrentSpell(CURRENT_CHANNELED_SPELL);

        if (!spell)
            return false;

        SpellInfo const* info = spell->GetSpellInfo();
        if (!info)
            return false;

        if (NaxxSpellIds::MatchesAnySpellId(
                info, {NaxxSpellIds::Decimate10, NaxxSpellIds::Decimate25, NaxxSpellIds::Decimate25Alt}))
            return true;

        // Fallback to name for custom spell data.
        return info->SpellName[LOCALE_enUS] && botAI->EqualLowercaseName(info->SpellName[LOCALE_enUS], "decimate");
    }
    bool JustStartCombat() const { return _combat_start_ms != 0 && getMSTime() - _combat_start_ms < 10000; }
    bool IsZombieChow(Unit* unit) const { return unit && botAI->EqualLowercaseName(unit->GetName(), "zombie chow"); }

private:
    void Reset()
    {
        _unit = nullptr;
        _combat_start_ms = 0;
    }

    Unit* _unit = nullptr;
    uint32 _combat_start_ms = 0;
};

// Gluth 40 gains Frenzy (28371, an Enrage effect: +99% attack speed, +49% damage, 8 s) every 10 s and roars every 20 s
// (29685, a 5 s fear within 20 yd). Hunters off the chow lanes Tranquilizing Shot him whatever they are shooting; the
// lane hunters only when nobody did within LaneHunterGraceMs. One priest at a time Fear Wards his tanks.
namespace Gluth40
{
static constexpr uint32 SpellFrenzy = 28371;
static constexpr uint32 SpellTranquilizingShot = 19801;
static constexpr uint32 SpellFearWard = 6346;
// Mortal Wound stacks at which the off tank takes him (the 10/25 tactic waits for 5).
static constexpr uint8 SwapStacks = 4;
// Decimated chow this close are slowed or stunned by the bot's own area spell; Shadowfury reaches further.
static constexpr float ChowControlRange = 10.0f;
static constexpr float ShadowfuryRange = 30.0f;
static constexpr int32 LaneHunterGraceMs = 1500;
static constexpr float TranquilizingShotReach = 30.0f;  // the shot reaches 35 yd
static constexpr float FearWardReach = 26.0f;           // the ward reaches 30 yd
static constexpr uint32 RosterRefreshMs = 1000;

// The hunters at the chow lanes: the first two in group order, as "gluth position" places them.
inline bool IsLaneHunter(PlayerbotAI* botAI, Player* bot)
{
    int32 const index = botAI->GetClassIndex(bot, CLASS_HUNTER);
    return index == 0 || index == 1;
}

// How long Frenzy has been on Gluth, or -1 without it.
inline int32 FrenzyAgeMs(Unit* gluth)
{
    Aura const* frenzy = gluth ? gluth->GetAura(SpellFrenzy) : nullptr;
    return frenzy ? frenzy->GetMaxDuration() - frenzy->GetDuration() : -1;
}

class FearWardRoster
{
public:
    // The tank the bot should ward now, or nullptr when it is not the bot's turn.
    Player* TankToWard(Player* bot, Unit* gluth)
    {
        uint32 const now = getMSTime();
        if (!_refreshedMs || getMSTimeDiff(_refreshedMs, now) >= RosterRefreshMs)
        {
            _refreshedMs = now;
            Refresh(bot);
        }
        if (_warder != bot->GetGUID() || !gluth)
            return nullptr;

        // The one he is hitting first, then the other.
        Unit* victim = gluth->GetVictim();
        Player* first = victim ? victim->ToPlayer() : nullptr;
        for (Player* tank : {first, ObjectAccessor::FindPlayer(_mainTank), ObjectAccessor::FindPlayer(_assistTank)})
        {
            if (tank && tank->IsAlive() && tank->IsInMap(bot) && PlayerbotAI::IsTank(tank) &&
                !tank->HasAura(SpellFearWard))
                return tank;
        }
        return nullptr;
    }

private:
    void Refresh(Player* bot)
    {
        _warder.Clear();
        _mainTank.Clear();
        _assistTank.Clear();
        Group* group = bot->GetGroup();
        if (!group)
            return;

        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || !member->IsAlive() || !member->IsInMap(bot))
                continue;

            if (PlayerbotAI::IsMainTank(member))
                _mainTank = member->GetGUID();
            else if (PlayerbotAI::IsAssistTankOfIndex(member, 0))
                _assistTank = member->GetGUID();
            else if (_warder.IsEmpty() && member->getClass() == CLASS_PRIEST && GET_PLAYERBOT_AI(member) &&
                     member->HasSpell(SpellFearWard) && !member->HasSpellCooldown(SpellFearWard))
                _warder = member->GetGUID();
        }
    }

    uint32 _refreshedMs = 0;
    ObjectGuid _warder;
    ObjectGuid _mainTank;
    ObjectGuid _assistTank;
};
}  // namespace Gluth40

class LoathebBossHelper : public AiObject
{
public:
    const std::pair<float, float> mainTankPos = {2877.57f, -3967.00f};
    const std::pair<float, float> rangePos = {2896.96f, -3980.61f};
    static constexpr float DoomEmergencyHealthPct = 40.0f;
    static constexpr float LowHealthPct = 50.0f;
    static constexpr float HealerDpsMinManaPct = 40.0f;
    static constexpr float SporeBossRange = 12.0f;
    static constexpr int32 BloomRefreshMs = 10000;
    LoathebBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}
    bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            Reset();

        if (_unit && (!_unit->IsInWorld() || !_unit->IsAlive()))
            Reset();

        if (!_unit)
            _unit = AI_VALUE2(Unit*, "find target", "loatheb");

        return _unit != nullptr;
    }
    Unit* GetBoss() const { return _unit; }
    static bool HasCorruptedMind(Unit* unit)
    {
        return NaxxSpellIds::HasAnyAura(unit,
                                        {NaxxSpellIds::CorruptedMindPriestDruid40, NaxxSpellIds::CorruptedMindPaladin40,
                                         NaxxSpellIds::CorruptedMindShaman40, NaxxSpellIds::CorruptedMindPriest40});
    }
    static bool HasHealLockout(Unit* unit)
    {
        return NaxxSpellIds::HasAnyAura(
            unit, {NaxxSpellIds::CorruptedMindLockPriestDruid40, NaxxSpellIds::CorruptedMindLockPaladin40,
                   NaxxSpellIds::CorruptedMindLockShaman40, NaxxSpellIds::CorruptedMindLockPriest40});
    }
    // The heal that starts the lockout should be the largest the class has.
    static bool IsBigHeal(std::string const& spell)
    {
        return spell == "greater heal" || spell == "prayer of healing" || spell == "healing touch" ||
               spell == "holy light" || spell == "chain heal" || spell == "healing wave";
    }

private:
    void Reset() { _unit = nullptr; }

    Unit* _unit = nullptr;
};

class FourHorsemenBossHelper : public AiObject
{
public:
    const float posZ = 241.27f;
    const std::pair<float, float> attractPos[2] = {{2502.03f, -2910.90f},
                                                   {2484.61f, -2947.07f}};  // left (sir zeliek), right (lady blaumeux)
    FourHorsemenBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}
    bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            Reset();

        else if (_combat_start_ms == 0)
            _combat_start_ms = getMSTime();

        if (_sir && (!_sir->IsInWorld() || !_sir->IsAlive()))
            Reset();

        if (!_sir)
        {
            _sir = AI_VALUE2(Unit*, "find target", "sir zeliek");
            if (!_sir)
                return false;
        }
        _lady = AI_VALUE2(Unit*, "find target", "lady blaumeux");
        return true;
    }
    void Reset()
    {
        _sir = nullptr;
        _lady = nullptr;
        _combat_start_ms = 0;
        posToGo = 0;
    }
    bool IsAttracter(Player* bot)
    {
        Difficulty diff = bot->GetRaidDifficulty();
        if (diff == RAID_DIFFICULTY_25MAN_NORMAL)
        {
            return PlayerbotAI::IsAssistRangedDpsOfIndex(bot, 0) || PlayerbotAI::IsAssistHealOfIndex(bot, 0) ||
                   PlayerbotAI::IsAssistHealOfIndex(bot, 1) || PlayerbotAI::IsAssistHealOfIndex(bot, 2);
        }
        return PlayerbotAI::IsAssistRangedDpsOfIndex(bot, 0) || PlayerbotAI::IsAssistHealOfIndex(bot, 0);
    }
    void CalculatePosToGo(Player* bot)
    {
        bool raid25 = bot->GetRaidDifficulty() == RAID_DIFFICULTY_25MAN_NORMAL;
        Unit* lady = _lady;
        if (!lady)
            posToGo = 0;
        else
        {
            uint32 elapsed_ms = _combat_start_ms ? getMSTime() - _combat_start_ms : 0;
            // Interval: 24s - 15s - 15s - ...
            posToGo = !(elapsed_ms <= 9000 || ((elapsed_ms - 9000) / 67500) % 2 == 0);
            if (PlayerbotAI::IsAssistRangedDpsOfIndex(bot, 0) || (raid25 && PlayerbotAI::IsAssistHealOfIndex(bot, 1)))
                posToGo = 1 - posToGo;
        }
    }
    std::pair<float, float> CurrentAttractPos()
    {
        bool raid25 = bot->GetRaidDifficulty() == RAID_DIFFICULTY_25MAN_NORMAL;
        float posX = attractPos[posToGo].first, posY = attractPos[posToGo].second;
        if (posToGo == 1)
        {
            float offset_x = 0.0f;
            float offset_y = 0.0f;
            float bias = 4.5f;
            if (raid25)
            {
                offset_x = -bias;
                offset_y = bias;
            }
            posX += offset_x;
            posY += offset_y;
        }
        return {posX, posY};
    }
    Unit* CurrentAttackTarget()
    {
        if (posToGo == 0)
            return _sir;

        return _lady;
    }

protected:
    Unit* _sir = nullptr;
    Unit* _lady = nullptr;
    uint32 _combat_start_ms = 0;
    int posToGo = 0;
};
class ThaddiusBossHelper : public AiObject
{
public:
    const std::pair<float, float> tankPosFeugen = {3522.94f, -3002.60f};
    const std::pair<float, float> tankPosStalagg = {3436.14f, -2919.98f};
    const std::pair<float, float> rangedPosFeugen = {3500.45f, -2997.92f};
    const std::pair<float, float> rangedPosStalagg = {3441.01f, -2942.04f};
    const float tankPosZ = 312.61f;
    ThaddiusBossHelper(PlayerbotAI* botAI) : AiObject(botAI) {}
    bool UpdateBossAI()
    {
        if (!bot->IsInCombat())
            Reset();

        if (_unit && (!_unit->IsInWorld() || !_unit->IsAlive()))
            Reset();

        if (!_unit)
        {
            _unit = AI_VALUE2(Unit*, "find target", "thaddius");
            if (!_unit)
                return false;
        }
        feugen = AI_VALUE2(Unit*, "find target", "feugen");
        stalagg = AI_VALUE2(Unit*, "find target", "stalagg");
        return true;
    }
    // Stalagg and Feugen only feign death: they stay alive at 1 HP, flagged NOT_SELECTABLE, until
    // Thaddius' tesla overload finishes them off or ACTION_RESTORE revives them. Testing IsAlive()
    // alone would latch the pet phase on forever.
    static bool IsPetActive(Unit* pet) { return pet && pet->IsAlive() && !pet->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE); }
    bool IsPhasePet() { return IsPetActive(feugen) || IsPetActive(stalagg); }
    bool IsPhaseTransition()
    {
        if (IsPhasePet())
            return false;

        return _unit && _unit->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
    }
    bool IsPhaseThaddius() { return !IsPhasePet() && !IsPhaseTransition(); }
    Unit* GetNearestPet()
    {
        Unit* unit = nullptr;
        if (IsPetActive(feugen))
            unit = feugen;

        if (IsPetActive(stalagg) &&
            (!IsPetActive(feugen) || bot->GetDistance(stalagg) < bot->GetDistance(feugen)))
            unit = stalagg;

        return unit;
    }
    std::pair<float, float> PetPhaseGetPosForTank()
    {
        if (GetNearestPet() == feugen)
            return tankPosFeugen;

        return tankPosStalagg;
    }
    std::pair<float, float> PetPhaseGetPosForRanged()
    {
        if (GetNearestPet() == feugen)
            return rangedPosFeugen;

        return rangedPosStalagg;
    }
    // Where "thaddius move polarity" sends the bot: side 0 negative, 1 positive, 2 no charge yet.
    uint8 PolaritySide();
    Position PolaritySpot();

    // Naxx 40: Magnetic Pull throws the tanks across, and nobody should attack in the air.
    static bool InMagneticPull(Unit const* unit)
    {
        return unit->GetMotionMaster()->GetMotionSlotType(MOTION_SLOT_CONTROLLED) == EFFECT_MOTION_TYPE ||
               unit->IsFalling();
    }
    // Naxx 40: no damage on an add that would die too far ahead of the other one, and, except for tanks, none
    // until a tank holds it on its own platform.
    bool Naxx40HoldOnAdd(Unit* add);
    // Naxx 40: on the way to the charge spot after a Polarity Shift.
    bool Naxx40TravellingToCharge();

protected:
    void Reset()
    {
        _unit = nullptr;
        feugen = nullptr;
        stalagg = nullptr;
    }

    Unit* _unit = nullptr;
    Unit* feugen = nullptr;
    Unit* stalagg = nullptr;
};

#endif
