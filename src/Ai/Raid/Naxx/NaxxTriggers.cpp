/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NaxxTriggers.h"

#include "EncounterHelpers.h"
#include "FourHorsemen40Helper.h"
#include "NaxxSpellIds.h"
#include "Pet.h"
#include "Playerbots.h"
#include "Timer.h"
#include "Trigger.h"

bool MutatingInjectionMeleeTrigger::IsActive()
{
    Unit* boss = AI_VALUE2(Unit*, "find target", "grobbulus");
    if (!boss)
        return false;

    // Naxx 40 sends every injected player behind him (the ranged trigger), out of the 20 yd explosion.
    return MutatingInjectionTrigger::IsActive() && !PlayerbotAI::IsRanged(bot) && !IsNaxx40(bot);
}

bool MutatingInjectionRangedTrigger::IsActive()
{
    Unit* boss = AI_VALUE2(Unit*, "find target", "grobbulus");
    if (!boss)
        return false;

    return MutatingInjectionTrigger::IsActive() && (PlayerbotAI::IsRanged(bot) || IsNaxx40(bot));
}

bool AuraRemovedTrigger::IsActive()
{
    bool check = botAI->HasAura(name, bot, false, false, -1, true);
    bool ret = false;
    if (prev_check && !check)
        ret = true;

    prev_check = check;
    return ret;
}

bool MutatingInjectionRemovedTrigger::IsActive()
{
    Unit* boss = AI_VALUE2(Unit*, "find target", "grobbulus");
    if (!boss)
        return false;

    return HasNoAuraTrigger::IsActive() && botAI->GetState() == BOT_STATE_COMBAT && PlayerbotAI::IsRanged(bot);
}

bool GrobbulusCloudTrigger::IsActive()
{
    Unit* boss = AI_VALUE2(Unit*, "find target", "grobbulus");
    if (!boss || !PlayerbotAI::IsMainTank(bot))
    {
        _cloudDueMs = 0;
        return false;
    }

    if (IsNaxx40(bot))
        return Naxx40CloudDropped(boss) && AI_VALUE2(bool, "has aggro", "boss target");

    // bot->Yell("has aggro on " + boss->GetName() + " : " + to_string(AI_VALUE2(bool, "has aggro", "boss target")),
    // LANG_UNIVERSAL);
    if (!AI_VALUE2(bool, "has aggro", "boss target"))
        return false;

    uint32 now = getMSTime();
    bool poison_cloud_casting = false;
    if (boss->HasUnitState(UNIT_STATE_CASTING))
    {
        Spell* spell = boss->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (!spell)
            spell = boss->GetCurrentSpell(CURRENT_CHANNELED_SPELL);

        if (spell)
            poison_cloud_casting = NaxxSpellIds::MatchesAnySpellId(spell->GetSpellInfo(), {NaxxSpellIds::PoisonCloud});

    }
    if (!poison_cloud_casting && last_cloud_ms != 0 && now - last_cloud_ms < CloudRotationDelayMs)
        return false;

    last_cloud_ms = now;
    return true;
}

// The clouds come on a fixed timer from the pull; each one seen at his feet re-anchors it.
bool GrobbulusCloudTrigger::Naxx40CloudDropped(Unit* boss)
{
    if (!boss->IsInCombat())
    {
        _cloudDueMs = 0;
        return false;
    }

    uint32 const now = getMSTime();
    if (!_cloudDueMs)
    {
        _cloudDueMs = now + Grobbulus40::FirstCloudMs;
        return false;
    }

    int32 const lateness = static_cast<int32>(now - _cloudDueMs);
    if (lateness < -Grobbulus40::CloudWatchLeadMs)
        return false;

    Creature* cloud = boss->FindNearestCreature(Grobbulus40::NpcCloud40, Grobbulus40::CloudSearchRadius);
    if (!cloud)
        cloud = boss->FindNearestCreature(Grobbulus40::NpcCloud, Grobbulus40::CloudSearchRadius);

    bool const seen = cloud && cloud->GetGUID() != _lastCloud;
    if (!seen && lateness < Grobbulus40::CloudLateMs)
        return false;

    if (seen)
        _lastCloud = cloud->GetGUID();
    _cloudDueMs = (seen ? now : _cloudDueMs) + Grobbulus40::CloudIntervalMs;
    return true;
}

bool Grobbulus40SlimeSprayMeleeTrigger::IsActive()
{
    if (PlayerbotAI::IsTank(bot) || PlayerbotAI::IsRanged(bot) || !Grobbulus40::IsActive(bot))
        return false;

    Unit* boss = AI_VALUE2(Unit*, "find target", "grobbulus");
    return boss && boss->GetVictim() != bot && Grobbulus40::InSprayPath(boss, *bot);
}

bool Grobbulus40SlimeSprayRangedTrigger::IsActive()
{
    if (PlayerbotAI::IsTank(bot) || !PlayerbotAI::IsRanged(bot) || !Grobbulus40::IsActive(bot))
        return false;

    Unit* boss = AI_VALUE2(Unit*, "find target", "grobbulus");
    return boss && boss->GetVictim() != bot && Grobbulus40::InSprayPath(boss, *bot);
}

// The cloud scan is shared by the raid for 250 ms, so this stays cheap per bot.
bool Grobbulus40CloudDangerTrigger::IsActive()
{
    std::vector<Grobbulus40::Cloud> const* clouds = Grobbulus40::ObserveClouds(bot);
    return clouds && Grobbulus40::NeedsEscape(bot, *clouds);
}

bool HeiganMeleeTrigger::IsActive()
{
    return PlayerbotAI::IsMelee(bot) && helper.UpdateBossAI();
}

bool HeiganRangedTrigger::IsActive()
{
    return PlayerbotAI::IsRanged(bot) && helper.UpdateBossAI();
}

bool RazuviousTankTrigger::IsActive()
{
    if (IsNaxx40(bot))
        return false;

    Difficulty diff = bot->GetRaidDifficulty();
    if (diff == RAID_DIFFICULTY_10MAN_NORMAL)
        return helper.UpdateBossAI() && PlayerbotAI::IsTank(bot);

    return helper.UpdateBossAI() && bot->getClass() == CLASS_PRIEST;
}

bool RazuviousNontankTrigger::IsActive()
{
    if (IsNaxx40(bot))
        return false;

    Difficulty diff = bot->GetRaidDifficulty();
    if (diff == RAID_DIFFICULTY_10MAN_NORMAL)
        return helper.UpdateBossAI() && !(PlayerbotAI::IsTank(bot));

    return helper.UpdateBossAI() && !(bot->getClass() == CLASS_PRIEST);
}

bool Razuvious40MindControlTrigger::IsActive()
{
    return bot->getClass() == CLASS_PRIEST && Razuvious40::IsActive(bot) && _roster.IsPriest(bot);
}

bool Razuvious40Trigger::IsActive()
{
    return !PlayerbotAI::IsHeal(bot) && Razuvious40::IsActive(bot) && !_roster.IsPriest(bot);
}

bool Razuvious40UnheldTrigger::IsActive()
{
    if (PlayerbotAI::IsTank(bot) || !Razuvious40::IsActive(bot))
        return false;

    Unit* razuvious = AI_VALUE2(Unit*, "find target", "instructor razuvious");
    if (!razuvious || Razuvious40::IsHeld(razuvious) || _roster.IsPriest(bot))
        return false;

    if (bot->GetVictim() == razuvious)
        return true;

    Spell const* spell = bot->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    if (!spell)
        spell = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    return spell && spell->m_targets.GetUnitTarget() == razuvious;
}

bool Razuvious40MainTankBackstopTrigger::IsActive()
{
    if (!PlayerbotAI::IsMainTank(bot) || !Razuvious40::IsActive(bot))
        return false;

    Unit* razuvious = AI_VALUE2(Unit*, "find target", "instructor razuvious");
    return razuvious && razuvious->GetVictim() != bot && !Razuvious40::IsHeld(razuvious) &&
           AI_VALUE(Unit*, "current target") == razuvious && !_roster.AnyCanTaunt(bot, razuvious);
}

bool Razuvious40ManaBurnTrigger::IsActive()
{
    if (!PlayerbotAI::IsHeal(bot) || !Razuvious40::IsActive(bot))
        return false;

    Unit* razuvious = AI_VALUE2(Unit*, "find target", "instructor razuvious");
    return razuvious && bot->GetExactDist2d(razuvious) < Razuvious40::ManaBurnSafeDistance(razuvious) - 1.0f &&
           !_roster.IsPriest(bot);
}

bool FourHorsemenAttractorsTrigger::IsActive()
{
    if (IsNaxx40(bot) || !helper.UpdateBossAI())
        return false;

    return helper.IsAttracter(bot);
}

bool FourHorsemenExceptAttractorsTrigger::IsActive()
{
    if (IsNaxx40(bot) || !helper.UpdateBossAI())
        return false;

    return !helper.IsAttracter(bot);
}

bool SapphironGroundTrigger::IsActive()
{
    if (!helper.UpdateBossAI())
        return false;

    return helper.IsPhaseGround();
}

bool SapphironFlightTrigger::IsActive()
{
    if (!helper.UpdateBossAI())
        return false;

    return helper.IsPhaseFlight();
}

bool Sapphiron40BlizzardTrigger::IsActive()
{
    if (!IsNaxx40(bot) || !helper.UpdateBossAI() || helper.IsFrozen())
        return false;

    Creature* boss = helper.GetBoss()->ToCreature();
    if (!boss)
        return false;

    Sapphiron40::Observation const& state = Sapphiron40::Observe(*boss);
    return !(boss->IsFlying() && state.sheltering) && Sapphiron40::NearBlizzard(*bot, state);
}

bool GluthTrigger::IsActive() { return helper.UpdateBossAI(); }

bool GluthMainTankMortalWoundTrigger::IsActive()
{
    if (!helper.UpdateBossAI())
        return false;

    if (!PlayerbotAI::IsAssistTankOfIndex(bot, 0))
        return false;

    Unit* mt = AI_VALUE(Unit*, "main tank");
    if (!mt)
        return false;

    Aura* aura = NaxxSpellIds::GetAnyAura(mt, {NaxxSpellIds::MortalWound10, NaxxSpellIds::MortalWound25});
    if (!aura)
    {
        // Fallback to name for custom spell data.
        aura = botAI->GetAura("mortal wound", mt, false, true);
    }
    uint8 const swapStacks = IsNaxx40(bot) ? Gluth40::SwapStacks : 5;
    return aura && aura->GetStackAmount() >= swapStacks;
}

bool Gluth40FrenzyTrigger::IsActive()
{
    if (bot->getClass() != CLASS_HUNTER || !IsNaxx40(bot) || !bot->HasSpell(Gluth40::SpellTranquilizingShot) ||
        bot->HasSpellCooldown(Gluth40::SpellTranquilizingShot) || !helper.UpdateBossAI())
        return false;

    int32 const frenzyAgeMs = Gluth40::FrenzyAgeMs(AI_VALUE2(Unit*, "find target", "gluth"));
    if (frenzyAgeMs < 0)
        return false;

    uint32 const now = getMSTime();
    if (!_laneCheckedMs || getMSTimeDiff(_laneCheckedMs, now) >= Gluth40::RosterRefreshMs)
    {
        _laneCheckedMs = now;
        _laneHunter = Gluth40::IsLaneHunter(botAI, bot);
    }
    return !_laneHunter || frenzyAgeMs >= Gluth40::LaneHunterGraceMs;
}

bool Gluth40FearWardTrigger::IsActive()
{
    if (bot->getClass() != CLASS_PRIEST || !IsNaxx40(bot) || !helper.UpdateBossAI())
        return false;

    return _roster.TankToWard(bot, AI_VALUE2(Unit*, "find target", "gluth")) != nullptr;
}

bool KelthuzadTrigger::IsActive() { return helper.UpdateBossAI(); }

bool KelthuzadDetonateManaTrigger::IsActive() { return bot->HasAura(NaxxSpellIds::DetonateMana); }

bool Kelthuzad40ShackleTrigger::IsActive()
{
    return bot->getClass() == CLASS_PRIEST && Kelthuzad40::IsActive(bot) && _roster.Slot(bot) >= 0;
}

bool AnubrekhanTrigger::IsActive() {
    Unit* boss = AI_VALUE2(Unit*, "find target", "anub'rekhan");
    if (!boss)
        return false;

    return true;
}

bool FaerlinaTrigger::IsActive()
{
    Unit* boss = AI_VALUE2(Unit*, "find target", "grand widow faerlina");
    if (!boss)
        return false;

    return true;
}

bool Naxx40SpiderTrashTrigger::IsActive()
{
    return !PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsHeal(bot) && SpiderTrash40::IsFight(bot);
}

bool Naxx40SpiderAcolyteCastingTrigger::IsActive()
{
    if (bot->getClass() == CLASS_WARLOCK || !SpiderTrash40::IsFight(bot))
        return false;

    // "attackers" is the cached list of the pack the raid is fighting; only Acolytes are looked at further.
    for (ObjectGuid const guid : AI_VALUE(GuidVector, "attackers"))
    {
        if (SpiderTrash40::IsAcolyte(guid.GetEntry()) && SpiderTrash40::AcolyteCast(botAI->GetUnit(guid)))
            return true;
    }
    return false;
}

bool Naxx40MilitaryWhirlwindTrigger::IsActive()
{
    if (!IsNaxx40(bot) || !bot->IsAlive() || !bot->IsInCombat() || !botAI->CanMove())
        return false;

    InstanceScript* instance = bot->GetInstanceScript();
    if (!instance || instance->IsEncounterInProgress())
        return false;

    bool const ranged = MilitaryTrash40::NeedsRangedSpace(bot);
    return MilitaryTrash40::WhirlwindGap(MilitaryTrash40::WhirlwindSources(botAI, bot), ranged, bot) <
           MilitaryTrash40::MinimumGap(ranged);
}

bool Faerlina40Trigger::IsActive()
{
    return IsNaxx40(bot) && !PlayerbotAI::IsHeal(bot) &&
           Faerlina40::IsEngaged(AI_VALUE2(Unit*, "find target", "grand widow faerlina"));
}

bool MaexxnaTrigger::IsActive()
{
    Unit* boss = AI_VALUE2(Unit*, "find target", "maexxna");
    if (!boss)
        return false;

    return !PlayerbotAI::IsTank(bot);
}

bool MaexxnaMeleeTrigger::IsActive()
{
    return !PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsRanged(bot) && AI_VALUE2(Unit*, "find target", "maexxna");
}

bool Maexxna40WebWrapTrigger::IsActive()
{
    return IsNaxx40(bot) && PlayerbotAI::IsRanged(bot) && PlayerbotAI::IsDps(bot) &&
           AI_VALUE2(Unit*, "find target", "maexxna");
}

bool Maexxna40WebSpraySoonTrigger::IsActive()
{
    if (!PlayerbotAI::IsHeal(bot) || !IsNaxx40(bot))
        return false;

    if (!AI_VALUE2(Unit*, "find target", "maexxna"))
    {
        _lastSprayMs = 0;
        return false;
    }

    uint32 const now = getMSTime();
    if (!_lastSprayMs)
        _lastSprayMs = now;

    if (Aura const* spray = bot->GetAura(NaxxSpellIds::WebSpray40))
    {
        int32 const elapsed = spray->GetMaxDuration() - spray->GetDuration();
        _lastSprayMs = now - static_cast<uint32>(elapsed > 0 ? elapsed : 0);
    }

    uint32 sinceSpray = getMSTimeDiff(_lastSprayMs, now);
    if (sinceSpray > Maexxna40::WebSprayIntervalMs + Maexxna40::WebSprayLateMs)
    {
        _lastSprayMs += Maexxna40::WebSprayIntervalMs;
        sinceSpray = getMSTimeDiff(_lastSprayMs, now);
    }

    return sinceSpray + Maexxna40::WebSprayPrepMs >= Maexxna40::WebSprayIntervalMs;
}

bool Noth40Trigger::IsActive() { return !PlayerbotAI::IsHeal(bot) && Noth40::IsActive(bot); }

bool Noth40CurseTrigger::IsActive()
{
    return Noth40::IsDecurser(bot) && Noth40::IsActive(bot) &&
           AI_VALUE2(Unit*, "party member to dispel", DISPEL_CURSE);
}

bool Noth40MainTankLostNothTrigger::IsActive()
{
    if (!PlayerbotAI::IsMainTank(bot) || !Noth40::IsActive(bot))
        return false;

    Unit* noth = AI_VALUE2(Unit*, "find target", "noth the plaguebringer");
    return !Noth40::IsOnBalcony(noth) && noth->GetVictim() != bot && AI_VALUE(Unit*, "current target") == noth;
}

bool Noth40ThreatResetTrigger::IsActive()
{
    if (PlayerbotAI::IsTank(bot) || PlayerbotAI::IsHeal(bot) || !Noth40::IsActive(bot))
        return false;

    Unit* noth = AI_VALUE2(Unit*, "find target", "noth the plaguebringer");
    if (!_threatReset.IsHolding(noth))
        return false;

    if (bot->GetVictim() == noth)
        return true;

    Spell const* spell = bot->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    if (!spell)
        spell = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    return spell && spell->m_targets.GetUnitTarget() == noth;
}

bool Patchwerk40SoakerTrigger::IsActive()
{
    if (!PlayerbotAI::IsTank(bot) || !Patchwerk40::IsActive(bot))
        return false;

    // The assist tank order walks the group; it only changes when a tank dies or the roles change.
    uint32 const now = getMSTime();
    if (!_checkedMs || getMSTimeDiff(_checkedMs, now) >= Patchwerk40::RefreshMs)
    {
        _checkedMs = now;
        _soaker = Patchwerk40::IsSoaker(bot);
    }
    return _soaker;
}

bool Patchwerk40MeleeThreatTrigger::IsActive()
{
    if (!Patchwerk40::IsMeleeDps(bot) || !Patchwerk40::IsActive(bot))
        return false;

    Unit* patchwerk = AI_VALUE2(Unit*, "find target", "patchwerk");
    return patchwerk && _gate.MustStayOut(bot, patchwerk);
}

bool LoathebTrigger::IsActive() { return helper.UpdateBossAI(); }

bool Loatheb40HealerIdleTrigger::IsActive()
{
    return PlayerbotAI::IsHeal(bot) && IsNaxx40(bot) && helper.UpdateBossAI() &&
           bot->GetPowerPct(POWER_MANA) > LoathebBossHelper::HealerDpsMinManaPct;
}

bool Loatheb40LowHealthTrigger::IsActive()
{
    return bot->GetHealthPct() < LoathebBossHelper::LowHealthPct && IsNaxx40(bot) && helper.UpdateBossAI();
}

bool Loatheb40DoomTrigger::IsActive()
{
    return bot->HasAura(NaxxSpellIds::InevitableDoom40) && IsNaxx40(bot) && helper.UpdateBossAI();
}

bool ThaddiusPhasePetTrigger::IsActive()
{
    if (!helper.UpdateBossAI())
        return false;

    return helper.IsPhasePet();
}

bool Thaddius40HoldDamageTrigger::IsActive()
{
    if (!IsNaxx40(bot) || !helper.UpdateBossAI() || !helper.IsPhasePet())
        return false;

    bool const pulled = ThaddiusBossHelper::InMagneticPull(bot);
    Unit* victim = bot->GetVictim();
    if (victim && (pulled || helper.Naxx40HoldOnAdd(victim)) && EncounterHelpers::IsAttackingTarget(bot, victim))
        return true;

    Pet* pet = bot->GetPet();
    Unit* petVictim = pet ? pet->GetVictim() : nullptr;
    return petVictim && (pulled || helper.Naxx40HoldOnAdd(petVictim));
}

bool ThaddiusPhaseTransitionTrigger::IsActive()
{
    if (!helper.UpdateBossAI())
        return false;

    return helper.IsPhaseTransition();
}

bool ThaddiusPhaseThaddiusTrigger::IsActive()
{
    if (!helper.UpdateBossAI())
        return false;

    return helper.IsPhaseThaddius();
}

bool FourHorsemen40JobTrigger::IsActive()
{
    return FourHorsemen40::ActiveEncounter(bot) && bot->IsAlive() && bot->IsInCombat();
}
