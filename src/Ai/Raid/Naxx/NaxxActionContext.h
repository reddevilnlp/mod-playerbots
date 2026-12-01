/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_NAXXACTIONCONTEXT_H
#define PLAYERBOTS_NAXXACTIONCONTEXT_H

#include "Action.h"
#include "BossAuraActions.h"
#include "FourHorsemen40Opening.h"
#include "NamedObjectContext.h"
#include "NaxxActions.h"

class RaidNaxxActionContext : public NamedObjectContext<Action>
{
public:
    RaidNaxxActionContext()
    {
        creators["grobbulus go behind the boss"] = &RaidNaxxActionContext::go_behind_the_boss;
        creators["rotate grobbulus"] = &RaidNaxxActionContext::rotate_grobbulus;
        creators["grobbulus move center"] = &RaidNaxxActionContext::grobbulus_move_center;
        creators["grobbulus move away"] = &RaidNaxxActionContext::grobbulus_move_away;
        creators["grobbulus 40 flank"] = &RaidNaxxActionContext::grobbulus_40_flank;
        creators["grobbulus 40 leave cloud"] = &RaidNaxxActionContext::grobbulus_40_leave_cloud;

        creators["heigan dance melee"] = &RaidNaxxActionContext::heigan_dance_melee;
        creators["heigan dance ranged"] = &RaidNaxxActionContext::heigan_dance_ranged;
        creators["heigan 40 tunnel hold"] = &RaidNaxxActionContext::heigan_40_tunnel_hold;
        creators["heigan 40 tunnel attack"] = &RaidNaxxActionContext::heigan_40_tunnel_attack;
        creators["thaddius attack nearest pet"] = &RaidNaxxActionContext::thaddius_attack_nearest_pet;
        // creators["thaddius melee to place"] = &RaidNaxxActionContext::thaddius_tank_to_place;
        // creators["thaddius ranged to place"] = &RaidNaxxActionContext::thaddius_ranged_to_place;
        creators["thaddius move to platform"] = &RaidNaxxActionContext::thaddius_move_to_platform;
        creators["thaddius move polarity"] = &RaidNaxxActionContext::thaddius_move_polarity;
        creators["thaddius 40 stop damage"] = &RaidNaxxActionContext::thaddius_40_stop_damage;

        creators["razuvious use obedience crystal"] = &RaidNaxxActionContext::razuvious_use_obedience_crystal;
        creators["razuvious target"] = &RaidNaxxActionContext::razuvious_target;
        creators["razuvious 40 mind control"] = &RaidNaxxActionContext::razuvious_40_mind_control;
        creators["razuvious 40 choose target"] = &RaidNaxxActionContext::razuvious_40_choose_target;
        creators["razuvious 40 hold attack"] = &RaidNaxxActionContext::razuvious_40_hold_attack;
        creators["razuvious 40 avoid mana burn"] = &RaidNaxxActionContext::razuvious_40_avoid_mana_burn;

        creators["four horsemen attract alternatively"] = &RaidNaxxActionContext::four_horsemen_attract_alternatively;
        creators["four horsemen attack in order"] = &RaidNaxxActionContext::four_horsemen_attack_in_order;
        creators["naxx40 horsemen prepare opening"] = &RaidNaxxActionContext::naxx40_horsemen_prepare_opening;
        creators["naxx40 horsemen stage pull holder"] = &RaidNaxxActionContext::naxx40_horsemen_stage_pull_holder;
        creators["naxx40 horsemen coordinated pull"] = &RaidNaxxActionContext::naxx40_horsemen_coordinated_pull;
        creators["naxx40 horsemen restore stance"] = &RaidNaxxActionContext::naxx40_horsemen_restore_stance;
        creators["naxx40 horsemen tank world buffs"] = &RaidNaxxActionContext::naxx40_horsemen_tank_world_buffs;
        creators["naxx40 horsemen opening eat"] = &RaidNaxxActionContext::naxx40_horsemen_opening_eat;
        creators["naxx40 horsemen opening drink"] = &RaidNaxxActionContext::naxx40_horsemen_opening_drink;
        creators["four horsemen 40 assign"] = &RaidNaxxActionContext::four_horsemen_40_assign;
        creators["four horsemen 40 avoid void zone"] = &RaidNaxxActionContext::four_horsemen_40_avoid_void_zone;
        creators["four horsemen 40 soak meteor"] = &RaidNaxxActionContext::four_horsemen_40_soak_meteor;
        creators["four horsemen 40 clear marks"] = &RaidNaxxActionContext::four_horsemen_40_clear_marks;
        creators["four horsemen 40 cover rear tank"] = &RaidNaxxActionContext::four_horsemen_40_cover_rear_tank;
        creators["four horsemen 40 control tank"] = &RaidNaxxActionContext::four_horsemen_40_control_tank;
        creators["four horsemen 40 position"] = &RaidNaxxActionContext::four_horsemen_40_position;
        creators["four horsemen 40 attack"] = &RaidNaxxActionContext::four_horsemen_40_attack;

        creators["sapphiron ground position"] = &RaidNaxxActionContext::sapphiron_ground_position;
        creators["sapphiron flight position"] = &RaidNaxxActionContext::sapphiron_flight_position;
        creators["sapphiron 40 leave blizzard"] = &RaidNaxxActionContext::sapphiron_40_leave_blizzard;
        creators["sapphiron frost resistance action"] = &RaidNaxxActionContext::sapphiron_frost_resistance;
        creators["sapphiron frost resistance totem action"] = &RaidNaxxActionContext::sapphiron_frost_totem;

        creators["kel'thuzad choose target"] = &RaidNaxxActionContext::kelthuzad_choose_target;
        creators["kel'thuzad position"] = &RaidNaxxActionContext::kelthuzad_position;
        creators["kel'thuzad detonate mana"] = &RaidNaxxActionContext::kelthuzad_detonate_mana;
        creators["kel'thuzad 40 shackle"] = &RaidNaxxActionContext::kelthuzad_40_shackle;

        creators["anub'rekhan choose target"] = &RaidNaxxActionContext::anubrekhan_choose_target;
        creators["anub'rekhan position"] = &RaidNaxxActionContext::anubrekhan_position;
        creators["faerlina 40 choose target"] = &RaidNaxxActionContext::faerlina_40_choose_target;
        creators["faerlina 40 hold worshipper"] = &RaidNaxxActionContext::faerlina_40_hold_worshipper;
        creators["naxx 40 spider trash choose target"] = &RaidNaxxActionContext::naxx_40_spider_trash_choose_target;
        creators["naxx 40 interrupt spider acolyte"] = &RaidNaxxActionContext::naxx_40_interrupt_spider_acolyte;
        creators["naxx 40 military stay clear"] = &RaidNaxxActionContext::naxx_40_military_stay_clear;
        creators["maexxna 40 attack web wrap"] = &RaidNaxxActionContext::maexxna_40_attack_web_wrap;
        creators["maexxna 40 web spray hot"] = &RaidNaxxActionContext::maexxna_40_web_spray_hot;
        creators["noth 40 choose target"] = &RaidNaxxActionContext::noth_40_choose_target;
        creators["noth 40 remove curse"] = &RaidNaxxActionContext::noth_40_remove_curse;
        creators["noth 40 hold attack"] = &RaidNaxxActionContext::noth_40_hold_attack;

        creators["gluth choose target"] = &RaidNaxxActionContext::gluth_choose_target;
        creators["gluth position"] = &RaidNaxxActionContext::gluth_position;
        creators["gluth slowdown"] = &RaidNaxxActionContext::gluth_slowdown;
        creators["gluth 40 tranquilizing shot"] = &RaidNaxxActionContext::gluth_40_tranquilizing_shot;
        creators["gluth 40 fear ward"] = &RaidNaxxActionContext::gluth_40_fear_ward;

        creators["patchwerk 40 soak"] = &RaidNaxxActionContext::patchwerk_40_soak;
        creators["patchwerk 40 step out"] = &RaidNaxxActionContext::patchwerk_40_step_out;

        creators["loatheb position"] = &RaidNaxxActionContext::loatheb_position;
        creators["loatheb choose target"] = &RaidNaxxActionContext::loatheb_choose_target;
        creators["loatheb 40 healer attack"] = &RaidNaxxActionContext::loatheb_40_healer_attack;
        creators["loatheb 40 shadow protection potion"] = &RaidNaxxActionContext::loatheb_40_shadow_potion;
        creators["loatheb shadow resistance action"] = &RaidNaxxActionContext::loatheb_shadow_resistance;
    }

private:
    static Action* go_behind_the_boss(PlayerbotAI* botAI) { return new GrobbulusGoBehindAction(botAI); }
    static Action* rotate_grobbulus(PlayerbotAI* botAI) { return new GrobbulusRotateAction(botAI); }
    static Action* grobbulus_move_center(PlayerbotAI* botAI) { return new GrobbulusMoveCenterAction(botAI); }
    static Action* grobbulus_move_away(PlayerbotAI* botAI) { return new GrobbulusMoveAwayAction(botAI); }
    static Action* grobbulus_40_flank(PlayerbotAI* botAI) { return new Grobbulus40FlankAction(botAI); }
    static Action* grobbulus_40_leave_cloud(PlayerbotAI* botAI) { return new Grobbulus40LeaveCloudAction(botAI); }
    static Action* heigan_dance_melee(PlayerbotAI* botAI) { return new HeiganDanceAction(botAI, false); }
    static Action* heigan_dance_ranged(PlayerbotAI* botAI) { return new HeiganDanceAction(botAI, true); }
    static Action* heigan_40_tunnel_hold(PlayerbotAI* botAI) { return new Heigan40TunnelHoldAction(botAI); }
    static Action* heigan_40_tunnel_attack(PlayerbotAI* botAI) { return new Heigan40TunnelAttackAction(botAI); }
    static Action* thaddius_attack_nearest_pet(PlayerbotAI* botAI) { return new ThaddiusAttackNearestPetAction(botAI); }
    // static Action* thaddius_tank_to_place(PlayerbotAI* botAI) { return new ThaddiusMeleeToPlaceAction(botAI); }
    // static Action* thaddius_ranged_to_place(PlayerbotAI* botAI) { return new ThaddiusRangedToPlaceAction(botAI); }
    static Action* thaddius_move_to_platform(PlayerbotAI* botAI) { return new ThaddiusMoveToPlatformAction(botAI); }
    static Action* thaddius_move_polarity(PlayerbotAI* botAI) { return new ThaddiusMovePolarityAction(botAI); }
    static Action* thaddius_40_stop_damage(PlayerbotAI* botAI) { return new Thaddius40StopDamageAction(botAI); }
    static Action* razuvious_target(PlayerbotAI* botAI) { return new RazuviousTargetAction(botAI); }
    static Action* razuvious_use_obedience_crystal(PlayerbotAI* botAI)
    {
        return new RazuviousUseObedienceCrystalAction(botAI);
    }
    static Action* razuvious_40_mind_control(PlayerbotAI* botAI) { return new Razuvious40MindControlAction(botAI); }
    static Action* razuvious_40_choose_target(PlayerbotAI* botAI) { return new Razuvious40ChooseTargetAction(botAI); }
    static Action* razuvious_40_hold_attack(PlayerbotAI* botAI) { return new Razuvious40HoldAttackAction(botAI); }
    static Action* razuvious_40_avoid_mana_burn(PlayerbotAI* botAI)
    {
        return new Razuvious40AvoidManaBurnAction(botAI);
    }
    static Action* four_horsemen_attract_alternatively(PlayerbotAI* botAI) { return new FourHorsemenAttractAlternativelyAction(botAI); }
    static Action* four_horsemen_attack_in_order(PlayerbotAI* botAI) { return new FourHorsemenAttackInOrderAction(botAI); }
    static Action* naxx40_horsemen_prepare_opening(PlayerbotAI* botAI)
    {
        return new FourHorsemen40PrepareOpeningAction(botAI);
    }
    static Action* naxx40_horsemen_stage_pull_holder(PlayerbotAI* botAI)
    {
        return new FourHorsemen40StagePullHolderAction(botAI);
    }
    static Action* naxx40_horsemen_coordinated_pull(PlayerbotAI* botAI)
    {
        return new FourHorsemen40CoordinatedPullAction(botAI);
    }
    static Action* naxx40_horsemen_restore_stance(PlayerbotAI* botAI)
    {
        return new FourHorsemen40RestoreStanceAction(botAI);
    }
    static Action* naxx40_horsemen_tank_world_buffs(PlayerbotAI* botAI)
    {
        return new FourHorsemen40TankWorldBuffsAction(botAI);
    }
    static Action* naxx40_horsemen_opening_eat(PlayerbotAI* botAI)
    {
        return new FourHorsemen40OpeningRestAction<EatAction>(botAI, "naxx40 horsemen opening eat",
                                                              FourHorsemen40Opening::NeedsOpeningFood);
    }
    static Action* naxx40_horsemen_opening_drink(PlayerbotAI* botAI)
    {
        return new FourHorsemen40OpeningRestAction<DrinkAction>(botAI, "naxx40 horsemen opening drink",
                                                                FourHorsemen40Opening::NeedsOpeningDrink);
    }
    static Action* four_horsemen_40_assign(PlayerbotAI* botAI)
    {
        return new FourHorsemen40::AssignHorsemenAction(botAI);
    }
    static Action* four_horsemen_40_avoid_void_zone(PlayerbotAI* botAI)
    {
        return new FourHorsemen40JobAction(botAI, FourHorsemen40::Job::VoidZone);
    }
    static Action* four_horsemen_40_soak_meteor(PlayerbotAI* botAI)
    {
        return new FourHorsemen40JobAction(botAI, FourHorsemen40::Job::Meteor);
    }
    static Action* four_horsemen_40_clear_marks(PlayerbotAI* botAI)
    {
        return new FourHorsemen40JobAction(botAI, FourHorsemen40::Job::ClearMarks);
    }
    static Action* four_horsemen_40_cover_rear_tank(PlayerbotAI* botAI)
    {
        return new FourHorsemen40JobAction(botAI, FourHorsemen40::Job::RearTankCoverage);
    }
    static Action* four_horsemen_40_control_tank(PlayerbotAI* botAI)
    {
        return new FourHorsemen40JobAction(botAI, FourHorsemen40::Job::TankControl);
    }
    static Action* four_horsemen_40_position(PlayerbotAI* botAI)
    {
        return new FourHorsemen40JobAction(botAI, FourHorsemen40::Job::Position);
    }
    static Action* four_horsemen_40_attack(PlayerbotAI* botAI)
    {
        return new FourHorsemen40JobAction(botAI, FourHorsemen40::Job::Attack);
    }
    // static Action* sapphiron_ground_main_tank_position(PlayerbotAI* botAI) { return new
    // SapphironGroundMainTankPositionAction(botAI); }
    static Action* sapphiron_ground_position(PlayerbotAI* botAI) { return new SapphironGroundPositionAction(botAI); }
    static Action* sapphiron_flight_position(PlayerbotAI* botAI) { return new SapphironFlightPositionAction(botAI); }
    static Action* sapphiron_40_leave_blizzard(PlayerbotAI* botAI) { return new Sapphiron40LeaveBlizzardAction(botAI); }
    static Action* sapphiron_frost_resistance(PlayerbotAI* botAI)
    {
        return new BossFrostResistanceAction(botAI, "sapphiron");
    }
    static Action* sapphiron_frost_totem(PlayerbotAI* botAI)
    {
        return new BossFrostResistanceTotemAction(botAI, "sapphiron");
    }
    // static Action* sapphiron_avoid_chill(PlayerbotAI* botAI) { return new SapphironAvoidChillAction(botAI); }
    static Action* kelthuzad_choose_target(PlayerbotAI* botAI) { return new KelthuzadChooseTargetAction(botAI); }
    static Action* kelthuzad_position(PlayerbotAI* botAI) { return new KelthuzadPositionAction(botAI); }
    static Action* kelthuzad_detonate_mana(PlayerbotAI* botAI) { return new KelthuzadDetonateManaAction(botAI); }
    static Action* kelthuzad_40_shackle(PlayerbotAI* botAI) { return new Kelthuzad40ShackleAction(botAI); }
    static Action* anubrekhan_choose_target(PlayerbotAI* botAI) { return new AnubrekhanChooseTargetAction(botAI); }
    static Action* anubrekhan_position(PlayerbotAI* botAI) { return new AnubrekhanPositionAction(botAI); }
    static Action* faerlina_40_choose_target(PlayerbotAI* botAI) { return new Faerlina40ChooseTargetAction(botAI); }
    static Action* faerlina_40_hold_worshipper(PlayerbotAI* botAI)
    {
        return new Faerlina40HoldWorshipperAction(botAI);
    }
    static Action* naxx_40_spider_trash_choose_target(PlayerbotAI* botAI)
    {
        return new Naxx40SpiderTrashChooseTargetAction(botAI);
    }
    static Action* naxx_40_interrupt_spider_acolyte(PlayerbotAI* botAI)
    {
        return new Naxx40InterruptSpiderAcolyteAction(botAI);
    }
    static Action* naxx_40_military_stay_clear(PlayerbotAI* botAI) { return new Naxx40MilitaryStayClearAction(botAI); }
    static Action* maexxna_40_attack_web_wrap(PlayerbotAI* botAI) { return new Maexxna40AttackWebWrapAction(botAI); }
    static Action* maexxna_40_web_spray_hot(PlayerbotAI* botAI) { return new Maexxna40WebSprayHotAction(botAI); }
    static Action* noth_40_choose_target(PlayerbotAI* botAI) { return new Noth40ChooseTargetAction(botAI); }
    static Action* noth_40_remove_curse(PlayerbotAI* botAI) { return new Noth40RemoveCurseAction(botAI); }
    static Action* noth_40_hold_attack(PlayerbotAI* botAI) { return new Noth40HoldAttackAction(botAI); }
    static Action* gluth_choose_target(PlayerbotAI* botAI) { return new GluthChooseTargetAction(botAI); }
    static Action* gluth_position(PlayerbotAI* botAI) { return new GluthPositionAction(botAI); }
    static Action* gluth_slowdown(PlayerbotAI* botAI) { return new GluthSlowdownAction(botAI); }
    static Action* gluth_40_tranquilizing_shot(PlayerbotAI* botAI) { return new Gluth40TranquilizingShotAction(botAI); }
    static Action* gluth_40_fear_ward(PlayerbotAI* botAI) { return new Gluth40FearWardAction(botAI); }
    static Action* patchwerk_40_soak(PlayerbotAI* botAI) { return new Patchwerk40SoakAction(botAI); }
    static Action* patchwerk_40_step_out(PlayerbotAI* botAI) { return new Patchwerk40StepOutAction(botAI); }
    static Action* loatheb_position(PlayerbotAI* botAI) { return new LoathebPositionAction(botAI); }
    static Action* loatheb_choose_target(PlayerbotAI* botAI) { return new LoathebChooseTargetAction(botAI); }
    static Action* loatheb_40_healer_attack(PlayerbotAI* botAI) { return new Loatheb40HealerAttackAction(botAI); }
    static Action* loatheb_40_shadow_potion(PlayerbotAI* botAI)
    {
        return new Loatheb40ShadowProtectionPotionAction(botAI);
    }
    static Action* loatheb_shadow_resistance(PlayerbotAI* botAI)
    {
        return new BossShadowResistanceAction(botAI, "loatheb");
    }
};

#endif
