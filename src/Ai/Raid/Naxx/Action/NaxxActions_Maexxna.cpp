/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NaxxActions.h"
#include "Playerbots.h"

#include <algorithm>

// Adapted from the Krik'thir "attack web wrap" action (src/Ai/Dungeon/AN/ANActions.cpp).
bool Maexxna40AttackWebWrapAction::isUseful()
{
    _webWrap = ObjectGuid::Empty;
    // A Web Wrap is out of combat, so it is not in the threat list "attackers" reads.
    for (ObjectGuid const guid : AI_VALUE(GuidVector, "possible targets no los"))
    {
        Unit* unit = botAI->GetUnit(guid);
        if (unit && unit->IsAlive() && unit->GetEntry() == Maexxna40::NpcWebWrap)
        {
            _webWrap = guid;
            break;
        }
    }

    return !_webWrap.IsEmpty() && AI_VALUE(Unit*, "current target") != botAI->GetUnit(_webWrap);
}

bool Maexxna40AttackWebWrapAction::Execute(Event /*event*/)
{
    Unit* webWrap = botAI->GetUnit(_webWrap);
    if (!webWrap)
        return false;

    return Attack(webWrap);
}

bool Maexxna40WebSprayHotAction::isUseful()
{
    return bot->getClass() == CLASS_PRIEST || bot->getClass() == CLASS_DRUID;
}

bool Maexxna40WebSprayHotAction::Execute(Event /*event*/)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    std::string const spell = bot->getClass() == CLASS_PRIEST ? "renew" : "rejuvenation";
    std::vector<Player*> candidates;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !bot->IsWithinDistInMap(member, Maexxna40::HotRange) ||
            botAI->HasAura(spell, member, false, true))
            continue;

        candidates.push_back(member);
    }

    // Tanks first, then the lowest health, so the raid enters the 4 s stun with a heal ticking.
    std::sort(candidates.begin(), candidates.end(),
              [](Player* a, Player* b)
              {
                  bool const aTank = PlayerbotAI::IsTank(a);
                  if (aTank != PlayerbotAI::IsTank(b))
                      return aTank;
                  return a->GetHealthPct() < b->GetHealthPct();
              });

    for (Player* member : candidates)
    {
        if (botAI->CanCastSpell(spell, member))
            return botAI->CastSpell(spell, member);
    }
    return false;
}
