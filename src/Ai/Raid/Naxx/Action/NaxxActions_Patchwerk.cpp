/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NaxxActions.h"
#include <cmath>

bool Patchwerk40SoakAction::isUseful()
{
    Unit* patchwerk = AI_VALUE2(Unit*, "find target", "patchwerk");
    return patchwerk && AI_VALUE(Unit*, "current target") != patchwerk;
}

bool Patchwerk40SoakAction::Execute(Event /*event*/)
{
    Unit* patchwerk = AI_VALUE2(Unit*, "find target", "patchwerk");
    if (!patchwerk)
        return false;

    return Attack(patchwerk);
}

bool Patchwerk40StepOutAction::Execute(Event /*event*/)
{
    Unit* patchwerk = AI_VALUE2(Unit*, "find target", "patchwerk");
    if (!patchwerk)
        return false;

    bool stopped = false;
    if (bot->GetVictim() == patchwerk)
    {
        bot->AttackStop();
        stopped = true;
    }

    // Hateful Strike checks melee range by the 3D distance between centers.
    float const safeDistance = patchwerk->GetMeleeRange(bot) + Patchwerk40::StepOutMargin;
    float const distance = bot->GetExactDist(patchwerk);
    if (distance >= safeDistance)
        return stopped;

    float angle = patchwerk->GetAngle(bot);
    if (distance < 0.1f)
        angle = patchwerk->GetOrientation() + M_PI;

    float const x = patchwerk->GetPositionX() + std::cos(angle) * (safeDistance + 1.0f);
    float const y = patchwerk->GetPositionY() + std::sin(angle) * (safeDistance + 1.0f);
    return MoveTo(patchwerk->GetMapId(), x, y, bot->GetPositionZ(), false, false, false, false,
                  MovementPriority::MOVEMENT_COMBAT) ||
           stopped;
}
