/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "LastMovementValue.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "NaxxActions.h"
#include "ObjectGuid.h"
#include "PathGenerator.h"
#include "Playerbots.h"

#include <algorithm>
#include <cmath>

namespace
{
// Whether the path never comes closer to the boss than the bot already is (or than the safe distance).
bool KeepsClearOf(Unit* boss, Movement::PointsArray const& points, float startDistance)
{
    float const minimum = std::min(startDistance, Anubrekhan40::SafeDistance) - 0.75f;
    if (minimum <= 0.0f)
        return true;

    G3D::Vector3 const origin(boss->GetPositionX(), boss->GetPositionY(), 0.0f);
    for (std::size_t i = 1; i < points.size(); ++i)
    {
        G3D::Vector3 const from(points[i - 1].x, points[i - 1].y, 0.0f);
        G3D::Vector3 const segment = G3D::Vector3(points[i].x, points[i].y, 0.0f) - from;
        float const length = segment.squaredLength();
        if (length == 0.0f)
            continue;

        float const fraction = std::clamp((origin - from).dot(segment) / length, 0.0f, 1.0f);
        if ((from + segment * fraction - origin).squaredLength() < minimum * minimum)
            return false;
    }
    return true;
}
}  // namespace

bool AnubrekhanChooseTargetAction::isUseful() { return !PlayerbotAI::IsHeal(bot); }

bool AnubrekhanChooseTargetAction::Execute(Event /*event*/)
{
    Unit* boss = AI_VALUE2(Unit*, "find target", "anub'rekhan");
    if (!boss)
        return false;

    // Naxx 40: nobody picks a fight during the swarm; "anub'rekhan position" keeps them clear of it.
    if (Anubrekhan40::IsActive(bot, boss) && IsAnubrekhanLocustSwarm(boss))
        return false;

    Unit* target = boss;
    if (!PlayerbotAI::IsMainTank(bot))
    {
        std::vector<Unit*> guards;
        Unit* scarab = nullptr;
        for (ObjectGuid const guid : AI_VALUE(GuidVector, "attackers"))
        {
            Unit* unit = botAI->GetUnit(guid);
            if (!unit || !unit->IsAlive())
                continue;

            if (botAI->EqualLowercaseName(unit->GetName(), "crypt guard"))
                guards.push_back(unit);
            else if (botAI->EqualLowercaseName(unit->GetName(), "corpse scarab"))
            {
                // Scarabs on a tank can wait; the ones on healers and casters cannot.
                Player* victim = unit->GetVictim() ? unit->GetVictim()->ToPlayer() : nullptr;
                if (victim && !PlayerbotAI::IsTank(victim) &&
                    (!scarab || bot->GetExactDist2d(unit) < bot->GetExactDist2d(scarab)))
                    scarab = unit;
            }
        }

        if (PlayerbotAI::IsTank(bot))
        {
            // One assist tank per Crypt Guard, in a stable order; without a guard the tank strategy decides.
            std::sort(guards.begin(), guards.end(), [](Unit* a, Unit* b) { return a->GetGUID() < b->GetGUID(); });
            int32 slot = GetAssistTankSlot(bot, static_cast<uint8>(guards.size()));
            if (slot < 0)
                return false;

            target = guards[slot];
        }
        else if (!guards.empty())
            target = *std::min_element(guards.begin(), guards.end(),
                                       [](Unit* a, Unit* b) { return a->GetHealthPct() < b->GetHealthPct(); });
        else if (scarab)
            target = scarab;
    }

    if (AI_VALUE(Unit*, "current target") == target)
        return false;

    return Attack(target);
}

bool AnubrekhanPositionAction::Execute(Event /*event*/)
{
    Unit* boss = AI_VALUE2(Unit*, "find target", "anub'rekhan");
    if (!boss)
        return false;

    if (IsNaxx40(bot))
        return Anubrekhan40::IsActive(bot, boss) && PositionNaxx40(boss);

    if (!IsAnubrekhanLocustSwarm(boss))
        return false;

    if (PlayerbotAI::IsMainTank(bot))
    {
        uint32 nearest = FindNearestWaypoint();
        uint32 next_point = (nearest + 1) % intervals;

        return MoveTo(bot->GetMapId(), waypoints[next_point].first, waypoints[next_point].second, bot->GetPositionZ(),
                      false, false, false, false, MovementPriority::MOVEMENT_COMBAT);
    }

    return MoveInside(533, 3272.49f, -3476.27f, bot->GetPositionZ(), 3.0f, MovementPriority::MOVEMENT_COMBAT);
}

// Naxx 40. The tank walks the dry 37 yd ring; everyone else keeps 18-22 yd from the boss, following him
// where he walks. Outside the swarm only ranged and healers who drift inside 18 yd step back.
bool AnubrekhanPositionAction::PositionNaxx40(Unit* boss)
{
    bool const swarm = IsAnubrekhanLocustSwarm(boss);
    bool const tank = boss->GetVictim() == bot && PlayerbotAI::IsTank(bot);
    bool const backline = PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsHeal(bot);
    float const distance = bot->GetExactDist2d(boss);
    MovementPriority const priority = swarm ? MovementPriority::MOVEMENT_FORCED : MovementPriority::MOVEMENT_COMBAT;

    if (!swarm && (tank || !backline || distance >= Anubrekhan40::SafeDistance))
        return false;
    if (swarm && distance >= (tank ? Anubrekhan40::SafeDistance : Anubrekhan40::SafeDistance - 1.0f))
        return false;
    if (!botAI->CanMove() || !IsMovingAllowed() || bot->IsFalling() || IsWaitingForLastMove(priority))
        return false;

    if (tank)
    {
        constexpr float RingStep = static_cast<float>(M_PI) / 8.0f;
        float const current = std::atan2(bot->GetPositionY() - Anubrekhan40::RoomY,
                                         bot->GetPositionX() - Anubrekhan40::RoomX);
        float const nearest = std::round(current / RingStep) * RingStep;
        for (int32 step : {1, 2, -1, 3, -2})
        {
            float const next = nearest + step * RingStep;
            if (LaunchNaxx40(boss, Anubrekhan40::RoomX + Anubrekhan40::TankRingRadius * std::cos(next),
                             Anubrekhan40::RoomY + Anubrekhan40::TankRingRadius * std::sin(next), distance, swarm,
                             tank))
                return true;
        }
    }

    // Spread the backline a little so it does not stack on one spot.
    float angle = boss->GetAbsoluteAngle(bot);
    if (backline && !tank)
        angle += (static_cast<int32>(bot->GetGUID().GetCounter() % 5) - 2) * 0.10f;

    for (float offset : {0.0f, 0.52f, -0.52f, 1.05f, -1.05f, 1.57f, -1.57f})
    {
        if (LaunchNaxx40(boss, boss->GetPositionX() + Anubrekhan40::BacklineDistance * std::cos(angle + offset),
                         boss->GetPositionY() + Anubrekhan40::BacklineDistance * std::sin(angle + offset), distance,
                         swarm, tank))
            return true;
    }
    return false;
}

// Moves only on a dry, walkable path that ends where asked and never closes on the boss.
bool AnubrekhanPositionAction::LaunchNaxx40(Unit* boss, float x, float y, float startDistance, bool swarm, bool tank)
{
    if (std::hypot(x - Anubrekhan40::RoomX, y - Anubrekhan40::RoomY) > Anubrekhan40::RoomRadius ||
        boss->GetExactDist2d(x, y) < Anubrekhan40::SafeDistance)
        return false;

    float const z = bot->GetMapHeight(x, y, bot->GetPositionZ() + Anubrekhan40::MaxHeightStep, true, 8.0f);
    if (std::abs(z - bot->GetPositionZ()) > Anubrekhan40::MaxHeightStep)
        return false;

    PathGenerator path(bot);
    path.SetExcludeFlags(NAV_WATER | NAV_MAGMA | NAV_SLIME | NAV_GROUND_STEEP);
    if (!path.CalculatePath(x, y, z) || path.GetPathType() != PATHFIND_NORMAL || path.GetPath().size() < 2 ||
        (path.GetActualEndPosition() - G3D::Vector3(x, y, z)).squaredLength() > 2.25f ||
        path.getPathLength() > Anubrekhan40::MaxPathLength || !KeepsClearOf(boss, path.GetPath(), startDistance))
        return false;

    if (swarm && bot->IsNonMeleeSpellCast(true))
        bot->CastStop();

    Movement::PointsArray points = path.GetPath();
    if (points.size() == 2)
        points.insert(points.begin() + 1, (points.front() + points.back()) * 0.5f);

    uint32 const before = bot->movespline->GetId();
    bot->GetMotionMaster()->MoveSplinePath(&points, FORCED_MOVEMENT_RUN);
    if (bot->movespline->Finalized() || bot->movespline->GetId() == before)
        return false;

    MovementPriority const priority = swarm ? MovementPriority::MOVEMENT_FORCED : MovementPriority::MOVEMENT_COMBAT;
    AI_VALUE(LastMovement&, "last movement")
        .Set(bot->GetMapId(), x, y, z, bot->GetOrientation(), bot->movespline->Duration(), priority);
    if (swarm)
        LOG_INFO("playerbots", "[Naxx40] Anub'Rekhan Locust Swarm move bot={} bossDist={:.1f} tank={}",
                 bot->GetName(), startDistance, tank);
    return true;
}
