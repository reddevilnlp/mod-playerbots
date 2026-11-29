/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NaxxActions.h"
#include "LastMovementValue.h"
#include "Playerbots.h"

bool HeiganDanceAction::MoveToWaypoint(uint32 index, float distance)
{
    if (index >= HeiganBossHelper::WaypointCount)
        return false;

    if (int32(index) != lastWaypoint)
    {
        // New safe spot: forget the previous (same priority) move so we are not stuck waiting for it,
        // and stop whatever we were casting.
        lastWaypoint = int32(index);
        AI_VALUE(LastMovement&, "last movement").Set(nullptr);
        bot->CastStop();
    }

    return MoveInside(bot->GetMapId(), HeiganBossHelper::WaypointX[index], HeiganBossHelper::WaypointY[index],
                      bot->GetPositionZ(), distance, MovementPriority::MOVEMENT_COMBAT);
}

bool HeiganDanceAction::MoveToPlatform(float distance)
{
    if (lastWaypoint != -1)
    {
        lastWaypoint = -1;
        AI_VALUE(LastMovement&, "last movement").Set(nullptr);
    }

    return MoveInside(bot->GetMapId(), HeiganBossHelper::PlatformX, HeiganBossHelper::PlatformY,
                      HeiganBossHelper::PlatformZ, distance, MovementPriority::MOVEMENT_COMBAT);
}

bool HeiganDanceAction::Execute(Event /*event*/)
{
    if (!helper.UpdateBossAI())
        return false;

    // Slow dance: the platform is safe from eruptions. Ranged leave it right after the last slow eruption
    // so they are out of Plague Cloud range (and at the first fast spot) before the fast dance starts.
    if (ranged)
        return helper.ShouldRangedHoldPlatform() ? MoveToPlatform(2.0f)
                                                 : MoveToWaypoint(helper.GetSafeWaypoint(), 1.5f);

    // The boss follows the main tank, so the tank first has to hold him before it can lead the dance.
    if (!helper.ShouldDance())
        return false;

    return MoveToWaypoint(helper.GetSafeWaypoint(), PlayerbotAI::IsMainTank(bot) ? 0.5f : 1.5f);
}

bool Heigan40TunnelHoldAction::isUseful() { return !Heigan40::IsNearHold(bot, Heigan40::HoldRadius); }

bool Heigan40TunnelHoldAction::Execute(Event /*event*/)
{
    return MoveTo(bot->GetMapId(), Heigan40::HoldX, Heigan40::HoldY, Heigan40::HoldZ, false, false, false, false,
                  MovementPriority::MOVEMENT_COMBAT);
}

bool Heigan40TunnelAttackAction::Execute(Event /*event*/)
{
    if (!Heigan40::IsNearHold(bot, Heigan40::HoldRadius))
        return false;

    Unit* target = nullptr;
    for (ObjectGuid const guid : AI_VALUE(GuidVector, "attackers"))
    {
        Unit* unit = botAI->GetUnit(guid);
        if (unit && unit->IsAlive() && Heigan40::IsNearHold(unit, Heigan40::FightRadius) &&
            (!target || bot->GetExactDist2d(unit) < bot->GetExactDist2d(target)))
            target = unit;
    }

    if (!target || AI_VALUE(Unit*, "current target") == target)
        return false;

    return Attack(target);
}
