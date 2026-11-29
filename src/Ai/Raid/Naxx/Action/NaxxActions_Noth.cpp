/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NaxxActions.h"
#include "Group.h"
#include "ObjectGuid.h"
#include "Playerbots.h"

#include <algorithm>

namespace
{
bool IsTankedBy(Unit* unit)
{
    Unit* victim = unit->GetVictim();
    Player* player = victim ? victim->ToPlayer() : nullptr;
    return player && PlayerbotAI::IsTank(player);
}
}  // namespace

bool Noth40ChooseTargetAction::Execute(Event /*event*/)
{
    Unit* noth = AI_VALUE2(Unit*, "find target", "noth the plaguebringer");
    bool const balcony = Noth40::IsOnBalcony(noth);

    std::vector<Unit*> adds;
    for (ObjectGuid const guid : AI_VALUE(GuidVector, "attackers"))
    {
        Unit* unit = botAI->GetUnit(guid);
        if (unit && unit->IsAlive() && Noth40::IsAdd(unit))
            adds.push_back(unit);
    }

    Unit* target = nullptr;
    if (PlayerbotAI::IsTank(bot))
    {
        std::sort(adds.begin(), adds.end(), [](Unit* a, Unit* b) { return a->GetGUID() < b->GetGUID(); });
        bool const mainTank = PlayerbotAI::IsMainTank(bot);
        int32 const slot = mainTank ? -1 : GetAssistTankSlot(bot, static_cast<uint8>(adds.size()));
        if (mainTank && !balcony)
            target = noth;
        else if (slot >= 0)
            target = adds[slot];
        else
        {
            // The nearest add on a healer or DPS; on the balcony the main tank takes the nearest one otherwise.
            Unit* loose = nullptr;
            Unit* nearest = nullptr;
            for (Unit* add : adds)
            {
                float const distance = bot->GetExactDist2d(add);
                if (!IsTankedBy(add) && (!loose || distance < bot->GetExactDist2d(loose)))
                    loose = add;
                if (!nearest || distance < bot->GetExactDist2d(nearest))
                    nearest = add;
            }
            target = loose ? loose : (mainTank ? nearest : nullptr);
            if (!target && !balcony)
                target = noth;
        }
    }
    else
    {
        for (Unit* add : adds)
        {
            if (!target || add->GetHealthPct() < target->GetHealthPct())
                target = add;
        }
        if (!target && !balcony && !_threatReset.IsHolding(noth))
            target = noth;
    }

    if (!target || AI_VALUE(Unit*, "current target") == target)
        return false;

    return Attack(target);
}

bool Noth40RemoveCurseAction::Execute(Event /*event*/)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    std::vector<Player*> cursed;
    std::vector<ObjectGuid> decursers;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !member->IsInMap(bot))
            continue;

        if (member->HasAura(Noth40::SpellCurseOfThePlaguebringer))
            cursed.push_back(member);
        if (Noth40::IsDecurser(member) && GET_PLAYERBOT_AI(member))
            decursers.push_back(member->GetGUID());
    }

    if (cursed.empty())
        return false;

    std::sort(cursed.begin(), cursed.end(), [](Player* a, Player* b) { return a->GetGUID() < b->GetGUID(); });
    std::sort(decursers.begin(), decursers.end());
    auto const self = std::find(decursers.begin(), decursers.end(), bot->GetGUID());
    size_t const slot = self == decursers.end() ? 0 : static_cast<size_t>(self - decursers.begin());
    size_t const start = slot * cursed.size() / std::max<size_t>(decursers.size(), 1);

    for (size_t offset = 0; offset < cursed.size(); ++offset)
    {
        Player* member = cursed[(start + offset) % cursed.size()];
        if (botAI->CanCastSpell("remove curse", member))
            return botAI->CastSpell("remove curse", member);
    }
    return false;
}

bool Noth40HoldAttackAction::Execute(Event /*event*/)
{
    Unit* noth = AI_VALUE2(Unit*, "find target", "noth the plaguebringer");
    if (!noth)
        return false;

    bool stopped = false;
    if (bot->GetVictim() == noth)
    {
        bot->AttackStop();
        stopped = true;
    }

    Spell* spell = bot->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    if (!spell)
        spell = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    if (spell && spell->m_targets.GetUnitTarget() == noth)
    {
        bot->CastStop();
        stopped = true;
    }
    return stopped;
}
