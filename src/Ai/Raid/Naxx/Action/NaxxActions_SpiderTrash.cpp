/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NaxxActions.h"
#include "Playerbots.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

#include <array>
#include <map>
#include <mutex>

namespace
{
struct Stopper
{
    char const* spell;  // playerbots name
    float range;        // 0 is melee reach
};

// Interrupts and silences, first choice first.
constexpr std::array<Stopper, 8> Interrupts = {{
    {"kick", 0.0f},
    {"pummel", 0.0f},
    {"shield bash", 0.0f},
    {"mind freeze", 0.0f},
    {"wind shear", 25.0f},
    {"counterspell", 30.0f},
    {"silence", 30.0f},
    {"silencing shot", 35.0f},
}};

// Stuns and incapacitates stop any cast. They cost long cooldowns, so only Arcane Explosion gets one.
constexpr std::array<Stopper, 6> CastStoppers = {{
    {"gouge", 0.0f},
    {"concussion blow", 0.0f},
    {"bash", 0.0f},
    {"hammer of justice", 10.0f},
    {"scatter shot", 15.0f},
    {"repentance", 20.0f},
}};

// After one bot sends an interrupt at a caster, the others leave that cast alone this long.
constexpr uint32 InterruptSpreadMs = 400;

// When a bot last sent an interrupt at each caster, by instance and caster. Bots of different instances
// run on different map threads, so this is locked.
std::map<std::pair<uint32, ObjectGuid>, uint32> interruptsSent;
std::mutex interruptsLock;

bool InterruptJustSent(Unit const* caster)
{
    std::lock_guard<std::mutex> lock(interruptsLock);
    auto const it = interruptsSent.find({caster->GetInstanceId(), caster->GetGUID()});
    return it != interruptsSent.end() && getMSTimeDiff(it->second, getMSTime()) < InterruptSpreadMs;
}

void InterruptSent(Unit const* caster)
{
    std::lock_guard<std::mutex> lock(interruptsLock);
    uint32 const now = getMSTime();
    for (auto it = interruptsSent.begin(); it != interruptsSent.end();)
        it = getMSTimeDiff(it->second, now) >= InterruptSpreadMs ? interruptsSent.erase(it) : std::next(it);
    interruptsSent[{caster->GetInstanceId(), caster->GetGUID()}] = now ? now : 1;
}

// What the core's interrupt effect asks of the cast it stops (Spell::EffectInterruptCast).
bool Interruptible(SpellInfo const* cast)
{
    if (cast->PreventionType != SPELL_PREVENTION_TYPE_SILENCE)
        return false;
    return cast->IsChanneled() ? (cast->ChannelInterruptFlags & CHANNEL_INTERRUPT_FLAG_INTERRUPT) != 0
                               : (cast->InterruptFlags & SPELL_INTERRUPT_FLAG_INTERRUPT) != 0;
}

// Whether this spell's interrupt, silence, stun or incapacitate lands on the target.
bool Lands(Player* bot, Unit* target, SpellInfo const* info, bool interrupt)
{
    if (target->IsImmunedToSpell(info, bot))
        return false;

    for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
    {
        SpellEffectInfo const& effect = info->Effects[i];
        bool const aura = effect.Effect == SPELL_EFFECT_APPLY_AURA;
        bool const stops = interrupt ? effect.Effect == SPELL_EFFECT_INTERRUPT_CAST ||
                                           (aura && effect.ApplyAuraName == SPELL_AURA_MOD_SILENCE)
                                     : aura && (effect.ApplyAuraName == SPELL_AURA_MOD_STUN ||
                                                effect.ApplyAuraName == SPELL_AURA_MOD_CONFUSE);
        if (stops && !target->IsImmunedToSpellEffect(info, i, bot))
            return true;
    }
    return false;
}

template <std::size_t Count>
char const* FirstReady(PlayerbotAI* botAI, Player* bot, Unit* target, std::array<Stopper, Count> const& stoppers,
                       bool interrupt)
{
    for (Stopper const& stopper : stoppers)
    {
        // CanCastSpell lets an out-of-range target and a missing cost through, so both are checked here.
        bool const inReach =
            stopper.range > 0.0f ? bot->GetDistance(target) <= stopper.range : bot->IsWithinMeleeRange(target);
        if (!inReach)
            continue;

        uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", stopper.spell)->Get();
        SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
        if (!info || !botAI->CanCastSpell(stopper.spell, target))
            continue;

        int32 const cost = info->CalcPowerCost(bot, info->GetSchoolMask());
        if (cost > 0 && bot->GetPower(Powers(info->PowerType)) < uint32(cost))
            continue;

        if (Lands(bot, target, info, interrupt))
            return stopper.spell;
    }
    return nullptr;
}
}  // namespace

bool Naxx40SpiderTrashChooseTargetAction::Execute(Event /*event*/)
{
    if (!SpiderTrash40::IsFight(bot))
        return false;

    Unit* best = nullptr;
    SpiderTrash40::Rank bestRank = SpiderTrash40::RANK_NONE;
    float bestDistance = 0.0f;
    for (ObjectGuid const guid : AI_VALUE(GuidVector, "attackers"))
    {
        Unit* unit = botAI->GetUnit(guid);
        SpiderTrash40::Rank const rank = SpiderTrash40::RankOf(bot, unit);
        if (rank == SpiderTrash40::RANK_NONE || rank > bestRank)
            continue;

        float const distance = bot->GetExactDist(unit);
        if (rank == bestRank && distance >= bestDistance)
            continue;

        if (!SpiderTrash40::CanEngage(bot, unit))
            continue;

        best = unit;
        bestRank = rank;
        bestDistance = distance;
    }

    if (!best || AI_VALUE(Unit*, "current target") == best)
        return false;

    return Attack(best);
}

bool Naxx40InterruptSpiderAcolyteAction::Execute(Event /*event*/)
{
    if (!SpiderTrash40::IsFight(bot))
        return false;

    // Arcane Explosion first (it hits the melee and the tank), then the nearest Shadow Bolt Volley.
    Unit* caster = nullptr;
    char const* with = nullptr;
    bool arcaneExplosion = false;
    float nearest = 0.0f;
    for (ObjectGuid const guid : AI_VALUE(GuidVector, "attackers"))
    {
        if (guid.GetEntry() != SpiderTrash40::NPC_NAXXRAMAS_ACOLYTE)
            continue;

        Unit* unit = botAI->GetUnit(guid);
        SpellInfo const* cast = SpiderTrash40::AcolyteCast(unit);
        if (!cast)
            continue;

        bool const explosion = cast->Id == SpiderTrash40::SPELL_ARCANE_EXPLOSION;
        float const distance = bot->GetExactDist(unit);
        if (caster && ((arcaneExplosion && !explosion) || (arcaneExplosion == explosion && distance >= nearest)))
            continue;

        // A tank only stops what it holds: it would turn its back on its own target.
        if ((PlayerbotAI::IsTank(bot) && unit->GetVictim() != bot) || !SpiderTrash40::CanEngage(bot, unit) ||
            InterruptJustSent(unit))
            continue;

        char const* ready = Interruptible(cast) ? FirstReady(botAI, bot, unit, Interrupts, true) : nullptr;
        if (!ready && explosion)
            ready = FirstReady(botAI, bot, unit, CastStoppers, false);
        if (!ready)
            continue;

        caster = unit;
        with = ready;
        arcaneExplosion = explosion;
        nearest = distance;
    }

    if (!caster || !botAI->CastSpell(with, caster))
        return false;

    InterruptSent(caster);
    return true;
}
