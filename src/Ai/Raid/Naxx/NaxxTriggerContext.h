/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_NAXXTRIGGERCONTEXT_H
#define PLAYERBOTS_NAXXTRIGGERCONTEXT_H

#include "BossAuraTriggers.h"
#include "FourHorsemen40Opening.h"
#include "NamedObjectContext.h"
#include "NaxxTriggers.h"

class RaidNaxxTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidNaxxTriggerContext()
    {
        creators["mutating injection melee"] = &RaidNaxxTriggerContext::mutating_injection_melee;
        creators["mutating injection ranged"] = &RaidNaxxTriggerContext::mutating_injection_ranged;
        creators["mutating injection removed"] = &RaidNaxxTriggerContext::mutating_injection_removed;
        creators["grobbulus cloud"] = &RaidNaxxTriggerContext::grobbulus_cloud;
        creators["grobbulus 40 slime spray melee"] = &RaidNaxxTriggerContext::grobbulus_40_slime_spray_melee;
        creators["grobbulus 40 slime spray ranged"] = &RaidNaxxTriggerContext::grobbulus_40_slime_spray_ranged;
        creators["grobbulus 40 cloud danger"] = &RaidNaxxTriggerContext::grobbulus_40_cloud_danger;
        creators["heigan melee"] = &RaidNaxxTriggerContext::heigan_melee;
        creators["heigan ranged"] = &RaidNaxxTriggerContext::heigan_ranged;
        creators["heigan 40 tunnel"] = &RaidNaxxTriggerContext::heigan_40_tunnel;

        creators["thaddius phase pet"] = &RaidNaxxTriggerContext::thaddius_phase_pet;
        creators["thaddius phase pet lose aggro"] = &RaidNaxxTriggerContext::thaddius_phase_pet_lose_aggro;
        creators["thaddius phase transition"] = &RaidNaxxTriggerContext::thaddius_phase_transition;
        creators["thaddius phase thaddius"] = &RaidNaxxTriggerContext::thaddius_phase_thaddius;
        creators["thaddius 40 hold damage"] = &RaidNaxxTriggerContext::thaddius_40_hold_damage;

        creators["razuvious tank"] = &RaidNaxxTriggerContext::razuvious_tank;
        creators["razuvious nontank"] = &RaidNaxxTriggerContext::razuvious_nontank;
        creators["razuvious 40 mind control"] = &RaidNaxxTriggerContext::razuvious_40_mind_control;
        creators["razuvious 40"] = &RaidNaxxTriggerContext::razuvious_40;
        creators["razuvious 40 unheld"] = &RaidNaxxTriggerContext::razuvious_40_unheld;
        creators["razuvious 40 main tank backstop"] = &RaidNaxxTriggerContext::razuvious_40_main_tank_backstop;
        creators["razuvious 40 mana burn"] = &RaidNaxxTriggerContext::razuvious_40_mana_burn;

        creators["four horsemen attractors"] = &RaidNaxxTriggerContext::four_horsemen_attractors;
        creators["four horsemen except attractors"] = &RaidNaxxTriggerContext::four_horsemen_except_attractors;
        creators["naxx40 horsemen prepare opening"] = &RaidNaxxTriggerContext::naxx40_horsemen_prepare_opening;
        creators["naxx40 horsemen stage pull holder"] = &RaidNaxxTriggerContext::naxx40_horsemen_stage_pull_holder;
        creators["naxx40 horsemen coordinated pull"] = &RaidNaxxTriggerContext::naxx40_horsemen_coordinated_pull;
        creators["naxx40 horsemen restore stance"] = &RaidNaxxTriggerContext::naxx40_horsemen_restore_stance;
        creators["naxx40 horsemen tank world buffs"] = &RaidNaxxTriggerContext::naxx40_horsemen_tank_world_buffs;
        creators["naxx40 horsemen opening eat"] = &RaidNaxxTriggerContext::naxx40_horsemen_opening_eat;
        creators["naxx40 horsemen opening drink"] = &RaidNaxxTriggerContext::naxx40_horsemen_opening_drink;
        creators["four horsemen 40 assign"] = &RaidNaxxTriggerContext::four_horsemen_40_assign;
        creators["four horsemen 40 avoid void zone"] = &RaidNaxxTriggerContext::four_horsemen_40_avoid_void_zone;
        creators["four horsemen 40 soak meteor"] = &RaidNaxxTriggerContext::four_horsemen_40_soak_meteor;
        creators["four horsemen 40 clear marks"] = &RaidNaxxTriggerContext::four_horsemen_40_clear_marks;
        creators["four horsemen 40 cover rear tank"] = &RaidNaxxTriggerContext::four_horsemen_40_cover_rear_tank;
        creators["four horsemen 40 control tank"] = &RaidNaxxTriggerContext::four_horsemen_40_control_tank;
        creators["four horsemen 40 position"] = &RaidNaxxTriggerContext::four_horsemen_40_position;
        creators["four horsemen 40 attack"] = &RaidNaxxTriggerContext::four_horsemen_40_attack;

        creators["sapphiron ground"] = &RaidNaxxTriggerContext::sapphiron_ground;
        creators["sapphiron flight"] = &RaidNaxxTriggerContext::sapphiron_flight;
        creators["sapphiron 40 blizzard"] = &RaidNaxxTriggerContext::sapphiron_40_blizzard;
        creators["sapphiron frost resistance trigger"] = &RaidNaxxTriggerContext::sapphiron_frost_resistance;
        creators["sapphiron frost resistance totem trigger"] = &RaidNaxxTriggerContext::sapphiron_frost_totem;

        creators["kel'thuzad"] = &RaidNaxxTriggerContext::kelthuzad;
        creators["kel'thuzad detonate mana"] = &RaidNaxxTriggerContext::kelthuzad_detonate_mana;
        creators["kel'thuzad 40 shackle"] = &RaidNaxxTriggerContext::kelthuzad_40_shackle;

        creators["anub'rekhan"] = &RaidNaxxTriggerContext::anubrekhan;
        creators["faerlina"] = &RaidNaxxTriggerContext::faerlina;
        creators["faerlina 40"] = &RaidNaxxTriggerContext::faerlina_40;
        creators["naxx 40 spider trash"] = &RaidNaxxTriggerContext::naxx_40_spider_trash;
        creators["naxx 40 spider acolyte casting"] = &RaidNaxxTriggerContext::naxx_40_spider_acolyte_casting;
        creators["naxx 40 military whirlwind"] = &RaidNaxxTriggerContext::naxx_40_military_whirlwind;
        creators["maexxna"] = &RaidNaxxTriggerContext::maexxna;
        creators["maexxna melee"] = &RaidNaxxTriggerContext::maexxna_melee;
        creators["maexxna 40 web wrap"] = &RaidNaxxTriggerContext::maexxna_40_web_wrap;
        creators["maexxna 40 web spray soon"] = &RaidNaxxTriggerContext::maexxna_40_web_spray_soon;
        creators["noth 40"] = &RaidNaxxTriggerContext::noth_40;
        creators["noth 40 curse"] = &RaidNaxxTriggerContext::noth_40_curse;
        creators["noth 40 main tank lost noth"] = &RaidNaxxTriggerContext::noth_40_main_tank_lost_noth;
        creators["noth 40 threat reset"] = &RaidNaxxTriggerContext::noth_40_threat_reset;
        creators["patchwerk 40 soaker"] = &RaidNaxxTriggerContext::patchwerk_40_soaker;
        creators["patchwerk 40 melee threat"] = &RaidNaxxTriggerContext::patchwerk_40_melee_threat;

        creators["gluth"] = &RaidNaxxTriggerContext::gluth;
        creators["gluth main tank mortal wound"] = &RaidNaxxTriggerContext::gluth_main_tank_mortal_wound;
        creators["gluth 40 frenzy"] = &RaidNaxxTriggerContext::gluth_40_frenzy;
        creators["gluth 40 fear ward"] = &RaidNaxxTriggerContext::gluth_40_fear_ward;

        creators["loatheb"] = &RaidNaxxTriggerContext::loatheb;
        creators["loatheb 40 healer idle"] = &RaidNaxxTriggerContext::loatheb_40_healer_idle;
        creators["loatheb 40 low health"] = &RaidNaxxTriggerContext::loatheb_40_low_health;
        creators["loatheb 40 inevitable doom"] = &RaidNaxxTriggerContext::loatheb_40_doom;
        creators["loatheb shadow resistance trigger"] = &RaidNaxxTriggerContext::loatheb_shadow_resistance;
    }

private:
    static Trigger* mutating_injection_melee(PlayerbotAI* botAI) { return new MutatingInjectionMeleeTrigger(botAI); }
    static Trigger* mutating_injection_ranged(PlayerbotAI* botAI) { return new MutatingInjectionRangedTrigger(botAI); }
    static Trigger* mutating_injection_removed(PlayerbotAI* botAI) { return new MutatingInjectionRemovedTrigger(botAI); }
    static Trigger* grobbulus_cloud(PlayerbotAI* botAI) { return new GrobbulusCloudTrigger(botAI); }
    static Trigger* grobbulus_40_slime_spray_melee(PlayerbotAI* botAI)
    {
        return new Grobbulus40SlimeSprayMeleeTrigger(botAI);
    }
    static Trigger* grobbulus_40_slime_spray_ranged(PlayerbotAI* botAI)
    {
        return new Grobbulus40SlimeSprayRangedTrigger(botAI);
    }
    static Trigger* grobbulus_40_cloud_danger(PlayerbotAI* botAI) { return new Grobbulus40CloudDangerTrigger(botAI); }
    static Trigger* heigan_melee(PlayerbotAI* botAI) { return new HeiganMeleeTrigger(botAI); }
    static Trigger* heigan_ranged(PlayerbotAI* botAI) { return new HeiganRangedTrigger(botAI); }
    static Trigger* heigan_40_tunnel(PlayerbotAI* botAI) { return new Heigan40TunnelTrigger(botAI); }

    static Trigger* thaddius_phase_pet(PlayerbotAI* botAI) { return new ThaddiusPhasePetTrigger(botAI); }
    static Trigger* thaddius_phase_pet_lose_aggro(PlayerbotAI* botAI) { return new ThaddiusPhasePetLoseAggroTrigger(botAI); }
    static Trigger* thaddius_phase_transition(PlayerbotAI* botAI) { return new ThaddiusPhaseTransitionTrigger(botAI); }
    static Trigger* thaddius_phase_thaddius(PlayerbotAI* botAI) { return new ThaddiusPhaseThaddiusTrigger(botAI); }
    static Trigger* thaddius_40_hold_damage(PlayerbotAI* botAI) { return new Thaddius40HoldDamageTrigger(botAI); }
    static Trigger* razuvious_tank(PlayerbotAI* botAI) { return new RazuviousTankTrigger(botAI); }
    static Trigger* razuvious_nontank(PlayerbotAI* botAI) { return new RazuviousNontankTrigger(botAI); }
    static Trigger* razuvious_40_mind_control(PlayerbotAI* botAI) { return new Razuvious40MindControlTrigger(botAI); }
    static Trigger* razuvious_40(PlayerbotAI* botAI) { return new Razuvious40Trigger(botAI); }
    static Trigger* razuvious_40_unheld(PlayerbotAI* botAI) { return new Razuvious40UnheldTrigger(botAI); }
    static Trigger* razuvious_40_main_tank_backstop(PlayerbotAI* botAI)
    {
        return new Razuvious40MainTankBackstopTrigger(botAI);
    }
    static Trigger* razuvious_40_mana_burn(PlayerbotAI* botAI) { return new Razuvious40ManaBurnTrigger(botAI); }

    static Trigger* four_horsemen_attractors(PlayerbotAI* botAI) { return new FourHorsemenAttractorsTrigger(botAI); }
    static Trigger* four_horsemen_except_attractors(PlayerbotAI* botAI) { return new FourHorsemenExceptAttractorsTrigger(botAI); }
    static Trigger* naxx40_horsemen_prepare_opening(PlayerbotAI* botAI)
    {
        return new FourHorsemen40OpeningTrigger(botAI, "naxx40 horsemen prepare opening",
                                                FourHorsemen40Opening::CanDriveOpening);
    }
    static Trigger* naxx40_horsemen_stage_pull_holder(PlayerbotAI* botAI)
    {
        return new FourHorsemen40OpeningTrigger(botAI, "naxx40 horsemen stage pull holder",
                                                FourHorsemen40Opening::ShouldStagePullHolder);
    }
    static Trigger* naxx40_horsemen_coordinated_pull(PlayerbotAI* botAI)
    {
        return new FourHorsemen40OpeningTrigger(botAI, "naxx40 horsemen coordinated pull",
                                                FourHorsemen40Opening::IsOpeningReadyForPull);
    }
    static Trigger* naxx40_horsemen_restore_stance(PlayerbotAI* botAI)
    {
        return new FourHorsemen40OpeningTrigger(botAI, "naxx40 horsemen restore stance",
                                                FourHorsemen40Opening::HasStanceToRestore);
    }
    static Trigger* naxx40_horsemen_tank_world_buffs(PlayerbotAI* botAI)
    {
        return new FourHorsemen40OpeningTrigger(botAI, "naxx40 horsemen tank world buffs",
                                                FourHorsemen40Opening::HasTankWorldBuffs);
    }
    static Trigger* naxx40_horsemen_opening_eat(PlayerbotAI* botAI)
    {
        return new FourHorsemen40OpeningTrigger(botAI, "naxx40 horsemen opening eat",
                                                FourHorsemen40Opening::NeedsOpeningFood);
    }
    static Trigger* naxx40_horsemen_opening_drink(PlayerbotAI* botAI)
    {
        return new FourHorsemen40OpeningTrigger(botAI, "naxx40 horsemen opening drink",
                                                FourHorsemen40Opening::NeedsOpeningDrink);
    }
    static Trigger* four_horsemen_40_assign(PlayerbotAI* botAI)
    {
        return new FourHorsemen40JobTrigger(botAI, FourHorsemen40::Job::Assign);
    }
    static Trigger* four_horsemen_40_avoid_void_zone(PlayerbotAI* botAI)
    {
        return new FourHorsemen40JobTrigger(botAI, FourHorsemen40::Job::VoidZone);
    }
    static Trigger* four_horsemen_40_soak_meteor(PlayerbotAI* botAI)
    {
        return new FourHorsemen40JobTrigger(botAI, FourHorsemen40::Job::Meteor);
    }
    static Trigger* four_horsemen_40_clear_marks(PlayerbotAI* botAI)
    {
        return new FourHorsemen40JobTrigger(botAI, FourHorsemen40::Job::ClearMarks);
    }
    static Trigger* four_horsemen_40_cover_rear_tank(PlayerbotAI* botAI)
    {
        return new FourHorsemen40JobTrigger(botAI, FourHorsemen40::Job::RearTankCoverage);
    }
    static Trigger* four_horsemen_40_control_tank(PlayerbotAI* botAI)
    {
        return new FourHorsemen40JobTrigger(botAI, FourHorsemen40::Job::TankControl);
    }
    static Trigger* four_horsemen_40_position(PlayerbotAI* botAI)
    {
        return new FourHorsemen40JobTrigger(botAI, FourHorsemen40::Job::Position);
    }
    static Trigger* four_horsemen_40_attack(PlayerbotAI* botAI)
    {
        return new FourHorsemen40JobTrigger(botAI, FourHorsemen40::Job::Attack);
    }

    static Trigger* sapphiron_ground(PlayerbotAI* botAI) { return new SapphironGroundTrigger(botAI); }
    static Trigger* sapphiron_flight(PlayerbotAI* botAI) { return new SapphironFlightTrigger(botAI); }
    static Trigger* sapphiron_40_blizzard(PlayerbotAI* botAI) { return new Sapphiron40BlizzardTrigger(botAI); }
    static Trigger* sapphiron_frost_resistance(PlayerbotAI* botAI)
    {
        return new BossFrostResistanceTrigger(botAI, "sapphiron");
    }
    static Trigger* sapphiron_frost_totem(PlayerbotAI* botAI)
    {
        return new BossFrostResistanceTotemTrigger(botAI, "sapphiron");
    }
    static Trigger* kelthuzad(PlayerbotAI* botAI) { return new KelthuzadTrigger(botAI); }
    static Trigger* kelthuzad_detonate_mana(PlayerbotAI* botAI) { return new KelthuzadDetonateManaTrigger(botAI); }
    static Trigger* kelthuzad_40_shackle(PlayerbotAI* botAI) { return new Kelthuzad40ShackleTrigger(botAI); }
    static Trigger* anubrekhan(PlayerbotAI* botAI) { return new AnubrekhanTrigger(botAI); }
    static Trigger* faerlina(PlayerbotAI* botAI) { return new FaerlinaTrigger(botAI); }
    static Trigger* faerlina_40(PlayerbotAI* botAI) { return new Faerlina40Trigger(botAI); }
    static Trigger* naxx_40_spider_trash(PlayerbotAI* botAI) { return new Naxx40SpiderTrashTrigger(botAI); }
    static Trigger* naxx_40_spider_acolyte_casting(PlayerbotAI* botAI)
    {
        return new Naxx40SpiderAcolyteCastingTrigger(botAI);
    }
    static Trigger* naxx_40_military_whirlwind(PlayerbotAI* botAI) { return new Naxx40MilitaryWhirlwindTrigger(botAI); }
    static Trigger* maexxna(PlayerbotAI* botAI) { return new MaexxnaTrigger(botAI); }
    static Trigger* maexxna_melee(PlayerbotAI* botAI) { return new MaexxnaMeleeTrigger(botAI); }
    static Trigger* maexxna_40_web_wrap(PlayerbotAI* botAI) { return new Maexxna40WebWrapTrigger(botAI); }
    static Trigger* maexxna_40_web_spray_soon(PlayerbotAI* botAI) { return new Maexxna40WebSpraySoonTrigger(botAI); }
    static Trigger* noth_40(PlayerbotAI* botAI) { return new Noth40Trigger(botAI); }
    static Trigger* noth_40_curse(PlayerbotAI* botAI) { return new Noth40CurseTrigger(botAI); }
    static Trigger* noth_40_main_tank_lost_noth(PlayerbotAI* botAI) { return new Noth40MainTankLostNothTrigger(botAI); }
    static Trigger* noth_40_threat_reset(PlayerbotAI* botAI) { return new Noth40ThreatResetTrigger(botAI); }
    static Trigger* patchwerk_40_soaker(PlayerbotAI* botAI) { return new Patchwerk40SoakerTrigger(botAI); }
    static Trigger* patchwerk_40_melee_threat(PlayerbotAI* botAI) { return new Patchwerk40MeleeThreatTrigger(botAI); }
    static Trigger* gluth(PlayerbotAI* botAI) { return new GluthTrigger(botAI); }
    static Trigger* gluth_main_tank_mortal_wound(PlayerbotAI* botAI) { return new GluthMainTankMortalWoundTrigger(botAI); }
    static Trigger* gluth_40_frenzy(PlayerbotAI* botAI) { return new Gluth40FrenzyTrigger(botAI); }
    static Trigger* gluth_40_fear_ward(PlayerbotAI* botAI) { return new Gluth40FearWardTrigger(botAI); }
    static Trigger* loatheb(PlayerbotAI* botAI) { return new LoathebTrigger(botAI); }
    static Trigger* loatheb_40_healer_idle(PlayerbotAI* botAI) { return new Loatheb40HealerIdleTrigger(botAI); }
    static Trigger* loatheb_40_low_health(PlayerbotAI* botAI) { return new Loatheb40LowHealthTrigger(botAI); }
    static Trigger* loatheb_40_doom(PlayerbotAI* botAI) { return new Loatheb40DoomTrigger(botAI); }
    static Trigger* loatheb_shadow_resistance(PlayerbotAI* botAI)
    {
        return new BossShadowResistanceTrigger(botAI, "loatheb");
    }
};

#endif
