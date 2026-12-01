/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NaxxMultipliers.h"

#include "ChooseTargetActions.h"
#include "DKActions.h"
#include "DruidActions.h"
#include "DruidBearActions.h"
#include "DruidCatActions.h"
#include "DruidShapeshiftActions.h"
#include "EncounterHelpers.h"
#include "FollowActions.h"
#include "FourHorsemen40Helper.h"
#include "FourHorsemen40Opening.h"
#include "GenericSpellActions.h"
#include "HunterActions.h"
#include "MageActions.h"
#include "MovementActions.h"
#include "NaxxActions.h"
#include "NaxxSpellIds.h"
#include "PaladinActions.h"
#include "PetsAction.h"
#include "PriestActions.h"
#include "ReachTargetActions.h"
#include "RogueActions.h"
#include "ScriptedCreature.h"
#include "ShamanActions.h"
#include "Spell.h"
#include "UseMeetingStoneAction.h"
#include "WarriorActions.h"
#include "WipeAction.h"

namespace
{

// Damage that also lands on units around the target. Heals with area threat do not count.
bool IsAreaDamageAction(Action* action)
{
    if (dynamic_cast<CastHealingSpellAction*>(action))
        return false;

    return action->getThreatType() == Action::ActionThreatType::Aoe || dynamic_cast<DpsAoeAction*>(action) ||
           dynamic_cast<CastConsecrationAction*>(action) || dynamic_cast<CastHolyWrathAction*>(action) ||
           dynamic_cast<CastWhirlwindAction*>(action) || dynamic_cast<CastCleaveAction*>(action) ||
           dynamic_cast<CastThunderClapAction*>(action) || dynamic_cast<CastThunderClapSnareAction*>(action) ||
           dynamic_cast<CastSweepingStrikesAction*>(action) || dynamic_cast<CastSwipeBearAction*>(action) ||
           dynamic_cast<CastSwipeCatAction*>(action) || dynamic_cast<CastMultiShotAction*>(action) ||
           dynamic_cast<CastExplosiveTrapAction*>(action) || dynamic_cast<CastMagmaTotemAction*>(action) ||
           dynamic_cast<CastFireNovaAction*>(action) || dynamic_cast<CastChainLightningAction*>(action) ||
           dynamic_cast<CastHolyNovaAction*>(action);
}

bool IsTauntSpell(std::string const& spell)
{
    for (char const* taunt : {"taunt", "growl", "hand of reckoning", "dark command", "righteous defense",
                              "mocking blow", "challenging shout", "challenging roar"})
    {
        if (spell == taunt)
            return true;
    }
    return false;
}

}  // namespace

float Patchwerk40Multiplier::GetValue(Action* action)
{
    if (!Patchwerk40::IsActive(bot))
        return 1.0f;

    auto* spellAction = dynamic_cast<CastSpellAction*>(action);
    // "patchwerk 40 soak" keeps the soakers on him; the tanks keep the top threat spots without taunting.
    if (PlayerbotAI::IsTank(bot))
    {
        bool const soakerAction =
            dynamic_cast<TankAssistAction*>(action) || (spellAction && IsTauntSpell(spellAction->getSpell()));
        return soakerAction && Patchwerk40::IsSoaker(bot) ? 0.0f : 1.0f;
    }

    if (!Patchwerk40::IsMeleeDps(bot) || dynamic_cast<Patchwerk40StepOutAction*>(action))
        return 1.0f;

    bool const moves = dynamic_cast<MovementAction*>(action) || dynamic_cast<CastReachTargetSpellAction*>(action);
    if (!moves && !spellAction && !dynamic_cast<AttackAction*>(action))
        return 1.0f;

    Unit* patchwerk = AI_VALUE2(Unit*, "find target", "patchwerk");
    if (!patchwerk || !_gate.MustStayOut(bot, patchwerk))
        return 1.0f;

    if (spellAction && !moves)
        return action->GetTarget() == patchwerk ? 0.0f : 1.0f;

    return 0.0f;
}

float GrobbulusMultiplier::GetValue(Action* action)
{
    Unit* boss = AI_VALUE2(Unit*, "find target", "grobbulus");
    if (!boss)
        return 1.0f;

    if (dynamic_cast<AvoidAoeAction*>(action))
        return PlayerbotAI::IsMainTank(bot) ? 0.0f : 1.0f;

    if (dynamic_cast<CombatFormationMoveAction*>(action))
        return 0.0f;

    if (!IsNaxx40(bot))
        return 1.0f;

    // The ranged gather at the center unless Slime Spray would reach them there.
    if (dynamic_cast<GrobbulusMoveCenterAction*>(action))
    {
        Position const center(Grobbulus40::CenterX, Grobbulus40::CenterY, bot->GetPositionZ());
        return Grobbulus40::InSprayPath(boss, center) ? 0.0f : 1.0f;
    }

    // A dispelled Mutating Injection explodes at once, wherever its target stands.
    if (dynamic_cast<CurePartyMemberAction*>(action) || dynamic_cast<CastCureSpellAction*>(action))
    {
        Unit* target = action->GetTarget();
        return target && target->HasAura(Grobbulus40::SpellMutatingInjection) ? 0.0f : 1.0f;
    }

    return 1.0f;
}

float Grobbulus40CloudMultiplier::GetValue(Action* action)
{
    if (!dynamic_cast<MovementAction*>(action) || dynamic_cast<Grobbulus40LeaveCloudAction*>(action))
        return 1.0f;

    std::vector<Grobbulus40::Cloud> const* clouds = Grobbulus40::ObserveClouds(bot);
    if (!clouds || clouds->empty())
        return 1.0f;

    G3D::Vector3 const start(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
    if (Grobbulus40::DeepestCloud(start, *clouds))
        return 0.0f;

    if (dynamic_cast<GrobbulusMoveCenterAction*>(action))
    {
        G3D::Vector3 const center(Grobbulus40::CenterX, Grobbulus40::CenterY, start.z);
        return Grobbulus40::SegmentEntersCloud(start, center, *clouds) ? 0.0f : 1.0f;
    }

    if (dynamic_cast<ReachMeleeAction*>(action))
    {
        Unit* target = AI_VALUE(Unit*, "current target");
        if (!target)
            return 1.0f;

        G3D::Vector3 const toward = G3D::Vector3(target->GetPositionX(), target->GetPositionY(),
                                                 target->GetPositionZ()) - start;
        float const distance = toward.length();
        float const range = sPlayerbotAIConfig.MeleeDistance + bot->GetCombatReach() + target->GetCombatReach();
        if (distance > range &&
            Grobbulus40::SegmentEntersCloud(start, start + toward * (1.0f - range / distance), *clouds))
            return 0.0f;
    }
    return 1.0f;
}

float HeiganDanceMultiplier::GetValue(Action* action)
{
    // Cheap action-type checks first; the encounter state is only looked up for actions we may have to block.
    if (dynamic_cast<HeiganDanceAction*>(action) || dynamic_cast<CurePartyMemberAction*>(action) ||
        dynamic_cast<WipeAction*>(action))
        return 1.0f;

    bool repositions = dynamic_cast<CombatFormationMoveAction*>(action) || dynamic_cast<FleeAction*>(action) ||
                       dynamic_cast<CastDisengageAction*>(action) || dynamic_cast<CastBlinkBackAction*>(action);
    bool moves = dynamic_cast<MovementAction*>(action) || dynamic_cast<CastReachTargetSpellAction*>(action);
    auto* spellAction = dynamic_cast<CastSpellAction*>(action);
    bool timedCast = spellAction && !dynamic_cast<CastMeleeSpellAction*>(action);
    if (!repositions && !moves && !timedCast)
        return 1.0f;

    if (!helper.UpdateBossAI())
        return 1.0f;

    // Generic repositioning must never pull a bot off its safe spot or off the platform.
    if (repositions)
        return 0.0f;

    // Ranged bots on the platform during the slow dance are free to act as usual.
    if (!helper.ShouldDance())
        return 1.0f;

    // Dancing: only the dance moves us (charge/intercept/feral charge included - during the fast dance the boss
    // stands in his Plague Cloud). Everything that is not a cast is fine (target selection, facing, ...).
    if (moves)
        return 0.0f;

    // Casts are allowed while standing on the safe spot with enough time left before the next eruption.
    uint32 spellId = AI_VALUE2(uint32, "spell id", spellAction->getSpell());
    SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
    if (!spellInfo)
        return 1.0f;

    uint32 castTime = spellInfo->CalcCastTime(bot);
    if (spellInfo->IsChanneled())
    {
        int32 duration = spellInfo->GetDuration();
        if (duration > 0)
            castTime += uint32(duration);
    }
    if (castTime == 0)
        return 1.0f;

    return helper.CanStandStillFor(castTime + 500) ? 1.0f : 0.0f;
}

float Heigan40TunnelMultiplier::GetValue(Action* action)
{
    if (!Heigan40::IsTrapped(bot) || dynamic_cast<Heigan40TunnelHoldAction*>(action) ||
        dynamic_cast<Heigan40TunnelAttackAction*>(action))
        return 1.0f;

    // Nothing beyond the hold spot: Heigan, the raid, the Eye Stalks and the Maggots all lie back up the tunnel.
    Unit* target = action->GetTarget();
    bool const nearHold = Heigan40::IsNearHold(target, Heigan40::FightRadius);
    if (target && target != bot && bot->IsHostileTo(target) && !nearHold)
        return 0.0f;

    // Picking a target does not move the bot; reaching one does.
    if (dynamic_cast<AttackAction*>(action) || (nearHold && dynamic_cast<ReachTargetAction*>(action)))
        return 1.0f;

    return dynamic_cast<MovementAction*>(action) ? 0.0f : 1.0f;
}

float LoathebGenericMultiplier::GetValue(Action* action)
{
    Unit* boss = AI_VALUE2(Unit*, "find target", "loatheb");
    if (!boss)
        return 1.0f;

    context->GetValue<bool>("neglect threat")->Set(true);
    if (botAI->GetState() == BOT_STATE_COMBAT &&
        (dynamic_cast<DpsAssistAction*>(action) || dynamic_cast<TankAssistAction*>(action) ||
         dynamic_cast<CastDebuffSpellOnAttackerAction*>(action) || dynamic_cast<FleeAction*>(action) ||
         dynamic_cast<CombatFormationMoveAction*>(action)))
    {
        return 0.0f;
    }

    if (IsNaxx40(bot))
        return GetValue40(action);

    if (!dynamic_cast<CastHealingSpellAction*>(action))
        return 1.0f;

    Aura* aura = NaxxSpellIds::GetAnyAura(bot, {NaxxSpellIds::NecroticAura10});
    if (!aura)
    {
        // Fallback to name for custom spell data.
        aura = botAI->GetAura("necrotic aura", bot);
    }
    if (!aura || aura->GetDuration() <= 1500)
        return 1.0f;

    return 0.0f;
}

float LoathebGenericMultiplier::GetValue40(Action* action)
{
    auto* spellAction = dynamic_cast<CastSpellAction*>(action);
    if (!spellAction || !LoathebBossHelper::HasCorruptedMind(bot))
        return 1.0f;

    if (dynamic_cast<CastHealingSpellAction*>(action))
    {
        if (LoathebBossHelper::HasHealLockout(bot) || !LoathebBossHelper::IsBigHeal(spellAction->getSpell()))
            return 0.0f;

        // Inevitable Doom lands 10s after it is cast: keep the one heal for after the hit unless someone is dying.
        if (bot->HasAura(NaxxSpellIds::InevitableDoom40))
        {
            Unit* target = action->GetTarget();
            if (!target || target->GetHealthPct() > LoathebBossHelper::DoomEmergencyHealthPct)
                return 0.0f;
        }
        return 1.0f;
    }

    // Any positive spell procs the lockout too (and refreshes it), so a healer casts nothing helpful but its heal.
    if (!PlayerbotAI::IsHeal(bot))
        return 1.0f;

    uint32 spellId = AI_VALUE2(uint32, "spell id", spellAction->getSpell());
    SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
    if (spellInfo && spellInfo->IsPositive())
        return 0.0f;

    return 1.0f;
}

float ThaddiusGenericMultiplier::GetValue(Action* action)
{
    if (!helper.UpdateBossAI())
        return 1.0f;

    if (dynamic_cast<CombatFormationMoveAction*>(action))
        return 0.0f;
    // pet phase
    if (helper.IsPhasePet() &&
        (dynamic_cast<DpsAssistAction*>(action) || dynamic_cast<TankAssistAction*>(action) ||
         dynamic_cast<CastDebuffSpellOnAttackerAction*>(action) ||
         dynamic_cast<ReachPartyMemberToHealAction*>(action) || dynamic_cast<BuffOnMainTankAction*>(action)))
    {
        return 0.0f;
    }
    if (IsNaxx40(bot))
        return GetValue40(action);

    // die at the same time
    Unit* target = AI_VALUE(Unit*, "current target");
    Unit* feugen = AI_VALUE2(Unit*, "find target", "feugen");
    Unit* stalagg = AI_VALUE2(Unit*, "find target", "stalagg");
    if (helper.IsPhasePet() && target && feugen && stalagg && target->GetHealthPct() <= 40 &&
        (feugen->GetHealthPct() >= target->GetHealthPct() + 3 || stalagg->GetHealthPct() >= target->GetHealthPct() + 3))
    {
        if (dynamic_cast<CastSpellAction*>(action) && !dynamic_cast<CastHealingSpellAction*>(action))
            return 0.0f;
    }
    // magnetic pull
    // uint32 curr_timer = eventMap->GetTimer();
    // // if (curr_phase == 2 && bot->GetPositionZ() > 312.5f && dynamic_cast<MovementAction*>(action))
    // {
    // if (curr_phase == 2 && (curr_timer % 20000 >= 18000 || curr_timer % 20000 <= 2000) &&
    // dynamic_cast<MovementAction*>(action))
    // {
    //     // MotionMaster *mm = bot->GetMotionMaster();
    //     // mm->Clear();
    //     return 0.0f;
    // }
    // thaddius phase
    // if (curr_phase == 8 && dynamic_cast<FleeAction*>(action))
    // {
    //         return 0.0f;
    // }
    return 1.0f;
}

float ThaddiusGenericMultiplier::GetValue40(Action* action)
{
    if (helper.IsPhasePet())
    {
        if (dynamic_cast<ThaddiusAttackNearestPetAction*>(action) || dynamic_cast<Thaddius40StopDamageAction*>(action))
            return 1.0f;

        bool const petAttack = dynamic_cast<PetAttackAction*>(action) != nullptr;
        if (!petAttack && !EncounterHelpers::IsDpsHoldCandidate(bot, action))
            return 1.0f;

        // A tank keeps its taunt: "thaddius phase pet lose aggro" already skips the Magnetic Pull swap.
        if (EncounterHelpers::IsTauntAction(bot, action) && !ThaddiusBossHelper::InMagneticPull(bot))
            return 1.0f;

        Unit* target = AI_VALUE(Unit*, "current target");
        if (!ThaddiusBossHelper::InMagneticPull(bot) && !helper.Naxx40HoldOnAdd(target))
            return 1.0f;
        return petAttack ? 0.0f : EncounterHelpers::GetDpsHoldValue(bot, action);
    }

    if (!helper.IsPhaseThaddius())
        return 1.0f;

    // Killing Spree teleports the rogue past its charge spot.
    if (dynamic_cast<CastKillingSpreeAction*>(action))
        return 0.0f;

    // Only "thaddius move polarity" places the raid; the main tank still walks in to pick Thaddius up.
    if (dynamic_cast<MovementAction*>(action) && !dynamic_cast<AttackAction*>(action) &&
        !dynamic_cast<ThaddiusMovePolarityAction*>(action) &&
        !(PlayerbotAI::IsMainTank(bot) && dynamic_cast<ReachMeleeAction*>(action)))
        return 0.0f;

    // After a Polarity Shift, reach the new side first: until then the bot stands in the other charge.
    if (helper.Naxx40TravellingToCharge() &&
        (dynamic_cast<AttackAction*>(action) || dynamic_cast<CastSpellAction*>(action)))
        return 0.0f;

    return 1.0f;
}

float SapphironGenericMultiplier::GetValue(Action* action)
{
    if (!helper.UpdateBossAI())
        return 1.0f;

    if (dynamic_cast<CastDeathGripAction*>(action) || dynamic_cast<CombatFormationMoveAction*>(action))
        return 0.0f;

    // Naxx 40: in the air only the flight position and the Blizzard escape move anyone.
    if (IsNaxx40(bot))
        return helper.IsPhaseFlight() && dynamic_cast<MovementAction*>(action) &&
                       !dynamic_cast<SapphironFlightPositionAction*>(action) &&
                       !dynamic_cast<Sapphiron40LeaveBlizzardAction*>(action)
                   ? 0.0f
                   : 1.0f;

    // Until Frost Breath lands, nothing else may walk a bot out from behind its ice block.
    if (dynamic_cast<MovementAction*>(action) && !dynamic_cast<SapphironFlightPositionAction*>(action) &&
        helper.InIceboltWindow())
        return 0.0f;

    return 1.0f;
}

float InstructorRazuviousGenericMultiplier::GetValue(Action* action)
{
    if (IsNaxx40(bot) || !helper.UpdateBossAI())
        return 1.0f;

    context->GetValue<bool>("neglect threat")->Set(true);
    if (botAI->GetState() == BOT_STATE_COMBAT &&
        (dynamic_cast<DpsAssistAction*>(action) || dynamic_cast<TankAssistAction*>(action) ||
         dynamic_cast<CastTauntAction*>(action) || dynamic_cast<CastDarkCommandAction*>(action) ||
         dynamic_cast<CastHandOfReckoningAction*>(action) || dynamic_cast<CastGrowlAction*>(action)))
    {
        return 0.0f;
    }
    return 1.0f;
}

float Razuvious40Multiplier::GetValue(Action* action)
{
    if (!Razuvious40::IsActive(bot))
        return 1.0f;

    // "razuvious 40 choose target" picks the targets.
    if (dynamic_cast<DpsAssistAction*>(action) || dynamic_cast<TankAssistAction*>(action))
        return 0.0f;

    // Moving or casting anything else ends the Mind Control channel.
    if (bot->getClass() == CLASS_PRIEST && Razuvious40::IsMindControlled(bot->GetCharm()) && _roster.IsPriest(bot))
        return dynamic_cast<Razuvious40MindControlAction*>(action) ? 1.0f : 0.0f;

    if (PlayerbotAI::IsHeal(bot) && dynamic_cast<CombatFormationMoveAction*>(action))
        return 0.0f;

    // Area damage pulls the spare Understudies off their tanks.
    if (!PlayerbotAI::IsTank(bot) && IsAreaDamageAction(action))
        return 0.0f;

    auto* spellAction = dynamic_cast<CastSpellAction*>(action);
    if (!spellAction && !dynamic_cast<AttackAction*>(action))
        return 1.0f;

    Unit* razuvious = AI_VALUE2(Unit*, "find target", "instructor razuvious");
    if (!razuvious)
        return 1.0f;

    if (spellAction)
    {
        std::string const& spell = spellAction->getSpell();
        // An area taunt pulls him off the Understudy that holds him.
        if (spell == "challenging shout" || spell == "challenging roar")
            return 0.0f;
        if ((IsTauntSpell(spell) || spell == "death grip") && action->GetTarget() == razuvious)
        {
            bool const backstop = PlayerbotAI::IsMainTank(bot) && !Razuvious40::IsHeld(razuvious) &&
                                  !_roster.AnyCanTaunt(bot, razuvious);
            return backstop ? 1.0f : 0.0f;
        }
    }

    if (PlayerbotAI::IsTank(bot) || action->GetTarget() != razuvious)
        return 1.0f;

    return Razuvious40::IsHeld(razuvious) ? 1.0f : 0.0f;
}

float KelthuzadGenericMultiplier::GetValue(Action* action)
{
    if (!helper.UpdateBossAI())
        return 1.0f;

    if ((dynamic_cast<DpsAssistAction*>(action) || dynamic_cast<TankAssistAction*>(action) ||
         dynamic_cast<CastDebuffSpellOnAttackerAction*>(action) || dynamic_cast<FleeAction*>(action)))
    {
        return 0.0f;
    }
    // "kel'thuzad 40 shackle" owns the Guardians: a priest holds one Shackle, so a stray cast frees its own Guardian.
    if (IsNaxx40(bot) && dynamic_cast<CastShackleUndeadAction*>(action))
        return 0.0f;
    // While Detonate Mana counts down, nothing walks the bot back into the raid. On Naxx 40 "kel'thuzad position"
    // only steps the carrier out of a Shadow Fissure.
    if (bot->HasAura(NaxxSpellIds::DetonateMana) && dynamic_cast<MovementAction*>(action) &&
        !dynamic_cast<KelthuzadDetonateManaAction*>(action) && !dynamic_cast<AvoidAoeAction*>(action) &&
        !(IsNaxx40(bot) && dynamic_cast<KelthuzadPositionAction*>(action)))
        return 0.0f;

    if (helper.IsPhaseOne())
    {
        if (dynamic_cast<CastTotemAction*>(action) || dynamic_cast<CastShadowfiendAction*>(action) ||
            dynamic_cast<CastRaiseDeadAction*>(action) || dynamic_cast<CastFeignDeathAction*>(action) ||
            dynamic_cast<CastInvisibilityAction*>(action) || dynamic_cast<CastVanishAction*>(action) ||
            dynamic_cast<PetAttackAction*>(action))
        {
            return 0.0f;
        }

        // Charging or walking to an add outside the Naxx 40 hold brings its alcove pack along.
        if (IsNaxx40(bot) &&
            (dynamic_cast<ReachTargetAction*>(action) || dynamic_cast<CastReachTargetSpellAction*>(action)))
        {
            Unit* target = action->GetTarget();
            if (target && !helper.IsInsideNaxx40Hold(target))
                return 0.0f;
        }
    }
    if (helper.IsPhaseTwo())
    {
        if (dynamic_cast<CastBlizzardAction*>(action) || dynamic_cast<CastFrostNovaAction*>(action))
            return 0.0f;
        // Naxx 40: Volley channels in place, so the hunter misses the fissures and Mana Detonation around it.
        if (IsNaxx40(bot) && dynamic_cast<CastVolleyAction*>(action))
            return 0.0f;
    }
    return 1.0f;
}

float AnubrekhanGenericMultiplier::GetValue(Action* action)
{
    Unit* boss = AI_VALUE2(Unit*, "find target", "anub'rekhan");
    if (!boss)
        return 1.0f;

    // Naxx 40: during the swarm only "anub'rekhan position" moves anyone, and nobody closes to melee.
    // Any other path may cross the boss or end in the slime pool.
    if (Anubrekhan40::IsActive(bot, boss) && IsAnubrekhanLocustSwarm(boss) &&
        !dynamic_cast<AnubrekhanPositionAction*>(action) &&
        (dynamic_cast<MovementAction*>(action) || dynamic_cast<CastReachTargetSpellAction*>(action) ||
         dynamic_cast<CastMeleeSpellAction*>(action)))
        return 0.0f;

    if (dynamic_cast<FleeAction*>(action) && IsAnubrekhanLocustSwarm(boss))
        return 0.0f;

    // "anub'rekhan choose target" picks the damage dealers' targets: Crypt Guards first.
    if (!PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsHeal(bot) && dynamic_cast<DpsAssistAction*>(action))
        return 0.0f;

    return 1.0f;
}

float Naxx40SpiderTrashMultiplier::GetValue(Action* action)
{
    // "naxx 40 spider trash choose target" keeps damage dealers on the kill order; an assist would drop it.
    if (!dynamic_cast<DpsAssistAction*>(action) || PlayerbotAI::IsTank(bot) || PlayerbotAI::IsHeal(bot) ||
        !SpiderTrash40::IsFight(bot))
        return 1.0f;

    Unit* target = AI_VALUE(Unit*, "current target");
    return target && target->IsAlive() && SpiderTrash40::RankOf(bot, target) != SpiderTrash40::RANK_NONE ? 0.0f
                                                                                                            : 1.0f;
}

float Naxx40MilitaryTrashMultiplier::GetValue(Action* action)
{
    if (!IsNaxx40(bot))
        return 1.0f;

    // A pet sent at an unclaimed pack beside the fight pulls it.
    if (dynamic_cast<PetAttackAction*>(action))
    {
        Unit* target = AI_VALUE(Unit*, "current target");
        return target && !MilitaryTrash40::PetMayAttack(bot, target) ? 0.0f : 1.0f;
    }

    // No melee approach into a whirl the bot must keep out of, and no follow onto a leader standing in one.
    bool const follow = dynamic_cast<FollowAction*>(action) != nullptr;
    if (PlayerbotAI::IsTank(bot) || (!follow && !dynamic_cast<ReachMeleeAction*>(action)))
        return 1.0f;

    std::vector<MilitaryTrash40::WhirlwindSource> const sources = MilitaryTrash40::WhirlwindSources(botAI, bot);
    if (sources.empty())
        return 1.0f;

    Unit* target = follow ? botAI->GetGroupLeader() : action->GetTarget();
    bool const ranged = MilitaryTrash40::NeedsRangedSpace(bot);
    return target && MilitaryTrash40::WhirlwindGap(sources, ranged, target) < MilitaryTrash40::MinimumGap(ranged)
               ? 0.0f
               : 1.0f;
}

float Faerlina40Multiplier::GetValue(Action* action)
{
    // Cheap action-type checks first; the encounter is only looked up for actions this may block.
    bool const dpsAssist = dynamic_cast<DpsAssistAction*>(action) != nullptr;
    bool const tankAssist = !dpsAssist && dynamic_cast<TankAssistAction*>(action) != nullptr;
    bool const areaDamage = !dpsAssist && !tankAssist && IsAreaDamageAction(action);
    if ((!dpsAssist && !tankAssist && !areaDamage) || !IsNaxx40(bot) || PlayerbotAI::IsHeal(bot) ||
        !Faerlina40::IsEngaged(AI_VALUE2(Unit*, "find target", "grand widow faerlina")))
        return 1.0f;

    // "faerlina 40 choose target" picks the targets. A tank assist would drop a Worshipper the tank holds.
    if (dpsAssist)
        return 0.0f;

    if (tankAssist &&
        (PlayerbotAI::IsMainTank(bot) || Faerlina40::IsWorshipper(botAI, AI_VALUE(Unit*, "current target"))))
        return 0.0f;

    if (tankAssist)
        return 1.0f;

    // Worshippers are kept alive for Widow's Embrace, so area damage waits only while one is in its reach.
    Unit* target = AI_VALUE(Unit*, "current target");
    for (ObjectGuid const guid : AI_VALUE(GuidVector, "attackers"))
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive() || !Faerlina40::IsWorshipper(botAI, unit))
            continue;

        if (bot->GetExactDist(unit) <= Faerlina40::WorshipperAoeClearance ||
            (target && target->GetExactDist(unit) <= Faerlina40::WorshipperAoeClearance))
            return 0.0f;
    }
    return 1.0f;
}

float Noth40Multiplier::GetValue(Action* action)
{
    if (PlayerbotAI::IsHeal(bot) || !Noth40::IsActive(bot))
        return 1.0f;

    // "noth 40 choose target" picks the targets.
    if (dynamic_cast<DpsAssistAction*>(action) || dynamic_cast<TankAssistAction*>(action))
        return 0.0f;

    auto* spellAction = dynamic_cast<CastSpellAction*>(action);
    if (!spellAction && !dynamic_cast<AttackAction*>(action))
        return 1.0f;

    Unit* noth = AI_VALUE2(Unit*, "find target", "noth the plaguebringer");
    if (!noth || action->GetTarget() != noth)
        return 1.0f;

    // An assist tank waiting for adds hits Noth but leaves him to the main tank.
    if (PlayerbotAI::IsTank(bot))
        return !PlayerbotAI::IsMainTank(bot) && spellAction && IsTauntSpell(spellAction->getSpell()) ? 0.0f : 1.0f;

    return _threatReset.IsHolding(noth) ? 0.0f : 1.0f;
}

float FourHorsemenGenericMultiplier::GetValue(Action* action)
{
    if (IsNaxx40(bot))
        return 1.0f;

    Unit* boss = AI_VALUE2(Unit*, "find target", "sir zeliek");
    if (!boss)
        return 1.0f;

    context->GetValue<bool>("neglect threat")->Set(true);
    if ((dynamic_cast<DpsAssistAction*>(action) || dynamic_cast<TankAssistAction*>(action)))
        return 0.0f;

    return 1.0f;
}

// float GothikGenericMultiplier::GetValue(Action* action)
// {
//     Unit* boss = AI_VALUE2(Unit*, "find target", "gothik the harvester");
//     if (!boss)
//     {
//         return 1.0f;
//     }
//     BossAI* boss_ai = dynamic_cast<BossAI*>(boss->GetAI());
//     EventMap* eventMap = boss_botAI->GetEvents();
//     uint32 curr_phase = eventMap->GetPhaseMask();
//     if (curr_phase == 1 && (dynamic_cast<FollowAction*>(action)))
//     {
//         return 0.0f;
//     }
//     if (curr_phase == 1 && (dynamic_cast<AttackAction*>(action)))
//     {
//         Unit* target = action->GetTarget();
//         if (target == boss)
//         {
//             return 0.0f;
//         }
//     }
//     return 1.0f;
// }

float GluthGenericMultiplier::GetValue(Action* action)
{
    if (!helper.UpdateBossAI())
        return 1.0f;

    if ((dynamic_cast<DpsAssistAction*>(action) || dynamic_cast<TankAssistAction*>(action) ||
         dynamic_cast<FleeAction*>(action) || dynamic_cast<CastDebuffSpellOnAttackerAction*>(action) ||
         dynamic_cast<CastStarfallAction*>(action)))
    {
        return 0.0f;
    }

    // "gluth 40 fear ward" wards both of his tanks, one priest at a time.
    if (IsNaxx40(bot) && dynamic_cast<CastFearWardOnMainTankAction*>(action))
        return 0.0f;

    if (PlayerbotAI::IsMainTank(bot))
    {
        Aura* aura = NaxxSpellIds::GetAnyAura(bot, {NaxxSpellIds::MortalWound10, NaxxSpellIds::MortalWound25});
        if (!aura)
        {
            // Fallback to name for custom spell data.
            aura = botAI->GetAura("mortal wound", bot, false, true);
        }
        uint8 const swapStacks = IsNaxx40(bot) ? Gluth40::SwapStacks : 5;
        if (aura && aura->GetStackAmount() >= swapStacks)
        {
            if (dynamic_cast<CastTauntAction*>(action) || dynamic_cast<CastDarkCommandAction*>(action) ||
                dynamic_cast<CastHandOfReckoningAction*>(action) || dynamic_cast<CastGrowlAction*>(action))
            {
                return 0.0f;
            }
        }
    }
    if (dynamic_cast<PetAttackAction*>(action))
    {
        Unit* target = AI_VALUE(Unit*, "current target");
        if (helper.IsZombieChow(target))
            return 0.0f;
    }
    return 1.0f;
}

float FourHorsemen40Multiplier::GetValue(Action* action)
{
    using namespace FourHorsemen40;

    if (!ActiveEncounter(bot) || dynamic_cast<AssignHorsemenAction*>(action) ||
        dynamic_cast<FourHorsemen40JobAction*>(action))
        return 1.0f;

    bool const melee = dynamic_cast<MeleeAction*>(action) != nullptr;
    if ((bot->IsInCombat() && dynamic_cast<MovementAction*>(action) && !melee) || IsTauntAction(action) ||
        EncounterHelpers::IsAoeThreatAction(bot, action))
        return 0.0f;
    auto* tactics = static_cast<AssignHorsemenAction*>(context->GetAction(JobName(Job::Assign)));
    if (dynamic_cast<CastHealingSpellAction*>(action))
        return !tactics || tactics->AllowsGroupHeal(action->GetTarget()) ? 1.0f : 0.0f;
    if (dynamic_cast<PetAttackAction*>(action))
        return tactics && tactics->AllowsOffense(AI_VALUE(Unit*, "current target")) ? 1.0f : 0.0f;
    if (tactics && tactics->HoldingRearCorner() && bot->getClass() == CLASS_DRUID &&
        (dynamic_cast<CastCasterFormAction*>(action) || dynamic_cast<CastCancelBearFormAction*>(action) ||
         dynamic_cast<CastCancelDireBearFormAction*>(action)))
        return 0.0f;

    Unit* target = action->GetTarget();
    auto* cast = dynamic_cast<CastSpellAction*>(action);
    if (cast && tactics && tactics->DamageWaitingAtCenter())
        return 0.0f;
    SpellInfo const* spell = cast ? sSpellMgr->GetSpellInfo(AI_VALUE2(uint32, "spell id", cast->getSpell())) : nullptr;
    if (tactics && tactics->HoldingCorner() && spell)
    {
        if (spell->Id == SPELL_BATTLE_STANCE || spell->Id == SPELL_BERSERKER_STANCE ||
            spell->Id == SPELL_BLOOD_PRESENCE || spell->Id == SPELL_UNHOLY_PRESENCE)
            return 0.0f;
        if (bot->getClass() == CLASS_DRUID && spell->HasAura(SPELL_AURA_MOD_SHAPESHIFT) &&
            spell->Id != SPELL_BEAR_FORM && spell->Id != SPELL_DIRE_BEAR_FORM)
            return 0.0f;
    }

    if (!melee && !(target && bot->IsValidAttackTarget(target)) && !(spell && !spell->IsPositive()))
        return 1.0f;

    if (!target || !bot->IsValidAttackTarget(target))
        target = AI_VALUE(Unit*, "current target");
    return tactics && tactics->AllowsOffense(target) ? 1.0f : 0.0f;
}

float FourHorsemen40OpeningMultiplier::GetValue(Action* action)
{
    using namespace FourHorsemen40Opening;
    if (action->getName() == "world buff" && HasTankWorldBuffs(bot))
        return 0.0f;
    if (IsHorsemenActive(bot))
    {
        if (action->getName() == "dungeon clear recover stranded" ||
            action->getName() == "dungeon clear assist camp combat" || dynamic_cast<CastBlinkBackAction*>(action) ||
            dynamic_cast<CastDisengageAction*>(action))
            return 0.0f;
        return 1.0f;
    }
    if (!IsOpeningArea(bot))
        return 1.0f;

    OpeningControl const* control = GetRaidOpening(bot);
    if (!control)
        return 1.0f;

    std::string const name = action->getName();
    // DungeonClear's objective musters the raid through the gate; its followers otherwise trail the tank
    // outside the room. Once the raid is inside, its next step would engage Mograine ahead of the staged pull.
    if (name == "dungeon clear objective arrive")
        return control->coordinator && control->phase == OpeningPhase::Muster && !control->roomReached &&
                       GetOpeningControl(bot)
                   ? 1.0f
                   : 0.0f;
    if (!control->coordinator)
        return 1.0f;

    bool const openingActive = GetOpeningControl(bot) != nullptr;
    if (openingActive && control->phase == OpeningPhase::Muster)
        return 1.0f;
    if (openingActive && name == "dungeon clear recover stranded")
        return 0.0f;
    if (!IsInsideGate(*bot))
        return 1.0f;
    if (dynamic_cast<CastReachTargetSpellAction*>(action) || dynamic_cast<AttackAction*>(action) ||
        dynamic_cast<PetAttackAction*>(action))
        return 0.0f;
    if (openingActive && (name == "open loot" || name == "loot" || dynamic_cast<MovementAction*>(action)))
        return 0.0f;
    return 1.0f;
}
