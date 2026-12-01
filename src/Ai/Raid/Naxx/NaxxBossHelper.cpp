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
#include "MoveSpline.h"
#include "Playerbots.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellMgr.h"
#include "TemporarySummon.h"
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

namespace Grobbulus40
{
namespace
{
constexpr uint32 NpcGrobbulus40 = 351003;
constexpr uint32 SpellPoisonCloud = 28158;
constexpr uint32 SpellPoisonCloudHeroic = 54362;
constexpr uint32 FreshCloudTimer = 73000;
constexpr uint32 SnapshotMs = 250;
constexpr float BossSearchRadius = 240.0f;
constexpr float FightCloudRadius = 140.0f;
constexpr float RoomCloudRadius = 200.0f;
constexpr float EscapeMargin = 1.5f;

G3D::Vector3 Location(Position const& position)
{
    return {position.GetPositionX(), position.GetPositionY(), position.GetPositionZ()};
}
}  // namespace

bool OnRoomFloor(Player const* bot)
{
    return bot->GetPositionZ() >= 290.0f && bot->GetPositionZ() <= 295.0f && bot->GetPositionX() >= 3189.0f &&
           bot->GetPositionX() <= 3337.0f && bot->GetPositionY() >= -3340.0f && bot->GetPositionY() <= -3258.0f;
}

std::vector<Cloud> const* ObserveClouds(Player* bot)
{
    if (!IsNaxx40(bot) || !bot->IsAlive())
        return nullptr;

    InstanceScript const* instance = bot->GetInstanceScript();
    if (!instance)
        return nullptr;
    bool const postKill = instance->IsBossDone(Encounter);
    if (postKill ? !OnRoomFloor(bot) : !bot->IsInCombat() || instance->GetBossState(Encounter) != IN_PROGRESS)
        return nullptr;

    // A map updates serially on its worker. Share one scan across the raid, without keeping world object pointers.
    thread_local uint32 instanceId = 0;
    thread_local uint32 sampledAt = 0;
    thread_local bool sampledPostKill = false;
    thread_local std::vector<Cloud> clouds;
    uint32 const now = getMSTime();
    if (sampledAt && instanceId == bot->GetInstanceId() && sampledPostKill == postKill &&
        getMSTimeDiff(sampledAt, now) < SnapshotMs)
        return &clouds;

    Creature const* boss = postKill ? nullptr : bot->FindNearestCreature(NpcGrobbulus40, BossSearchRadius);
    if (!postKill && (!boss || !boss->IsInCombat()))
        return nullptr;

    instanceId = bot->GetInstanceId();
    sampledAt = now;
    sampledPostKill = postKill;
    clouds.clear();
    std::list<Creature*> nearby;
    std::vector<uint32> const entries = {NpcCloud, NpcCloud40};
    if (postKill)
        bot->GetCreatureListWithEntryInGrid(nearby, entries, RoomCloudRadius);
    else
        boss->GetCreatureListWithEntryInGrid(nearby, entries, FightCloudRadius);
    for (Creature* cloud : nearby)
    {
        if (!cloud->IsAlive() || (postKill && !bot->InSamePhase(cloud)))
            continue;
        AuraEffect const* aura = cloud->GetAuraEffect(SpellPoisonCloud, EFFECT_0);
        if (!aura)
            aura = cloud->GetAuraEffect(SpellPoisonCloudHeroic, EFFECT_0);
        if (aura)
        {
            // The core grows the cloud to 2 + 0.3 * tick yards, measured in exact 3D distance.
            float const nextRadius = 2.0f + 0.3f * static_cast<float>(aura->GetTickNumber() + 1);
            clouds.push_back({Location(*cloud), nextRadius + EscapeMargin});
        }
        // A new cloud applies its damage aura after the first timer tick; an older aura-less shell does no damage.
        else if (postKill)
        {
            if (TempSummon* summon = cloud->ToTempSummon(); summon && summon->GetTimer() >= FreshCloudTimer)
                clouds.push_back({Location(*cloud), 2.6f + EscapeMargin});
        }
    }
    return &clouds;
}

Cloud const* DeepestCloud(G3D::Vector3 const& point, std::vector<Cloud> const& clouds)
{
    Cloud const* deepest = nullptr;
    float penetration = 0.0f;
    for (Cloud const& cloud : clouds)
    {
        float const depth = cloud.radius - (point - cloud.center).length();
        if (depth > penetration)
        {
            deepest = &cloud;
            penetration = depth;
        }
    }
    return deepest;
}

bool SegmentEntersCloud(G3D::Vector3 const& from, G3D::Vector3 const& to, std::vector<Cloud> const& clouds)
{
    G3D::Vector3 const step = to - from;
    float const lengthSq = step.squaredLength();
    if (lengthSq < 0.001f)
        return false;

    for (Cloud const& cloud : clouds)
    {
        G3D::Vector3 const offset = from - cloud.center;
        float const radiusSq = cloud.radius * cloud.radius;
        float const closest = std::clamp(-offset.dot(step) / lengthSq, 0.0f, 1.0f);
        // A bot already inside may walk outward, even along a tangent; small height corrections are allowed.
        if (offset.squaredLength() < radiusSq)
        {
            if (offset.length() - (offset + step * closest).length() > 0.25f)
                return true;
        }
        else if ((offset + step * closest).squaredLength() < radiusSq)
            return true;
    }
    return false;
}

bool NeedsEscape(Player* bot, std::vector<Cloud> const& clouds)
{
    if (clouds.empty())
        return false;

    G3D::Vector3 from = Location(*bot);
    if (DeepestCloud(from, clouds))
        return true;

    Movement::MoveSpline const& walk = *bot->movespline;
    if (walk.Finalized())
        return false;

    if (DeepestCloud(walk.FinalDestination(), clouds))
        return true;

    auto const& spline = walk._Spline();
    for (int32 index = walk._currentSplineIdx() + 1; index <= spline.last(); ++index)
    {
        G3D::Vector3 const& to = spline.getPoint(index);
        if (SegmentEntersCloud(from, to, clouds))
            return true;
        from = to;
    }
    return false;
}
}  // namespace Grobbulus40

uint8 ThaddiusBossHelper::PolaritySide()
{
    if (NaxxSpellIds::HasAnyAura(
            bot, {NaxxSpellIds::NegativeCharge10, NaxxSpellIds::NegativeCharge25, NaxxSpellIds::NegativeChargeStack}) ||
        botAI->HasAura("negative charge", bot, false, false, -1, true))
        return 0;

    if (NaxxSpellIds::HasAnyAura(
            bot, {NaxxSpellIds::PositiveCharge10, NaxxSpellIds::PositiveCharge25, NaxxSpellIds::PositiveChargeStack}) ||
        botAI->HasAura("positive charge", bot, false, false, -1, true))
        return 1;

    return 2;
}

Position ThaddiusBossHelper::PolaritySpot()
{
    // Each charge pulses every 5s onto every opposite-charge player in 13yd, and the hit test adds both combat
    // reaches, so two players closer than ~16yd hurt each other. The two sides sit on one line through Thaddius
    // (3513.84, -2926.55; combat reach 10): melee 11yd out, still inside his ~12.8yd melee range, so the two
    // melee stacks are 22yd apart; ranged 24yd out, 35yd from the far melee, so healers reach both tanks.
    static constexpr std::array<std::array<std::pair<float, float>, 2>, 3> Spots = {{
        {{{3506.53f, -2918.33f}, {3497.88f, -2908.62f}}},  // negative: melee, ranged
        {{{3521.15f, -2934.77f}, {3529.80f, -2944.48f}}},  // positive
        {{{3512.19f, -2928.58f}, {3504.68f, -2936.68f}}},  // no charge yet
    }};
    std::pair<float, float> const& spot = Spots[PolaritySide()][PlayerbotAI::IsRanged(bot) ? 1 : 0];
    return Position(spot.first, spot.second, bot->GetPositionZ());
}

bool ThaddiusBossHelper::Naxx40HoldOnAdd(Unit* add)
{
    if (!IsNaxx40(bot) || !add || (add != feugen && add != stalagg))
        return false;

    if (!IsPetActive(add))
        return true;

    // The survivor revives the other one unless both die within a few seconds.
    Unit* other = add == feugen ? stalagg : feugen;
    if (IsPetActive(other))
    {
        float const health = add->GetHealthPct();
        float const gap = other->GetHealthPct() - health;
        if (gap > 12.0f || (health <= 30.0f && gap >= 4.0f))
            return true;
    }

    if (PlayerbotAI::IsTank(bot))
        return false;

    Player* victim = add->GetVictim() ? add->GetVictim()->ToPlayer() : nullptr;
    std::pair<float, float> const& tankPos = add == feugen ? tankPosFeugen : tankPosStalagg;
    return !victim || !victim->IsAlive() || !PlayerbotAI::IsTank(victim) || InMagneticPull(victim) ||
           victim->GetPositionZ() < tankPosZ - 2.5f || victim->GetExactDist2d(tankPos.first, tankPos.second) > 30.0f;
}

bool ThaddiusBossHelper::Naxx40TravellingToCharge()
{
    if (!IsNaxx40(bot) || PolaritySide() == 2)
        return false;

    Position const spot = PolaritySpot();
    return bot->GetExactDist2d(spot.GetPositionX(), spot.GetPositionY()) > 2.0f;
}
