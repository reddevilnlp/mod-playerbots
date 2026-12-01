/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "LastMovementValue.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "NaxxActions.h"
#include "PathGenerator.h"
#include "Playerbots.h"
#include <algorithm>
#include <cmath>

bool GrobbulusGoBehindAction::Execute(Event /*event*/)
{
    Unit* boss = AI_VALUE(Unit*, "boss target");
    if (!boss)
        return false;

    // Naxx 40 sends injected melee here too, past the 20 yd explosion from both the melee and the ranged.
    float const behind = IsNaxx40(bot) ? std::max(distance, Grobbulus40::InjectionSafeDistance) : distance;
    float orientation = boss->GetOrientation() + M_PI + delta_angle;
    float x = boss->GetPositionX();
    float y = boss->GetPositionY();
    float z = boss->GetPositionZ();
    float rx = x + cos(orientation) * behind;
    float ry = y + sin(orientation) * behind;
    return MoveTo(bot->GetMapId(), rx, ry, z, false, false, false, false, MovementPriority::MOVEMENT_COMBAT);
}

bool GrobbulusMoveAwayAction::Execute(Event /*event*/)
{
    Unit* boss = AI_VALUE(Unit*, "boss target");
    if (!boss)
        return false;

    const float currentDistance = bot->GetExactDist2d(boss);
    if (currentDistance >= distance)
        return false;

    const float angle = boss->GetAngle(bot);
    const float x = boss->GetPositionX() + cos(angle) * distance;
    const float y = boss->GetPositionY() + sin(angle) * distance;
    const float z = bot->GetPositionZ();

    return MoveTo(bot->GetMapId(), x, y, z, false, false, false, false, MovementPriority::MOVEMENT_COMBAT);
}

uint32 GrobbulusRotateAction::GetCurrWaypoint()
{
    uint32 current = FindNearestWaypoint();
    if (clockwise)
        return (current + 1) % intervals;

    return (current + intervals - 1) % intervals;
}

bool Grobbulus40LeaveCloudAction::Execute(Event /*event*/)
{
    std::vector<Grobbulus40::Cloud> const* clouds = Grobbulus40::ObserveClouds(bot);
    if (!clouds || !Grobbulus40::NeedsEscape(bot, *clouds) || !IsMovingAllowed())
        return false;

    G3D::Vector3 const start(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
    if (Grobbulus40::Cloud const* danger = Grobbulus40::DeepestCloud(start, *clouds))
        return Escape(start, *danger, *clouds);

    // Still outside, but the current move leads into a cloud: cancel it.
    bot->GetMotionMaster()->MovementExpiredOnSlot(MOTION_SLOT_ACTIVE, false);
    bot->StopMoving();
    return true;
}

bool Grobbulus40LeaveCloudAction::Escape(G3D::Vector3 const& start, Grobbulus40::Cloud const& danger,
                                         std::vector<Grobbulus40::Cloud> const& clouds)
{
    float const away = std::atan2(start.y - danger.center.y, start.x - danger.center.x);
    float const depth = danger.radius - (start - danger.center).length();
    float const sixth = static_cast<float>(M_PI) / 6.0f;
    PathGenerator path(bot);
    path.SetPathLengthLimit(32.0f);
    InstanceScript const* instance = bot->GetInstanceScript();
    if (instance && instance->IsBossDone(Grobbulus40::Encounter))
        path.SetExcludeFlags(NAV_WATER | NAV_MAGMA | NAV_SLIME | NAV_GROUND_STEEP);

    for (float const distance : {depth + 3.0f, depth + 7.0f})
    {
        for (float const offset : {0.0f, sixth, -sixth, 2.0f * sixth, -2.0f * sixth, 3.0f * sixth, -3.0f * sixth})
        {
            float const angle = away + offset;
            G3D::Vector3 dest(start.x + distance * std::cos(angle), start.y + distance * std::sin(angle), start.z);
            bot->UpdateAllowedPositionZ(dest.x, dest.y, dest.z);
            if (std::abs(dest.z - start.z) > 3.0f || Grobbulus40::DeepestCloud(dest, clouds) ||
                Grobbulus40::SegmentEntersCloud(start, dest, clouds))
                continue;

            if (!path.CalculatePath(dest.x, dest.y, dest.z) || path.GetPathType() != PATHFIND_NORMAL)
                continue;

            Movement::PointsArray points = path.GetPath();
            if (points.size() < 2 || Grobbulus40::DeepestCloud(points.back(), clouds))
                continue;

            // The spline replaces the first point with the bot's position at launch.
            G3D::Vector3 from = start;
            bool safe = true;
            for (std::size_t index = 1; index < points.size() && safe; ++index)
            {
                safe = !Grobbulus40::SegmentEntersCloud(from, points[index], clouds);
                from = points[index];
            }
            if (!safe)
                continue;

            // The core recalculates a two-point path; keep the checked one.
            if (points.size() == 2)
                points.insert(points.begin() + 1, (points.front() + points.back()) * 0.5f);

            G3D::Vector3 const end = points.back();
            if (bot->IsSitState())
                bot->SetStandState(UNIT_STAND_STATE_STAND);
            bot->CastStop();
            bot->GetMotionMaster()->MoveSplinePath(&points, FORCED_MOVEMENT_RUN);
            AI_VALUE(LastMovement&, "last movement")
                .Set(bot->GetMapId(), end.x, end.y, end.z, bot->GetOrientation(), bot->movespline->Duration(),
                     MovementPriority::MOVEMENT_FORCED);
            return true;
        }
    }
    return false;
}
