/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NaxxActions.h"
#include "Playerbots.h"

bool LoathebPositionAction::Execute(Event /*event*/)
{
    if (!helper.UpdateBossAI())
        return false;

    if (PlayerbotAI::IsTank(bot))
    {
        if (AI_VALUE2(bool, "has aggro", "boss target"))
            return MoveTo(533, helper.mainTankPos.first, helper.mainTankPos.second, bot->GetPositionZ(), false, false, false, false,
                          MovementPriority::MOVEMENT_COMBAT);
    }
    else if (PlayerbotAI::IsRanged(bot))
        return MoveInside(533, helper.rangePos.first, helper.rangePos.second, bot->GetPositionZ(), 1.0f,
                          MovementPriority::MOVEMENT_COMBAT);
    return false;
}

// Naxx 40: a melee damage dealer without Fungal Creep kills the nearest spore by the boss, so the melee around
// it share the bloom. The bloom lasts 90s and spores come every 13s, so the melee rotate through them.
Unit* LoathebChooseTargetAction::FindBloomSpore(GuidVector const& attackers, Unit* boss)
{
    if (!boss || !IsNaxx40(bot) || PlayerbotAI::IsTank(bot) || !PlayerbotAI::IsMelee(bot))
        return nullptr;

    Aura* bloom = bot->GetAura(NaxxSpellIds::FungalCreep40);
    if (bloom && bloom->GetDuration() > LoathebBossHelper::BloomRefreshMs)
        return nullptr;

    Unit* nearest = nullptr;
    float nearestDistance = 0.0f;
    for (ObjectGuid const& guid : attackers)
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive() || !botAI->EqualLowercaseName(unit->GetName(), "spore"))
            continue;

        if (unit->GetDistance2d(boss) > LoathebBossHelper::SporeBossRange)
            continue;

        float distance = bot->GetDistance2d(unit);
        if (!nearest || distance < nearestDistance)
        {
            nearest = unit;
            nearestDistance = distance;
        }
    }
    return nearest;
}

bool LoathebChooseTargetAction::Execute(Event /*event*/)
{
    if (!helper.UpdateBossAI())
        return false;

    GuidVector attackers = context->GetValue<GuidVector>("attackers")->Get();
    Unit* target = nullptr;
    Unit* target_boss = nullptr;
    Unit* target_spore = nullptr;
    for (auto i = attackers.begin(); i != attackers.end(); ++i)
    {
        Unit* unit = botAI->GetUnit(*i);
        if (!unit)
            continue;

        if (!unit->IsAlive())
            continue;

        if (botAI->EqualLowercaseName(unit->GetName(), "spore"))
            target_spore = unit;

        if (botAI->EqualLowercaseName(unit->GetName(), "loatheb"))
            target_boss = unit;
    }
    if (Unit* bloomSpore = FindBloomSpore(attackers, target_boss))
        target = bloomSpore;
    else if (target_spore && bot->GetDistance2d(target_spore) <= 1.0f)
        target = target_spore;
    else
        target = target_boss;

    if (!target || context->GetValue<Unit*>("current target")->Get() == target)
        return false;

    return Attack(target);
}

bool Loatheb40HealerAttackAction::isUseful() { return !bot->IsNonMeleeSpellCast(false); }

// Corrupted Mind allows one heal per lockout, so a healer spends the rest of the fight on damage spells, which do
// not proc the lockout.
bool Loatheb40HealerAttackAction::Execute(Event /*event*/)
{
    if (!helper.UpdateBossAI())
        return false;

    static std::vector<std::string> const priestSpells = {"mind blast", "smite"};
    static std::vector<std::string> const druidSpells = {"wrath"};
    static std::vector<std::string> const shamanSpells = {"lightning bolt"};
    static std::vector<std::string> const paladinSpells = {"exorcism"};  // Loatheb is undead

    std::vector<std::string> const* spells = nullptr;
    switch (bot->getClass())
    {
        case CLASS_PRIEST:
            spells = &priestSpells;
            break;
        case CLASS_DRUID:
            spells = &druidSpells;
            break;
        case CLASS_SHAMAN:
            spells = &shamanSpells;
            break;
        case CLASS_PALADIN:
            spells = &paladinSpells;
            break;
        default:
            return false;
    }

    Unit* boss = helper.GetBoss();
    for (std::string const& spell : *spells)
    {
        if (botAI->CanCastSpell(spell, boss))
            return botAI->CastSpell(spell, boss);
    }
    return false;
}

bool Loatheb40ShadowProtectionPotionAction::isUseful()
{
    return !bot->HasAura(NaxxSpellIds::GreaterShadowProtectionPotion) &&
           !bot->HasAura(NaxxSpellIds::ShadowProtectionPotion);
}
