/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NaxxBossHelper.h"
#include "CombatManager.h"
#include "Creature.h"
#include "GameObject.h"
#include "Group.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "SpellMgr.h"
#include "Timer.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <list>
#include <mutex>
#include <unordered_map>

namespace
{
    // A fight not observed for this long is over (wipe / evade); the next pull starts from scratch.
    constexpr uint32 HeiganStateStaleMs = 30000;

    // Fight clock shared by every bot fighting the same Heigan (keyed by the boss guid).
    struct HeiganFightRegistry
    {
        std::mutex lock;
        std::unordered_map<ObjectGuid, HeiganBossHelper::FightState> states;
    };

    HeiganFightRegistry& GetHeiganFightRegistry()
    {
        static HeiganFightRegistry registry;
        return registry;
    }
}

bool HeiganBossHelper::UpdateBossAI()
{
    // Teleported into the exit tunnel: "heigan 40 tunnel" takes over, the dance would walk the bot back.
    if (Heigan40::IsInTunnel(bot))
    {
        Reset();
        return false;
    }

    if (_unit && (!_unit->IsInWorld() || !_unit->IsAlive() || !_unit->IsInCombat()))
        Reset();

    if (!_unit)
    {
        if (!bot->IsInCombat())
        {
            Reset();
            return false;
        }

        _unit = AI_VALUE2(Unit*, "find target", "heigan the unclean");
        if (!_unit)
            return false;
    }

    uint32 now = getMSTime();

    // Fast dance: Heigan teleports onto his platform, stops attacking (REACT_PASSIVE) and, one second later,
    // channels Plague Cloud for the rest of the phase. The aura is authoritative; "on the platform without a
    // victim" only bridges that first second (and a possibly interrupted channel).
    Aura* plagueCloud = _unit->GetAura(NaxxSpellIds::PlagueCloud);
    bool idleOnPlatform = !_unit->GetVictim() && _unit->IsWithinDist2d(PlatformX, PlatformY, PlatformRadius);

    HeiganFightRegistry& registry = GetHeiganFightRegistry();
    std::scoped_lock lock(registry.lock);

    // Drop stale entries (previous attempts / other instances that are long over).
    for (auto itr = registry.states.begin(); itr != registry.states.end();)
    {
        if (now - itr->second.lastSeenMs > HeiganStateStaleMs)
            itr = registry.states.erase(itr);
        else
            ++itr;
    }

    FightState& state = registry.states[_unit->GetGUID()];
    bool firstObservation = state.lastSeenMs == 0;
    uint32 elapsed = firstObservation ? 0 : now - state.phaseStartMs;

    bool fast = DetectFastPhase(state, plagueCloud != nullptr, idleOnPlatform, firstObservation, elapsed);
    UpdateFightState(state, fast, plagueCloud, firstObservation, now);

    _fastPhase = state.fastPhase;
    _phaseElapsedMs = now - state.phaseStartMs;
    return true;
}

bool HeiganBossHelper::DetectFastPhase(FightState const& state, bool plagueCloudUp, bool idleOnPlatform,
                                       bool firstObservation, uint32 elapsed) const
{
    if (plagueCloudUp)
        return true;

    // Still on the platform without a victim: the fast dance goes on (bridges the second before the aura).
    if (state.fastPhase)
        return idleOnPlatform;

    // A slow dance always lasts SlowPhaseDurationMs, so ignore an idle boss on the platform before that
    // (e.g. victim just died while he was still standing there at the pull).
    return idleOnPlatform && !firstObservation && elapsed + 5000 >= SlowPhaseDurationMs;
}

void HeiganBossHelper::UpdateFightState(FightState& state, bool fast, Aura const* plagueCloud,
                                        bool firstObservation, uint32 now)
{
    if (fast)
    {
        if (plagueCloud)
        {
            // Exact: the aura is applied PlagueCloudDelayMs into the phase and lasts FastPhaseDurationMs.
            int32 auraElapsed = plagueCloud->GetMaxDuration() - plagueCloud->GetDuration();
            if (auraElapsed < 0)
                auraElapsed = 0;
            state.phaseStartMs = now - PlagueCloudDelayMs - uint32(auraElapsed);
            state.exact = true;
        }
        else if (!state.fastPhase)
        {
            // Just teleported, Plague Cloud not up yet.
            state.phaseStartMs = now;
            state.exact = false;
        }
        state.fastPhase = true;
    }
    else
    {
        if (state.fastPhase)
        {
            // Fast -> slow: the fast dance lasts exactly FastPhaseDurationMs.
            state.phaseStartMs = state.exact ? state.phaseStartMs + FastPhaseDurationMs : now;
        }
        else if (firstObservation)
        {
            // Pull (or nobody has been watching this fight for a while).
            state.phaseStartMs = now;
            state.exact = false;
        }
        state.fastPhase = false;
    }
    state.lastSeenMs = now;
}

uint32 HeiganBossHelper::GetEruptionIndex() const
{
    uint32 first = _fastPhase ? FastFirstEruptionMs : SlowFirstEruptionMs;
    uint32 interval = _fastPhase ? FastEruptionIntervalMs : SlowEruptionIntervalMs;
    if (_phaseElapsedMs < first + EruptionSafetyMarginMs)
        return 0;
    return (_phaseElapsedMs - EruptionSafetyMarginMs - first) / interval + 1;
}

uint32 HeiganBossHelper::GetSafeWaypoint() const
{
    uint32 index = GetEruptionIndex();
    // After the last eruption of a phase the next spot is the first one of the following phase.
    if (index >= (_fastPhase ? FastEruptionCount : SlowEruptionCount))
        return 0;
    uint32 r = index % (2 * (WaypointCount - 1));
    return r < WaypointCount ? r : 2 * (WaypointCount - 1) - r;
}

uint32 HeiganBossHelper::GetMsUntilNextEruption() const
{
    uint32 first = _fastPhase ? FastFirstEruptionMs : SlowFirstEruptionMs;
    uint32 interval = _fastPhase ? FastEruptionIntervalMs : SlowEruptionIntervalMs;
    uint32 count = _fastPhase ? FastEruptionCount : SlowEruptionCount;
    uint32 happened = _phaseElapsedMs < first ? 0 : (_phaseElapsedMs - first) / interval + 1;
    uint32 next;
    if (happened >= count)
    {
        // No more eruptions this phase; the next one is the first of the following phase.
        uint32 phaseLength = _fastPhase ? FastPhaseDurationMs : SlowPhaseDurationMs;
        uint32 nextFirst = _fastPhase ? SlowFirstEruptionMs : FastFirstEruptionMs;
        next = phaseLength + nextFirst;
    }
    else
        next = first + happened * interval;

    return next > _phaseElapsedMs ? next - _phaseElapsedMs : 0;
}

bool HeiganBossHelper::IsAtWaypoint(uint32 index, float tolerance) const
{
    if (index >= WaypointCount)
        return false;
    return bot->GetDistance2d(WaypointX[index], WaypointY[index]) <= tolerance;
}

bool HeiganBossHelper::ShouldDance()
{
    if (_fastPhase)
        return true;
    if (PlayerbotAI::IsRanged(bot))
        return false;
    if (PlayerbotAI::IsMainTank(bot) && !AI_VALUE2(bool, "has aggro", "boss target"))
        return false;
    return true;
}

bool HeiganBossHelper::CanStandStillFor(uint32 ms)
{
    if (!ShouldDance())
        return true;
    return IsAtWaypoint(GetSafeWaypoint()) && GetMsUntilNextEruption() > ms;
}

namespace
{
    constexpr uint32 GO_SAPPHIRON_ICE_BLOCK = 181247;
    constexpr float ICE_BLOCK_SEARCH_RANGE = 100.0f;
    // A dead member's body keeps shielding from where it lies, until it is released.
    constexpr float ICE_BLOCK_BODY_RANGE = 2.0f;
    // Frost Explosion spares a target with a block on the line to Sapphiron (2yd wide) within 10yd.
    constexpr float HIDE_DISTANCE_BEHIND_BLOCK = 3.5f;
    constexpr float FLANK_MIN_ANGLE = M_PI / 3.0f;
    constexpr float FLANK_MAX_ANGLE = 2.0f * M_PI / 3.0f;
    constexpr float FLANK_MELEE_MARGIN = 1.0f;
}

void SapphironBossHelper::RefreshIceBlocks()
{
    uint32 const now = getMSTime();
    if (_iceBlocksCheckMs && getMSTimeDiff(_iceBlocksCheckMs, now) < ICE_BLOCK_CHECK_INTERVAL_MS)
        return;

    _iceBlocksCheckMs = now;
    _iceBlocks.clear();
    if (!IsPhaseFlight())
        return;

    Group* group = bot->GetGroup();
    if (!group)
        return;

    // A frozen member shields as soon as the bolt lands; the Ice Block object only spawns with the
    // next bolt, and on Naxx 40 the bolt often kills its target, which takes the aura with it.
    std::vector<Player*> bodies;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsInWorld() || member->GetMapId() != bot->GetMapId() ||
            member->HasPlayerFlag(PLAYER_FLAGS_GHOST))
            continue;

        if (member->IsAlive())
        {
            if (NaxxSpellIds::HasAnyAura(member, {NaxxSpellIds::Icebolt10, NaxxSpellIds::Icebolt25}))
                _iceBlocks.push_back(member->GetPosition());
        }
        else
            bodies.push_back(member);
    }

    if (bodies.empty())
        return;

    std::list<GameObject*> blocks;
    bot->GetGameObjectListWithEntryInGrid(blocks, GO_SAPPHIRON_ICE_BLOCK, ICE_BLOCK_SEARCH_RANGE);
    for (GameObject* block : blocks)
    {
        if (!block || !block->isSpawned())
            continue;

        for (Player* body : bodies)
        {
            if (body->GetExactDist2d(block) <= ICE_BLOCK_BODY_RANGE)
            {
                _iceBlocks.push_back(body->GetPosition());
                break;
            }
        }
    }
}

bool SapphironBossHelper::InIceboltWindow()
{
    RefreshIceBlocks();
    return !_iceBlocks.empty();
}

bool SapphironBossHelper::FindHideSpot(Position& dest)
{
    RefreshIceBlocks();
    if (!_unit || _iceBlocks.empty())
        return false;

    Position const* nearest = nullptr;
    float nearestDistance = 0.0f;
    for (Position const& block : _iceBlocks)
    {
        float const distance = bot->GetExactDist2d(block.GetPositionX(), block.GetPositionY());
        if (!nearest || distance < nearestDistance)
        {
            nearest = &block;
            nearestDistance = distance;
        }
    }

    float const angle = _unit->GetAngle(nearest->GetPositionX(), nearest->GetPositionY());
    dest.Relocate(nearest->GetPositionX() + std::cos(angle) * HIDE_DISTANCE_BEHIND_BLOCK,
                  nearest->GetPositionY() + std::sin(angle) * HIDE_DISTANCE_BEHIND_BLOCK, nearest->GetPositionZ());
    return true;
}

bool SapphironBossHelper::FindFlankSpot(Position& dest)
{
    if (!_unit)
        return false;

    float const relative = Position::NormalizeOrientation(_unit->GetAngle(bot) - _unit->GetOrientation());
    float const fromFront = std::min(relative, float(2.0f * M_PI) - relative);
    if (fromFront >= FLANK_MIN_ANGLE && fromFront <= FLANK_MAX_ANGLE)
        return false;

    float const side = (botAI->GetGroupSlotIndex(bot) % 2 == 0) ? float(M_PI / 2.0f) : float(-M_PI / 2.0f);
    float const angle = _unit->GetOrientation() + side;
    float const distance = std::max(bot->GetMeleeRange(_unit) - FLANK_MELEE_MARGIN, 1.0f);
    dest.Relocate(_unit->GetPositionX() + std::cos(angle) * distance,
                  _unit->GetPositionY() + std::sin(angle) * distance, _unit->GetPositionZ());
    return true;
}

namespace MilitaryTrash40
{
bool IsTrash(Unit const* unit)
{
    static constexpr std::array<uint32, 18> Entries = {
        NPC_DEATHKNIGHT_CAPTAIN, 351049, 351050, 351051, 351052, 351053, 351054, 351055, 351056,
        351057, 351058, 351060, NPC_UNHOLY_AXE, 351062, 351063, 16157, 16158, 16861};
    return unit && std::find(Entries.begin(), Entries.end(), unit->GetEntry()) != Entries.end();
}

bool PetMayAttack(Player* owner, Unit const* target)
{
    if (!owner->GetGroup() || !IsTrash(target))
        return true;

    for (auto const& [guid, reference] : target->GetCombatManager().GetPvECombatRefs())
    {
        if (!guid.IsPlayer() || reference->IsSuppressedFor(target))
            continue;
        Player const* member = reference->GetOther(target)->ToPlayer();
        if (member && member->IsAlive() && member->GetGroup() == owner->GetGroup())
            return true;
    }
    return false;
}

namespace
{
float WhirlwindRadius(uint32 entry)
{
    auto const readRadius = [](uint32 spellId)
    {
        SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
        float const yards = info ? info->Effects[EFFECT_0].CalcRadius() : 0.0f;
        return yards > 0.0f ? yards : 8.0f;
    };
    static float const captainRadius = readRadius(SPELL_CAPTAIN_WHIRLWIND);
    static float const axeRadius = readRadius(SPELL_AXE_WHIRLWIND_DAMAGE);
    return entry == NPC_UNHOLY_AXE ? axeRadius : captainRadius;
}
}  // namespace

std::vector<WhirlwindSource> WhirlwindSources(PlayerbotAI* botAI, Player* bot)
{
    std::vector<WhirlwindSource> sources;
    if (!IsNaxx40(bot) || !bot->GetGroup() || PlayerbotAI::IsTank(bot))
        return sources;

    for (ObjectGuid const guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("attackers")->Get())
    {
        uint32 const entry = guid.GetEntry();
        if (entry != NPC_DEATHKNIGHT_CAPTAIN && entry != NPC_UNHOLY_AXE)
            continue;

        Unit const* enemy = botAI->GetUnit(guid);
        if (!enemy || !enemy->IsAlive() || !enemy->IsInCombat() || !bot->IsValidAttackTarget(enemy) ||
            bot->GetExactDist(enemy) > WhirlwindSearch)
            continue;

        bool const active = entry == NPC_UNHOLY_AXE && enemy->HasAura(SPELL_AXE_WHIRLWIND_AURA);
        sources.push_back({enemy, WhirlwindRadius(entry), active});
    }
    return sources;
}

bool NeedsRangedSpace(Player* bot) { return PlayerbotAI::IsHeal(bot) || !PlayerbotAI::IsMelee(bot); }

float WhirlwindGap(std::vector<WhirlwindSource> const& sources, bool ranged, float x, float y, float z)
{
    float nearest = std::numeric_limits<float>::max();
    float second = nearest;
    float active = nearest;
    for (WhirlwindSource const& source : sources)
    {
        if (std::abs(source.unit->GetPositionZ() - z) > FloorBand)
            continue;

        float const gap = source.unit->GetExactDist2d(x, y) - source.radius;
        second = std::min(second, std::max(nearest, gap));
        nearest = std::min(nearest, gap);
        if (source.active)
            active = std::min(active, gap);
    }
    return ranged ? nearest : std::min(active, second);
}
}  // namespace MilitaryTrash40
