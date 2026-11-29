/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NaxxActions.h"
#include "ObjectGuid.h"
#include "Playerbots.h"

#include <algorithm>

bool AnubrekhanChooseTargetAction::isUseful() { return !PlayerbotAI::IsHeal(bot); }

bool AnubrekhanChooseTargetAction::Execute(Event /*event*/)
{
    Unit* boss = AI_VALUE2(Unit*, "find target", "anub'rekhan");
    if (!boss)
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
    if (!boss || !IsAnubrekhanLocustSwarm(boss))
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
