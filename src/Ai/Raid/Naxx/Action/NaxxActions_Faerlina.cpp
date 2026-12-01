/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NaxxActions.h"
#include "ObjectGuid.h"
#include "Playerbots.h"

#include <algorithm>

bool Faerlina40ChooseTargetAction::Execute(Event /*event*/)
{
    Unit* boss = AI_VALUE2(Unit*, "find target", "grand widow faerlina");
    if (!Faerlina40::IsEngaged(boss))
        return false;

    Unit* target = boss;
    if (!PlayerbotAI::IsMainTank(bot))
    {
        std::vector<Unit*> worshippers;
        Unit* follower = nullptr;
        // Trash that joins the fight: Cultists, Acolytes and the rest. It dies before her.
        Unit* trash = nullptr;
        for (ObjectGuid const guid : AI_VALUE(GuidVector, "attackers"))
        {
            Unit* unit = botAI->GetUnit(guid);
            if (!unit || !unit->IsAlive() || unit == boss)
                continue;

            if (Faerlina40::IsWorshipper(botAI, unit))
                worshippers.push_back(unit);
            else if (Faerlina40::IsFollower(botAI, unit))
            {
                if (!follower || unit->GetHealthPct() < follower->GetHealthPct())
                    follower = unit;
            }
            else if (bot->IsValidAttackTarget(unit) &&
                     (!trash || bot->GetExactDist(unit) < bot->GetExactDist(trash)))
                trash = unit;
        }

        if (PlayerbotAI::IsTank(bot))
        {
            // One assist tank per Worshipper, in a stable order; the others pick up the Followers and the trash.
            std::sort(worshippers.begin(), worshippers.end(),
                      [](Unit* a, Unit* b) { return a->GetGUID() < b->GetGUID(); });
            int32 slot = GetAssistTankSlot(bot, static_cast<uint8>(worshippers.size()));
            if (slot >= 0)
                target = worshippers[slot];
            else if (follower)
                target = follower;
            else if (trash)
                target = trash;
            else
                return false;
        }
        else if (follower)
            target = follower;
        else if (!worshippers.empty() && boss->HasAura(NaxxSpellIds::FaerlinaFrenzy40))
        {
            // Sacrifice the Worshipper closest to her; Widow's Embrace only reaches 15 yd.
            target = *std::min_element(worshippers.begin(), worshippers.end(), [boss](Unit* a, Unit* b)
                                       { return boss->GetExactDist2d(a) < boss->GetExactDist2d(b); });
        }
        else if (trash)
            target = trash;
    }

    if (AI_VALUE(Unit*, "current target") == target)
        return false;

    return Attack(target);
}

bool Faerlina40HoldWorshipperAction::isUseful()
{
    if (!PlayerbotAI::IsTank(bot) || PlayerbotAI::IsMainTank(bot))
        return false;

    Unit* boss = AI_VALUE2(Unit*, "find target", "grand widow faerlina");
    return boss && Faerlina40::IsWorshipper(botAI, AI_VALUE(Unit*, "current target")) &&
           bot->GetExactDist2d(boss) > Faerlina40::WorshipperHoldDistance;
}

bool Faerlina40HoldWorshipperAction::Execute(Event /*event*/)
{
    Unit* boss = AI_VALUE2(Unit*, "find target", "grand widow faerlina");
    if (!boss)
        return false;

    // The Worshipper follows its tank, so it dies inside Widow's Embrace range whenever the raid kills it.
    return MoveNear(boss, Faerlina40::WorshipperHoldDistance * 0.5f, MovementPriority::MOVEMENT_COMBAT);
}
