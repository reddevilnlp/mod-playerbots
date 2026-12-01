/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_NAXXTRIGGERS_H
#define PLAYERBOTS_NAXXTRIGGERS_H

#include "EventMap.h"
#include "FourHorsemen40Helper.h"
#include "GenericTriggers.h"
#include "NaxxBossHelper.h"
#include "PlayerbotAIConfig.h"
#include "Trigger.h"

class MutatingInjectionTrigger : public HasAuraTrigger
{
public:
    MutatingInjectionTrigger(PlayerbotAI* botAI) : HasAuraTrigger(botAI, "mutating injection", 1) {}
};

class MutatingInjectionMeleeTrigger : public MutatingInjectionTrigger
{
public:
    MutatingInjectionMeleeTrigger(PlayerbotAI* botAI) : MutatingInjectionTrigger(botAI) {}
    bool IsActive() override;
};

class MutatingInjectionRangedTrigger : public MutatingInjectionTrigger
{
public:
    MutatingInjectionRangedTrigger(PlayerbotAI* botAI) : MutatingInjectionTrigger(botAI) {}
    bool IsActive() override;
};

class AuraRemovedTrigger : public Trigger
{
public:
    AuraRemovedTrigger(PlayerbotAI* botAI, std::string name) : Trigger(botAI, name, 1)
    {
        this->prev_check = false;
    }
    virtual bool IsActive() override;

protected:
    bool prev_check;
};

class MutatingInjectionRemovedTrigger : public HasNoAuraTrigger
{
public:
    MutatingInjectionRemovedTrigger(PlayerbotAI* botAI) : HasNoAuraTrigger(botAI, "mutating injection") {}
    virtual bool IsActive();
};

class GrobbulusCloudTrigger : public Trigger
{
public:
    GrobbulusCloudTrigger(PlayerbotAI* botAI) : Trigger(botAI, "grobbulus cloud event"), last_cloud_ms(0) {}
    bool IsActive() override;

private:
    bool Naxx40CloudDropped(Unit* boss);

    uint32 last_cloud_ms;
    uint32 _cloudDueMs = 0;  // Naxx 40: when the next Poison Cloud is expected, 0 out of combat
    ObjectGuid _lastCloud;
    static constexpr uint32 CloudRotationDelayMs = 15000;
};

class Grobbulus40SlimeSprayMeleeTrigger : public Trigger
{
public:
    Grobbulus40SlimeSprayMeleeTrigger(PlayerbotAI* botAI) : Trigger(botAI, "grobbulus 40 slime spray melee") {}
    bool IsActive() override;
};

class Grobbulus40SlimeSprayRangedTrigger : public Trigger
{
public:
    Grobbulus40SlimeSprayRangedTrigger(PlayerbotAI* botAI) : Trigger(botAI, "grobbulus 40 slime spray ranged") {}
    bool IsActive() override;
};

class Grobbulus40CloudDangerTrigger : public Trigger
{
public:
    Grobbulus40CloudDangerTrigger(PlayerbotAI* botAI) : Trigger(botAI, "grobbulus 40 cloud danger") {}
    bool IsActive() override;
};

class HeiganMeleeTrigger : public Trigger
{
public:
    explicit HeiganMeleeTrigger(PlayerbotAI* botAI) : Trigger(botAI, "heigan melee"), helper(botAI) {}
    bool IsActive() override;

private:
    HeiganBossHelper helper;
};

class HeiganRangedTrigger : public Trigger
{
public:
    explicit HeiganRangedTrigger(PlayerbotAI* botAI) : Trigger(botAI, "heigan ranged"), helper(botAI) {}
    bool IsActive() override;

private:
    HeiganBossHelper helper;
};

class Heigan40TunnelTrigger : public Trigger
{
public:
    Heigan40TunnelTrigger(PlayerbotAI* botAI) : Trigger(botAI, "heigan 40 tunnel") {}
    bool IsActive() override { return Heigan40::IsTrapped(bot); }
};

class RazuviousTankTrigger : public Trigger
{
public:
    RazuviousTankTrigger(PlayerbotAI* botAI) : Trigger(botAI, "instructor razuvious tank"), helper(botAI) {}
    bool IsActive() override;

private:
    RazuviousBossHelper helper;
};

class RazuviousNontankTrigger : public Trigger
{
public:
    RazuviousNontankTrigger(PlayerbotAI* botAI) : Trigger(botAI, "instructor razuvious non-tank"), helper(botAI) {}
    bool IsActive() override;

private:
    RazuviousBossHelper helper;
};

class Razuvious40MindControlTrigger : public Trigger
{
public:
    Razuvious40MindControlTrigger(PlayerbotAI* botAI) : Trigger(botAI, "razuvious 40 mind control") {}
    bool IsActive() override;

private:
    Razuvious40::MindControlRoster _roster;
};

// Tanks and DPS outside the Mind Control roster.
class Razuvious40Trigger : public Trigger
{
public:
    Razuvious40Trigger(PlayerbotAI* botAI) : Trigger(botAI, "razuvious 40") {}
    bool IsActive() override;

private:
    Razuvious40::MindControlRoster _roster;
};

// Razuvious is loose and the bot is hitting him, which only keeps him on a healer or DPS.
class Razuvious40UnheldTrigger : public Trigger
{
public:
    Razuvious40UnheldTrigger(PlayerbotAI* botAI) : Trigger(botAI, "razuvious 40 unheld") {}
    bool IsActive() override;

private:
    Razuvious40::MindControlRoster _roster;
};

// No controlled Understudy can taunt him back, so the main tank takes him rather than a healer or DPS.
class Razuvious40MainTankBackstopTrigger : public Trigger
{
public:
    Razuvious40MainTankBackstopTrigger(PlayerbotAI* botAI) : Trigger(botAI, "razuvious 40 main tank backstop") {}
    bool IsActive() override;

private:
    Razuvious40::MindControlRoster _roster;
};

class Razuvious40ManaBurnTrigger : public Trigger
{
public:
    Razuvious40ManaBurnTrigger(PlayerbotAI* botAI) : Trigger(botAI, "razuvious 40 mana burn") {}
    bool IsActive() override;

private:
    Razuvious40::MindControlRoster _roster;
};

class KelthuzadTrigger : public Trigger
{
public:
    KelthuzadTrigger(PlayerbotAI* botAI) : Trigger(botAI, "kel'thuzad trigger"), helper(botAI) {}
    bool IsActive() override;

private:
    KelthuzadBossHelper helper;
};

class KelthuzadDetonateManaTrigger : public Trigger
{
public:
    KelthuzadDetonateManaTrigger(PlayerbotAI* botAI) : Trigger(botAI, "kel'thuzad detonate mana") {}
    bool IsActive() override;
};

// The Naxx 40 Shackle Undead roster priests while the fight is on.
class Kelthuzad40ShackleTrigger : public Trigger
{
public:
    Kelthuzad40ShackleTrigger(PlayerbotAI* botAI) : Trigger(botAI, "kel'thuzad 40 shackle") {}
    bool IsActive() override;

private:
    Kelthuzad40::ShackleRoster _roster;
};

class AnubrekhanTrigger : public Trigger
{
public:
    AnubrekhanTrigger(PlayerbotAI* botAI) : Trigger(botAI, "anub'rekhan") {}
    bool IsActive() override;
};

 class FaerlinaTrigger : public Trigger
 {
 public:
     FaerlinaTrigger(PlayerbotAI* botAI) : Trigger(botAI, "faerlina") {}
     bool IsActive() override;
 };

class Naxx40SpiderTrashTrigger : public Trigger
{
public:
    Naxx40SpiderTrashTrigger(PlayerbotAI* botAI) : Trigger(botAI, "naxx 40 spider trash") {}
    bool IsActive() override;
};

class Naxx40SpiderAcolyteCastingTrigger : public Trigger
{
public:
    Naxx40SpiderAcolyteCastingTrigger(PlayerbotAI* botAI) : Trigger(botAI, "naxx 40 spider acolyte casting") {}
    bool IsActive() override;
};

class Naxx40MilitaryWhirlwindTrigger : public Trigger
{
public:
    Naxx40MilitaryWhirlwindTrigger(PlayerbotAI* botAI) : Trigger(botAI, "naxx 40 military whirlwind") {}
    bool IsActive() override;
};

class Faerlina40Trigger : public Trigger
{
public:
    Faerlina40Trigger(PlayerbotAI* botAI) : Trigger(botAI, "faerlina 40") {}
    bool IsActive() override;
};

class MaexxnaTrigger : public Trigger
{
public:
    MaexxnaTrigger(PlayerbotAI* botAI) : Trigger(botAI, "maexxna") {}
    bool IsActive() override;
};

class MaexxnaMeleeTrigger : public Trigger
{
public:
    MaexxnaMeleeTrigger(PlayerbotAI* botAI) : Trigger(botAI, "maexxna melee") {}
    bool IsActive() override;
};

class Maexxna40WebWrapTrigger : public Trigger
{
public:
    Maexxna40WebWrapTrigger(PlayerbotAI* botAI) : Trigger(botAI, "maexxna 40 web wrap") {}
    bool IsActive() override;
};

// Healers time the next Web Spray from the pull, then from the last spray they were caught in.
class Maexxna40WebSpraySoonTrigger : public Trigger
{
public:
    Maexxna40WebSpraySoonTrigger(PlayerbotAI* botAI) : Trigger(botAI, "maexxna 40 web spray soon") {}
    bool IsActive() override;

private:
    uint32 _lastSprayMs = 0;  // the pull until the first spray is seen
};

class Noth40Trigger : public Trigger
{
public:
    Noth40Trigger(PlayerbotAI* botAI) : Trigger(botAI, "noth 40") {}
    bool IsActive() override;
};

class Noth40CurseTrigger : public Trigger
{
public:
    Noth40CurseTrigger(PlayerbotAI* botAI) : Trigger(botAI, "noth 40 curse") {}
    bool IsActive() override;
};

// Blink wipes the threat list; the main tank taunts Noth back at once.
class Noth40MainTankLostNothTrigger : public Trigger
{
public:
    Noth40MainTankLostNothTrigger(PlayerbotAI* botAI) : Trigger(botAI, "noth 40 main tank lost noth") {}
    bool IsActive() override;
};

class Noth40ThreatResetTrigger : public Trigger
{
public:
    Noth40ThreatResetTrigger(PlayerbotAI* botAI) : Trigger(botAI, "noth 40 threat reset") {}
    bool IsActive() override;

private:
    Noth40::ThreatResetWindow _threatReset;
};

class Patchwerk40SoakerTrigger : public Trigger
{
public:
    Patchwerk40SoakerTrigger(PlayerbotAI* botAI) : Trigger(botAI, "patchwerk 40 soaker") {}
    bool IsActive() override;

private:
    uint32 _checkedMs = 0;
    bool _soaker = false;
};

class Patchwerk40MeleeThreatTrigger : public Trigger
{
public:
    Patchwerk40MeleeThreatTrigger(PlayerbotAI* botAI) : Trigger(botAI, "patchwerk 40 melee threat") {}
    bool IsActive() override;

private:
    Patchwerk40::ThreatGate _gate;
};

class ThaddiusPhasePetTrigger : public Trigger
{
public:
    ThaddiusPhasePetTrigger(PlayerbotAI* botAI) : Trigger(botAI, "thaddius phase pet"), helper(botAI) {}
    bool IsActive() override;

protected:
    ThaddiusBossHelper helper;
};

class ThaddiusPhasePetLoseAggroTrigger : public ThaddiusPhasePetTrigger
{
public:
    ThaddiusPhasePetLoseAggroTrigger(PlayerbotAI* botAI) : ThaddiusPhasePetTrigger(botAI) {}
    virtual bool IsActive()
    {
        Unit* target = AI_VALUE(Unit*, "current target");
        if (!ThaddiusPhasePetTrigger::IsActive() || !PlayerbotAI::IsTank(bot) || !target || target->GetVictim() == bot)
            return false;

        // Magnetic Pull throws each tank onto the other add and stuns both adds for 3s, which hands each add's
        // threat to the other tank. A taunt then would drag the old add off its platform after us, past its
        // Tesla Coil's 28yd leash, and the coils shock the raid. The add we land by is ours after the pull: only
        // ever taunt the nearest one.
        bool const pulled = bot->HasUnitState(UNIT_STATE_JUMPING) || bot->IsFalling() ||
                            target->HasUnitState(UNIT_STATE_STUNNED);
        return !pulled && target == helper.GetNearestPet();
    }
};

// Naxx 40: the bot, or its pet, is hitting an add it must leave alone for now, or is being thrown by Magnetic Pull.
class Thaddius40HoldDamageTrigger : public Trigger
{
public:
    Thaddius40HoldDamageTrigger(PlayerbotAI* botAI) : Trigger(botAI, "thaddius 40 hold damage"), helper(botAI) {}
    bool IsActive() override;

private:
    ThaddiusBossHelper helper;
};

class ThaddiusPhaseTransitionTrigger : public Trigger
{
public:
    ThaddiusPhaseTransitionTrigger(PlayerbotAI* botAI) : Trigger(botAI, "thaddius phase transition"), helper(botAI) {}
    bool IsActive() override;

private:
    ThaddiusBossHelper helper;
};

class ThaddiusPhaseThaddiusTrigger : public Trigger
{
public:
    ThaddiusPhaseThaddiusTrigger(PlayerbotAI* botAI) : Trigger(botAI, "thaddius phase thaddius"), helper(botAI) {}
    bool IsActive() override;

private:
    ThaddiusBossHelper helper;
};

class FourHorsemenAttractorsTrigger : public Trigger
{
public:
    FourHorsemenAttractorsTrigger(PlayerbotAI* botAI) : Trigger(botAI, "four horsemen attractors"), helper(botAI) {}
    bool IsActive() override;

private:
    FourHorsemenBossHelper helper;
};

class FourHorsemenExceptAttractorsTrigger : public Trigger
{
public:
    FourHorsemenExceptAttractorsTrigger(PlayerbotAI* botAI) : Trigger(botAI, "four horsemen except attractors"), helper(botAI) {}
    bool IsActive() override;

private:
    FourHorsemenBossHelper helper;
};

class FourHorsemen40JobTrigger : public Trigger
{
public:
    FourHorsemen40JobTrigger(PlayerbotAI* botAI, FourHorsemen40::Job job) : Trigger(botAI, FourHorsemen40::JobName(job))
    {
    }
    bool IsActive() override;
};

class FourHorsemen40OpeningTrigger : public Trigger
{
public:
    FourHorsemen40OpeningTrigger(PlayerbotAI* botAI, std::string const name, bool (*condition)(Player*))
        : Trigger(botAI, name), _condition(condition)
    {
    }
    bool IsActive() override { return _condition(bot); }

private:
    bool (*const _condition)(Player*);
};
class SapphironGroundTrigger : public Trigger
{
public:
    SapphironGroundTrigger(PlayerbotAI* botAI) : Trigger(botAI, "sapphiron ground"), helper(botAI) {}
    bool IsActive() override;

private:
    SapphironBossHelper helper;
};

class SapphironFlightTrigger : public Trigger
{
public:
    SapphironFlightTrigger(PlayerbotAI* botAI) : Trigger(botAI, "sapphiron flight"), helper(botAI) {}
    bool IsActive() override;

private:
    SapphironBossHelper helper;
};

// Naxx 40: in a Blizzard or one of its Chill patches, outside the shelter window. The scan is shared for 200 ms.
class Sapphiron40BlizzardTrigger : public Trigger
{
public:
    Sapphiron40BlizzardTrigger(PlayerbotAI* botAI) : Trigger(botAI, "sapphiron 40 blizzard"), helper(botAI) {}
    bool IsActive() override;

private:
    SapphironBossHelper helper;
};

class GluthTrigger : public Trigger
{
public:
    GluthTrigger(PlayerbotAI* botAI) : Trigger(botAI, "gluth trigger"), helper(botAI) {}
    bool IsActive() override;

private:
    GluthBossHelper helper;
};

class GluthMainTankMortalWoundTrigger : public Trigger
{
public:
    GluthMainTankMortalWoundTrigger(PlayerbotAI* botAI) : Trigger(botAI, "gluth main tank mortal wound trigger"), helper(botAI) {}
    bool IsActive() override;

private:
    GluthBossHelper helper;
};

class Gluth40FrenzyTrigger : public Trigger
{
public:
    Gluth40FrenzyTrigger(PlayerbotAI* botAI) : Trigger(botAI, "gluth 40 frenzy"), helper(botAI) {}
    bool IsActive() override;

private:
    GluthBossHelper helper;
    uint32 _laneCheckedMs = 0;
    bool _laneHunter = false;
};

class Gluth40FearWardTrigger : public Trigger
{
public:
    Gluth40FearWardTrigger(PlayerbotAI* botAI) : Trigger(botAI, "gluth 40 fear ward"), helper(botAI) {}
    bool IsActive() override;

private:
    GluthBossHelper helper;
    Gluth40::FearWardRoster _roster;
};

class LoathebTrigger : public Trigger
{
public:
    LoathebTrigger(PlayerbotAI* botAI) : Trigger(botAI, "loatheb"), helper(botAI) {}
    bool IsActive() override;

private:
    LoathebBossHelper helper;
};

class Loatheb40HealerIdleTrigger : public Trigger
{
public:
    Loatheb40HealerIdleTrigger(PlayerbotAI* botAI) : Trigger(botAI, "loatheb 40 healer idle"), helper(botAI) {}
    bool IsActive() override;

private:
    LoathebBossHelper helper;
};

class Loatheb40LowHealthTrigger : public Trigger
{
public:
    Loatheb40LowHealthTrigger(PlayerbotAI* botAI) : Trigger(botAI, "loatheb 40 low health"), helper(botAI) {}
    bool IsActive() override;

private:
    LoathebBossHelper helper;
};

class Loatheb40DoomTrigger : public Trigger
{
public:
    Loatheb40DoomTrigger(PlayerbotAI* botAI) : Trigger(botAI, "loatheb 40 inevitable doom"), helper(botAI) {}
    bool IsActive() override;

private:
    LoathebBossHelper helper;
};

#endif
