/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NaxxActions.h"
#include "Group.h"
#include "ObjectGuid.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "SharedDefines.h"
#include "Spell.h"

#include <algorithm>
#include <cmath>

namespace
{
constexpr uint32 SPELL_UNDERSTUDY_TAUNT = 29060;
constexpr uint32 SPELL_BONE_BARRIER     = 29061;
constexpr uint32 SPELL_BLOOD_STRIKE     = 61696;

constexpr int32 TauntOverlapMs = 2000;        // the next taunt lands before the current one runs out
constexpr int32 RefreshBelowMs = 25000;       // Mind Control left when a priest renews it early
constexpr int32 RefreshPartnerHoldMs = 6000;  // the partner's taunt must cover the 3 s recast
constexpr float HealRange = 38.0f;
constexpr uint8 AvoidDirections = 12;

// Lower is better: control that outlasts the taunt matters most, then not taunting twice in a row.
uint8 TauntRank(Unit* understudy, ObjectGuid holder)
{
    uint8 rank = 0;
    Aura* control = understudy->GetAura(Razuvious40::SpellMindControl);
    if (!control || control->GetDuration() < int32(Razuvious40::TauntDurationMs) + 1000)
        rank += 2;
    if (understudy->GetGUID() == holder)
        rank += 1;
    return rank;
}

bool IsTankedBy(Unit* unit)
{
    Unit* victim = unit->GetVictim();
    Player* player = victim ? victim->ToPlayer() : nullptr;
    return player && PlayerbotAI::IsTank(player);
}
}  // namespace

bool RazuviousUseObedienceCrystalAction::Execute(Event /*event*/)
{
    if (!helper.UpdateBossAI())
        return false;

    // bot->GetCharm
    if (Unit* charm = bot->GetCharm())
    {
        Unit* target = AI_VALUE2(Unit*, "find target", "instructor razuvious");
        if (!target)
            return false;

        if (charm->GetMotionMaster()->GetMotionSlotType(MOTION_SLOT_ACTIVE) == NULL_MOTION_TYPE)
        {
            charm->GetMotionMaster()->Clear();
            charm->GetMotionMaster()->MoveChase(target);
            charm->GetAI()->AttackStart(target);
        }
        Aura* forceObedience = botAI->GetAura("force obedience", charm);
        uint32 duration_time;
        if (!forceObedience)
        {
            forceObedience = botAI->GetAura("mind control", charm);
            duration_time = 60000;
        }
        else
            duration_time = 90000;

        if (!forceObedience)
            return false;

        if (charm->GetDistance(target) <= 0.51f)
        {
            // taunt
            bool tauntUseful = true;
            if (forceObedience->GetDuration() <= int32(duration_time - 5000))
            {
                Unit* victim = target->GetVictim();
                if (victim && victim->HasAura(SPELL_BONE_BARRIER))
                    tauntUseful = false;

                if (forceObedience->GetDuration() <= 3000)
                    tauntUseful = false;

            }
            if (forceObedience->GetDuration() >= int32(duration_time - 500))
                tauntUseful = false;

            if (tauntUseful && !charm->HasSpellCooldown(29060))
            {
                // shield
                if (!charm->HasSpellCooldown(SPELL_BONE_BARRIER))
                {
                    charm->CastSpell(charm, SPELL_BONE_BARRIER, true);
                    charm->AddSpellCooldown(SPELL_BONE_BARRIER, 0, 30 * IN_MILLISECONDS);
                }
                charm->CastSpell(target, SPELL_UNDERSTUDY_TAUNT, true);
                charm->AddSpellCooldown(SPELL_UNDERSTUDY_TAUNT, 0, 20 * IN_MILLISECONDS);
            }
            // strike
            if (!charm->HasSpellCooldown(SPELL_BLOOD_STRIKE))
            {
                charm->CastSpell(target, SPELL_BLOOD_STRIKE, true);
                charm->AddSpellCooldown(SPELL_BLOOD_STRIKE, 0, 4 * IN_MILLISECONDS);
            }
        }
    }
    else
    {
        Difficulty diff = bot->GetRaidDifficulty();
        if (diff == RAID_DIFFICULTY_10MAN_NORMAL)
        {
            GuidVector npcs = AI_VALUE(GuidVector, "nearest npcs");
            for (auto i = npcs.begin(); i != npcs.end(); i++)
            {
                Creature* unit = botAI->GetCreature(*i);
                if (!unit)
                    continue;

                if (PlayerbotAI::IsMainTank(bot) && unit->GetSpawnId() != 128352)
                    continue;

                if (!PlayerbotAI::IsMainTank(bot) && unit->GetSpawnId() != 128353)
                    continue;

                if (MoveTo(unit, 0.0f, MovementPriority::MOVEMENT_COMBAT))
                    return true;

                Creature* creature = bot->GetNPCIfCanInteractWith(*i, UNIT_NPC_FLAG_SPELLCLICK);
                if (!creature)
                    continue;

                creature->HandleSpellClick(bot);
                return true;
            }
        }
        else
        {
            GuidVector attackers = context->GetValue<GuidVector>("attackers")->Get();
            Unit* target = nullptr;
            for (auto i = attackers.begin(); i != attackers.end(); ++i)
            {
                Unit* unit = botAI->GetUnit(*i);
                if (!unit)
                    continue;
                if (botAI->EqualLowercaseName(unit->GetName(), "death knight understudy"))
                {
                    target = unit;
                    break;
                }
            }
            if (target)
            {
                if (bot->GetDistance2d(target) > sPlayerbotAIConfig.SpellDistance)
                    return MoveNear(target, sPlayerbotAIConfig.SpellDistance, MovementPriority::MOVEMENT_COMBAT);
                else
                    return botAI->CastSpell("mind control", target);
            }
        }
    }
    return false;
}

bool RazuviousTargetAction::Execute(Event /*event*/)
{
    if (!helper.UpdateBossAI())
        return false;

    Unit* razuvious = AI_VALUE2(Unit*, "find target", "instructor razuvious");
    Unit* understudy = AI_VALUE2(Unit*, "find target", "death knight understudy");
    Unit* target = nullptr;
    if (PlayerbotAI::IsTank(bot))
        target = understudy;
    else
        target = razuvious;

    if (AI_VALUE(Unit*, "current target") == target)
        return false;

    return Attack(target);
}

bool Razuvious40MindControlAction::Execute(Event /*event*/)
{
    Unit* razuvious = AI_VALUE2(Unit*, "find target", "instructor razuvious");
    if (!razuvious)
        return false;

    Unit* charm = bot->GetCharm();
    if (Razuvious40::IsMindControlled(charm))
        return ControlUnderstudy(charm, razuvious);

    if (Spell* channel = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
    {
        if (channel->GetSpellInfo()->Id == Razuvious40::SpellMindControl)
            return false;
        bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
        return true;
    }

    Unit* understudy = FindFreeUnderstudy();
    if (!understudy)
        return false;

    if (bot->GetExactDist2d(understudy) > Razuvious40::MindControlRange || !bot->IsWithinLOSInMap(understudy))
        return MoveNear(understudy, Razuvious40::MindControlRange - 3.0f, MovementPriority::MOVEMENT_COMBAT);

    return botAI->CastSpell("mind control", understudy);
}

Unit* Razuvious40MindControlAction::FindFreeUnderstudy()
{
    std::vector<Unit*> candidates;
    for (ObjectGuid const guid : AI_VALUE(GuidVector, "attackers"))
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!Razuvious40::IsUnderstudy(unit) || unit->IsCharmed())
            continue;
        if (guid == _lastUnderstudy)
            return unit;
        candidates.push_back(unit);
    }
    if (candidates.empty())
        return nullptr;

    // Each roster priest takes its own slot, so two priests never cast at the same Understudy.
    std::sort(candidates.begin(), candidates.end(), [](Unit* a, Unit* b) { return a->GetGUID() < b->GetGUID(); });
    std::vector<ObjectGuid> const& priests = _roster.Get(bot);
    auto const self = std::find(priests.begin(), priests.end(), bot->GetGUID());
    size_t const slot = self == priests.end() ? 0 : static_cast<size_t>(self - priests.begin());
    return candidates[std::min(slot, candidates.size() - 1)];
}

bool Razuvious40MindControlAction::ControlUnderstudy(Unit* understudy, Unit* razuvious)
{
    _lastUnderstudy = understudy->GetGUID();
    Aura* control = understudy->GetAura(Razuvious40::SpellMindControl, bot->GetGUID());
    int32 const controlLeft = control ? control->GetDuration() : 0;

    Unit* partner = nullptr;
    for (Unit* other : _roster.Controlled(bot))
    {
        if (other != understudy)
            partner = other;
    }

    Unit* victim = razuvious->GetVictim();
    Aura* taunt = razuvious->GetAura(Razuvious40::SpellTaunt);
    ObjectGuid const holder = taunt ? taunt->GetCasterGUID() : ObjectGuid::Empty;

    // Renew early while the partner holds him, so the control never ends with Razuvious on this Understudy.
    if (partner && victim == partner && holder == partner->GetGUID() && controlLeft < RefreshBelowMs &&
        taunt->GetDuration() >= RefreshPartnerHoldMs)
    {
        bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
        return true;
    }

    if (understudy->GetVictim() != razuvious)
    {
        understudy->Attack(razuvious, true);
        understudy->GetMotionMaster()->MoveChase(razuvious);
        return true;
    }

    if (!understudy->IsWithinMeleeRange(razuvious))
    {
        if (understudy->GetMotionMaster()->GetCurrentMovementGeneratorType() != CHASE_MOTION_TYPE)
            understudy->GetMotionMaster()->MoveChase(razuvious);
        return false;
    }

    bool const tauntDue = !taunt || taunt->GetDuration() <= TauntOverlapMs;
    if (tauntDue && Razuvious40::CanTauntNow(understudy, razuvious))
    {
        bool partnerFirst = false;
        if (Razuvious40::CanTauntNow(partner, razuvious))
        {
            uint8 const rank = TauntRank(understudy, holder);
            uint8 const partnerRank = TauntRank(partner, holder);
            partnerFirst = partnerRank < rank || (partnerRank == rank && partner->GetGUID() < understudy->GetGUID());
        }

        if (!partnerFirst)
        {
            if (!understudy->HasSpellCooldown(Razuvious40::SpellBoneBarrier))
            {
                understudy->CastSpell(understudy, Razuvious40::SpellBoneBarrier, true);
                understudy->AddSpellCooldown(Razuvious40::SpellBoneBarrier, 0, Razuvious40::BoneBarrierCooldownMs);
            }
            understudy->CastSpell(razuvious, Razuvious40::SpellTaunt, true);
            understudy->AddSpellCooldown(Razuvious40::SpellTaunt, 0, Razuvious40::TauntCooldownMs);
            return true;
        }
    }

    if (victim == understudy && !understudy->HasAura(Razuvious40::SpellBoneBarrier) &&
        !understudy->HasSpellCooldown(Razuvious40::SpellBoneBarrier))
    {
        understudy->CastSpell(understudy, Razuvious40::SpellBoneBarrier, true);
        understudy->AddSpellCooldown(Razuvious40::SpellBoneBarrier, 0, Razuvious40::BoneBarrierCooldownMs);
        return true;
    }
    return false;
}

bool Razuvious40ChooseTargetAction::Execute(Event /*event*/)
{
    Unit* razuvious = AI_VALUE2(Unit*, "find target", "instructor razuvious");
    if (!razuvious)
        return false;

    Unit* target = nullptr;
    if (PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsMainTank(bot))
    {
        std::vector<Unit*> spares;
        for (ObjectGuid const guid : AI_VALUE(GuidVector, "attackers"))
        {
            Unit* unit = botAI->GetUnit(guid);
            if (Razuvious40::IsUnderstudy(unit) && !unit->IsCharmed())
                spares.push_back(unit);
        }
        std::sort(spares.begin(), spares.end(), [](Unit* a, Unit* b) { return a->GetGUID() < b->GetGUID(); });

        int32 const slot = GetAssistTankSlot(bot, static_cast<uint8>(spares.size()));
        if (slot >= 0)
            target = spares[slot];
        else
        {
            for (Unit* spare : spares)
            {
                if (!IsTankedBy(spare) && (!target || bot->GetExactDist2d(spare) < bot->GetExactDist2d(target)))
                    target = spare;
            }
        }
        // Nothing to hold: stand by on Razuvious like the main tank; only the main tank may taunt him.
        if (!target)
            target = razuvious;
    }
    else if (PlayerbotAI::IsMainTank(bot) || Razuvious40::IsHeld(razuvious))
        target = razuvious;

    if (!target || AI_VALUE(Unit*, "current target") == target)
        return false;

    return Attack(target);
}

bool Razuvious40HoldAttackAction::Execute(Event /*event*/)
{
    Unit* razuvious = AI_VALUE2(Unit*, "find target", "instructor razuvious");
    if (!razuvious)
        return false;

    bool stopped = false;
    if (bot->GetVictim() == razuvious)
    {
        bot->AttackStop();
        stopped = true;
    }

    Spell* spell = bot->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    if (!spell)
        spell = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    if (spell && spell->m_targets.GetUnitTarget() == razuvious)
    {
        bot->CastStop();
        stopped = true;
    }
    return stopped;
}

bool Razuvious40AvoidManaBurnAction::Execute(Event /*event*/)
{
    Unit* razuvious = AI_VALUE2(Unit*, "find target", "instructor razuvious");
    if (!razuvious)
        return false;

    std::vector<Player*> tanks;
    if (Group* group = bot->GetGroup())
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (member && member->IsAlive() && member->IsInMap(bot) && PlayerbotAI::IsTank(member))
                tanks.push_back(member);
        }
    }

    float const distance = Razuvious40::ManaBurnSafeDistance(razuvious) + 1.0f;
    float const startAngle = razuvious->GetAngle(bot);
    bool found = false;
    uint32 bestInRange = 0;
    float bestTravel = 0.0f;
    float bestX = 0.0f;
    float bestY = 0.0f;
    float bestZ = 0.0f;
    for (uint8 step = 0; step < AvoidDirections; ++step)
    {
        float const angle = startAngle + step * 2.0f * static_cast<float>(M_PI) / AvoidDirections;
        float x = razuvious->GetPositionX() + std::cos(angle) * distance;
        float y = razuvious->GetPositionY() + std::sin(angle) * distance;
        float z = bot->GetPositionZ();
        if (!bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                            bot->GetPositionZ(), x, y, z))
            continue;
        if (razuvious->GetExactDist2d(x, y) < distance - 1.0f)
            continue;

        uint32 inRange = 0;
        for (Player* tank : tanks)
        {
            if (tank->GetExactDist2d(x, y) <= HealRange)
                ++inRange;
        }
        float const travel = bot->GetExactDist2d(x, y);
        if (!found || inRange > bestInRange || (inRange == bestInRange && travel < bestTravel))
        {
            found = true;
            bestInRange = inRange;
            bestTravel = travel;
            bestX = x;
            bestY = y;
            bestZ = z;
        }
    }
    if (!found)
        return false;

    return MoveTo(bot->GetMapId(), bestX, bestY, bestZ, false, false, false, false, MovementPriority::MOVEMENT_COMBAT);
}
