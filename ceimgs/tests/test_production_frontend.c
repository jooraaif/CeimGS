/*
 CeimGS - Production frontend regression tests

 Exercise integrated game state, frontend transitions, controls and enhancements.
 See LEGAL.md for copyright and licensing information.
*/

#ifdef NDEBUG
#undef NDEBUG /* Keep regression assertions active in Release builds too. */
#endif
#include "commands.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"
#include "enhanced/winged_man.h"
#include "enhanced/ground_warrior.h"
#include "enemies/rastan_dcbskel_scheduler.h"
#include "enhanced/kemmler.h"
#include "enemies/rastan_snake_scheduler.h"
#include "enemies/rastan_ground_warrior_scheduler.h"
#include "water_animation.h"
#include "enemies/rastan_resident_ground_warriors.h"
#include "rastan_lzw.h"
#include "rastan_pause.h"
#include "rastan_visible_viewport.h"
#include "quit_menu.h"
#include "settings.h"
#include "controller_input.h"
#include "progression/rastan_checkpoints.h"
#include "mechanics/rastan_cyclic_upward_runtime.h"

/* Read the synthetic test page as Apple IIgs SHR 4-bit pixels. */
static unsigned pixel(const uint8_t *page,unsigned x,unsigned y)
{
    uint8_t b=page[0x2000u+y*160u+x/2u];
    return (x&1u)!=0u ? (unsigned)(b&15u) : (unsigned)(b>>4u);
}

static int joystick_default_overlay(CeimGSGame *game,uint8_t *page)
{
    return CeimGS_GameJoystickOverlay(game,page,0);
}

static void verify_actor_presentation(void)
{
    CeimGSActorPresentationSample sample={0};
    uint16_t out=0u;
    const uint16_t origin=(uint16_t)(0x2000u+80u*160u+64u);
    sample.previousX=100u;sample.x=104u;
    sample.previousY=70u;sample.y=72u;
    /* A camera and actor moving together must not oscillate on screen. */
    assert(CeimGS_ActorPresentationAddress(&sample,0u,origin,4,2,&out) && out==origin);
    assert(CeimGS_ActorPresentationAddress(&sample,500u,origin,2,1,&out) && out==origin);
    assert(CeimGS_ActorPresentationAddress(&sample,1000u,origin,0,0,&out) && out==origin);
    /* Independent motion with fixed camera, including both signed directions. */
    assert(CeimGS_ActorPresentationAddress(&sample,500u,origin,0,0,&out) && out==origin-162u);
    sample.previousX=104u;sample.x=100u;sample.previousY=72u;sample.y=70u;
    assert(CeimGS_ActorPresentationAddress(&sample,500u,origin,0,0,&out) && out==origin+162u);
    assert(!CeimGS_ActorPresentationAddress(&sample,0u,(uint16_t)(origin+95u),0,0,&out));
    assert(!CeimGS_ActorPresentationAddress(&sample,0u,(uint16_t)(0x2000u+199u*160u+64u),0,0,&out));
    /* Unlinked/new actors do not interpolate from unrelated positions. */
    sample.previousX=sample.x;sample.previousY=sample.y;
    assert(CeimGS_ActorPresentationAddress(&sample,0u,origin,0,0,&out) && out==origin);

    /* A complete current pose must be identical at the endpoint, even
     * at the first/last admissible native origin in every scanline. */
    sample.previousX=96u;sample.x=100u;
    sample.previousY=66u;sample.y=70u;
    for(unsigned y=0u;y<200u;++y)
        for(unsigned x=1u;x<160u;++x) {
            const uint16_t address=(uint16_t)(0x2000u+y*160u+x);
            assert(CeimGS_ActorPresentationAddress(&sample,1000u,address,0,0,&out) && out==address);
        }
    /* Every part uses the same translation, regardless of authored offset. */
    uint16_t upper=0u,lower=0u;
    assert(CeimGS_ActorPresentationAddress(&sample,500u,origin,0,0,&lower));
    assert(CeimGS_ActorPresentationAddress(&sample,500u,(uint16_t)(origin-32u*160u+8u),0,0,&upper));
    assert((uint16_t)(lower-upper)==32u*160u-8u);

    CeimGSActorPresentationSample old={0},now={0};
    old.dcb=6u;old.type=RAST_WINGED_MAN_TYPE;old.frame=20u;old.timer=0xFFFAu;old.x=96u;old.y=70u;
    now=old;now.frame=21u;now.timer=0xFFF9u;now.x=100u;now.y=66u;
    assert(CeimGS_ActorPresentationLink(&now,&old,4u,4u));
    assert(now.previousX==96u && now.previousY==70u);
    now.type=2u;
    assert(!CeimGS_ActorPresentationLink(&now,&old,4u,4u) && now.previousX==now.x && now.previousY==now.y);
    now.type=old.type;now.dcb=8u;
    assert(!CeimGS_ActorPresentationLink(&now,&old,4u,4u));
    now.dcb=old.dcb;now.frame=22u;
    assert(!CeimGS_ActorPresentationLink(&now,&old,4u,4u));
    now.frame=21u;now.timer=0xFFFFu;
    assert(!CeimGS_ActorPresentationLink(&now,&old,4u,4u));
    now.timer=0xFFF9u;now.x=101u;
    assert(!CeimGS_ActorPresentationLink(&now,&old,4u,4u));
    now.x=100u;
    assert(!CeimGS_ActorPresentationLink(&now,NULL,4u,4u) && now.previousX==now.x);
    old.frame=0xFFFFu;old.timer=0xFFFAu;now.frame=0u;now.timer=0xFFF9u;
    assert(CeimGS_ActorPresentationLink(&now,&old,4u,4u));

    /* P.01b.1: green warriors have a larger native vertical envelope,
     * but must not inherit unrelated entry positions or landing snaps. */
    old.type=RAST_GREEN_WARRIOR_TYPE;old.frame=20u;old.timer=0xFFFAu;
    old.x=100u;old.y=80u;
    now=old;now.frame=21u;now.timer=0xFFF9u;
    now.entryX=old.x;now.entryY=old.y;
    now.entryAction=RAST_GROUND_WARRIOR_STEP_UP;
    now.action=RAST_GROUND_WARRIOR_STEP_UP;now.y=72u;
    assert(CeimGS_ActorPresentationLink(&now,&old,4u,8u));
    assert(now.previousX==100u && now.previousY==80u);
    now.y=71u;
    assert(!CeimGS_ActorPresentationLink(&now,&old,4u,8u));
    now.entryAction=RAST_GROUND_WARRIOR_LEAP_RISE;
    now.action=RAST_GROUND_WARRIOR_LEAP_RISE;now.x=104u;now.y=76u;
    assert(CeimGS_ActorPresentationLink(&now,&old,4u,8u));
    assert(CeimGS_ActorPresentationAddress(&now,500u,origin,0,0,&out) &&
           out==(uint16_t)(origin+318u));
    now.entryX=101u;
    assert(!CeimGS_ActorPresentationLink(&now,&old,4u,8u) && now.previousX==now.x);
    now.entryX=old.x;now.x=old.x;now.y=86u;
    now.entryAction=RAST_GROUND_WARRIOR_FALL_CONTINUE;
    now.action=RAST_GROUND_WARRIOR_FALL_CONTINUE;
    assert(CeimGS_ActorPresentationLink(&now,&old,4u,8u));
    now.action=RAST_GROUND_WARRIOR_GROUND_MOVE;
    assert(!CeimGS_ActorPresentationLink(&now,&old,4u,8u) && now.previousY==86u);
    now.entryAction=RAST_GROUND_WARRIOR_FALL_START;now.entryStep=4u;
    assert(!CeimGS_ActorPresentationLink(&now,&old,4u,8u));
    now.action=RAST_GROUND_WARRIOR_FALL_CONTINUE;
    assert(CeimGS_ActorPresentationLink(&now,&old,4u,8u));
    old.timer=0u;now.timer=0xFFFFu;
    assert(!CeimGS_ActorPresentationLink(&now,&old,4u,8u));
    old.timer=1u;now.timer=0u;
    assert(!CeimGS_ActorPresentationLink(&now,&old,4u,8u));
    old.timer=0xFFFFu;now.timer=0xFFFEu;
    assert(CeimGS_ActorPresentationLink(&now,&old,4u,8u));

    /* Timed bats can move five units per axis in an escalated wave.
     * Raw $1A means a replacement, even if a slot/position coincides. */
    old.type=RAST_FLYING_PEST_TYPE;old.x=100u;old.y=80u;
    old.entryVariant=0x18u;old.frame=20u;old.timer=0xFFFAu;
    now=old;now.frame=21u;now.timer=0xFFF9u;
    now.entryX=old.x;now.entryY=old.y;now.entryVariant=0x18u;
    now.x=105u;now.y=75u;
    assert(CeimGS_ActorPresentationLink(&now,&old,5u,5u));
    assert(CeimGS_ActorPresentationAddress(&now,500u,origin,0,0,&out) &&
           out==(uint16_t)(origin+477u));
    now.entryVariant=0x1Au;
    assert(!CeimGS_ActorPresentationLink(&now,&old,5u,5u) &&
           now.previousX==now.x && now.previousY==now.y);
    now.entryVariant=0x18u;now.entryX=99u;
    assert(!CeimGS_ActorPresentationLink(&now,&old,5u,5u));
    now.entryX=old.x;now.x=106u;
    assert(!CeimGS_ActorPresentationLink(&now,&old,5u,5u));
    now.x=105u;old.timer=0u;now.timer=0xFFFFu;
    assert(!CeimGS_ActorPresentationLink(&now,&old,5u,5u));
    /* Native near-zero clamp is continuous, not a wrapped teleport. */
    old.timer=0xFFFAu;now.timer=0xFFF9u;
    old.x=2u;old.y=3u;now.entryX=2u;now.entryY=3u;now.x=0u;now.y=0u;
    assert(CeimGS_ActorPresentationLink(&now,&old,5u,5u));
    old.entryVariant=0x1Au;
    assert(CeimGS_ActorPresentationLink(&now,&old,5u,5u)); /* Second swarm pose. */

    /* Fixed small bats use the same capture but can double velocity.
     * Their variants must not link to each other or the timed wave. */
    old.x=100u;old.y=80u;old.entryVariant=0u;
    now.entryX=100u;now.entryY=80u;now.x=106u;now.y=74u;now.entryVariant=0u;
    assert(CeimGS_ActorPresentationLink(&now,&old,6u,6u));
    assert(CeimGS_ActorPresentationAddress(&now,500u,origin,0,0,&out) &&
           out==(uint16_t)(origin+477u));
    now.entryVariant=8u;
    assert(!CeimGS_ActorPresentationLink(&now,&old,6u,6u));
    old.entryVariant=8u;
    assert(CeimGS_ActorPresentationLink(&now,&old,6u,6u));
    now.entryVariant=0x10u;old.entryVariant=0x10u;
    assert(CeimGS_ActorPresentationLink(&now,&old,6u,6u));

    old.type=RAST_BAT_TYPE;now.type=RAST_BAT_TYPE;
    now.x=104u;now.y=76u;
    assert(CeimGS_ActorPresentationLink(&now,&old,4u,4u));
    now.entryY=81u;
    assert(!CeimGS_ActorPresentationLink(&now,&old,4u,4u));
    now.entryY=80u;old.timer=0u;now.timer=0xFFFFu;
    assert(!CeimGS_ActorPresentationLink(&now,&old,4u,4u));

    /* A pre-move projectile's previous native exit is not its draw origin. */
    old=(CeimGSActorPresentationSample){0};now=old;
    old.dcb=6u;old.type=0x10u;old.kind=CEIMGS_POSE_PREMOVE;old.part=1u;
    old.frame=20u;old.timer=0xFFFAu;old.x=100u;old.y=80u;
    old.nativeEndX=108u;old.nativeEndY=80u;
    now=old;now.frame=21u;now.timer=0xFFF9u;
    now.entryX=108u;now.entryY=80u;now.x=108u;now.y=80u;
    now.nativeEndX=116u;
    assert(CeimGS_ActorPresentationLink(&now,&old,8u,14u));
    assert(now.previousX==100u && now.previousY==80u);
    assert(CeimGS_ActorPresentationAddress(&now,500u,origin,0,0,&out) &&
           out==(uint16_t)(origin-4u));
    now.part=2u;
    assert(!CeimGS_ActorPresentationLink(&now,&old,8u,14u));
    now.part=1u;now.entryX=109u;
    assert(!CeimGS_ActorPresentationLink(&now,&old,8u,14u));

    /* Sword crouch, landing, and similar pose changes stay discrete. */
    old.type=0x1Eu;old.kind=CEIMGS_POSE_BODY;old.nativeEndX=100u;
    old.action=2u;old.endVariant=0u;now=old;now.frame=21u;now.timer=0xFFF9u;
    now.entryX=100u;now.entryY=80u;now.entryAction=2u;now.x=104u;now.y=76u;
    assert(CeimGS_ActorPresentationLink(&now,&old,4u,16u));
    now.action=0u;
    assert(!CeimGS_ActorPresentationLink(&now,&old,4u,16u));
    now.action=2u;now.endVariant=6u;
    assert(!CeimGS_ActorPresentationLink(&now,&old,4u,16u));

    /* Fixed-base mechanism: independent draw origin, stable segment count. */
    old.type=0x34u;old.kind=CEIMGS_POSE_SEGMENT;old.first=0u;old.end=3u;
    old.nativeEndX=100u;old.nativeEndY=80u;old.x=100u;old.y=112u;
    now=old;now.frame=21u;now.timer=0xFFF9u;now.entryX=100u;now.entryY=80u;
    now.entryAction=old.action;now.y=116u;
    assert(CeimGS_ActorPresentationLink(&now,&old,0u,4u));
    now.end=4u;
    assert(!CeimGS_ActorPresentationLink(&now,&old,0u,4u));
}

static void verify_settings(void)
{
    char text[512];
    CeimGSSettings a=CeimGS_SettingsDefaults(1u),b=CeimGS_SettingsDefaults(0u);
    assert(a.enhanced==1u && a.music==10u && a.sfx==10u && a.autoFire==1u);
    assert(a.smoothCamera==1u && a.windowScale==1u && a.fullscreen==0u && a.tickerEnabled==1u);
    assert(a.presentationEnhanced==0u && b.presentationEnhanced==0u);
    assert(a.gameplayEnhanced==0u && b.gameplayEnhanced==0u);
    assert(a.waterAnimation==0u && b.waterAnimation==0u);
    assert(a.joystickSwap==0u && b.joystickSwap==0u);
    CeimGS_SettingsRead(&a,"; comment\r\n[CeimGS]\r\nEnhanced=0\r\nMusicVolume = 7 ; comment\nSfxVolume=3\nMusicEnabled=0\nAutoFire=0\nSmoothCamera=0\nJoystick=1\nFullscreen=1\nWindowScale=12\nMaximized=1\nTickerEnabled=0\n[Unknown]\nMusicVolume=1\n");
    assert(a.enhanced==0u && a.music==7u && a.sfx==3u && a.musicEnabled==0u);
    assert(a.autoFire==0u && a.smoothCamera==0u && a.joystick==1u);
    assert(a.fullscreen==1u && a.windowScale==12u && a.maximized==1u && a.tickerEnabled==0u);
    CeimGS_SettingsRead(&a,"[CeimGS]\nPresentationEnhanced=1\nGameplayEnhanced=1\nWaterAnimation=1\nJoystickSwap=1\n");
    assert(a.presentationEnhanced==1u);
    assert(CeimGS_SettingsWrite(&a,text,sizeof(text))>0);
    CeimGS_SettingsRead(&b,text);
    assert(b.presentationEnhanced==1u && b.gameplayEnhanced==1u && b.waterAnimation==1u && b.joystickSwap==1u);
    CeimGS_SettingsRead(&b,"JoystickSwap=2\n");
    assert(b.joystickSwap==1u);
    for(uint32_t raw=0u;raw<32u;++raw) {
        const uint32_t mapped=CeimGS_PadGameplayButtons(raw,1);
        assert(CeimGS_PadGameplayButtons(raw,0)==raw);
        assert(CeimGS_PadGameplayButtons(mapped,1)==raw);
        assert((mapped&~3u)==(raw&~3u));
        assert((mapped&CEIMGS_PAD_ATTACK)!=0u ? (raw&CEIMGS_PAD_JUMP)!=0u : (raw&CEIMGS_PAD_JUMP)==0u);
        assert((mapped&CEIMGS_PAD_JUMP)!=0u ? (raw&CEIMGS_PAD_ATTACK)!=0u : (raw&CEIMGS_PAD_ATTACK)==0u);
    }
    /* Ending skip uses raw press edges mapped to Attack, not held
     * gameplay/autofire samples. Both button assignments are supported. */
    for(int swap=0;swap<=1;++swap) {
        const uint32_t attack=swap?CEIMGS_PAD_JUMP:CEIMGS_PAD_ATTACK;
        const uint32_t jump=swap?CEIMGS_PAD_ATTACK:CEIMGS_PAD_JUMP;
        assert(CeimGS_PadEndingCommand(CeimGS_PadPressed(0u,attack),swap,1)==0x0Du);
        assert(CeimGS_PadEndingCommand(CeimGS_PadPressed(attack,attack),swap,1)==0u);
        assert(CeimGS_PadEndingCommand(CeimGS_PadPressed(attack,0u),swap,1)==0u);
        assert(CeimGS_PadEndingCommand(jump,swap,1)==0u);
        assert(CeimGS_PadEndingCommand(attack,swap,0)==0u);
        assert(CeimGS_PadEndingCommand(CEIMGS_PAD_START|CEIMGS_PAD_ESCAPE,swap,1)==0u);
        assert(CeimGS_PadCommand(attack|CEIMGS_PAD_START,1,0,0,0,0)=='P');
        assert(CeimGS_PadCommand(attack|CEIMGS_PAD_ESCAPE,1,0,0,0,0)==0x1Bu);
    }
    CeimGS_SettingsRead(&b,"[CeimGS]\nPresentationEnhanced=2\nGameplayEnhanced=2\n");
    assert(b.presentationEnhanced==1u && b.gameplayEnhanced==1u);
    assert(CeimGS_GameplayModeForSession(0u,0u)==CEIMGS_GAMEPLAY_ORIGINAL);
    assert(CeimGS_GameplayModeForSession(1u,0u)==CEIMGS_GAMEPLAY_ENHANCED);
    assert(CeimGS_GameplayModeForSession(1u,1u)==CEIMGS_GAMEPLAY_ORIGINAL);
    assert(CeimGS_GameplayModeForSession(2u,0u)==CEIMGS_GAMEPLAY_ORIGINAL);
    assert(b.enhanced==a.enhanced && b.music==a.music && b.sfx==a.sfx);
    assert(b.musicEnabled==a.musicEnabled && b.autoFire==a.autoFire && b.smoothCamera==a.smoothCamera);
    assert(b.joystick==a.joystick && b.fullscreen==a.fullscreen && b.windowScale==a.windowScale && b.maximized==a.maximized && b.tickerEnabled==a.tickerEnabled);
    CeimGS_SettingsRead(&b,"[CeimGS]\nAutoFire=2\nMusicVolume=11\nSfxVolume=-1\nWindowScale=0\nFullscreen=1x\nMaximized=99999999999999999999\nTickerEnabled=2\n");
    assert(b.autoFire==0u && b.music==7u && b.sfx==3u && b.windowScale==12u && b.fullscreen==1u && b.maximized==1u && b.tickerEnabled==0u);
    CeimGS_SettingsRead(&b,"[CeimGS]\nWindowScale=999999999999999999999\n");
    assert(b.windowScale==12u);
    assert(CeimGS_SettingsWrite(&a,text,4u)==0);
    assert(CeimGS_AttackSample(0xC000u,0,0)==0xC000u);
    assert(CeimGS_AttackSample(0xC000u,1,1)==0xC000u);
    assert(CeimGS_AttackSample(0xC000u,1,0)==0x4000u);
    assert(CeimGS_AttackSample(0x4000u,1,1)==0x4000u);
}
static void verify_winged_man_animation(void)
{
    static const uint16_t expected[]={0u,0u,2u,4u,6u,6u,4u,2u};
    for(unsigned frame=0u;frame<24u;++frame) {
        for(unsigned slot=0u;slot<8u;++slot) {
            const uint16_t dcb=(uint16_t)(slot*2u);
            assert(CeimGS_WingedManWingSelector(CEIMGS_GAMEPLAY_ENHANCED,0u,
                (uint16_t)frame,dcb)==expected[(frame+slot)%8u]);
            assert(CeimGS_WingedManWingSelector(CEIMGS_GAMEPLAY_ORIGINAL,0u,
                (uint16_t)frame,dcb)==0u);
            for(unsigned attack=2u;attack<=6u;attack+=2u) {
                assert(CeimGS_WingedManWingSelector(CEIMGS_GAMEPLAY_ENHANCED,
                    (uint16_t)attack,(uint16_t)frame,dcb)==attack);
                assert(CeimGS_WingedManWingSelector(CEIMGS_GAMEPLAY_ORIGINAL,
                    (uint16_t)attack,(uint16_t)frame,dcb)==attack);
            }
        }
    }
    assert(CeimGS_WingedManWingSelector(CEIMGS_GAMEPLAY_ENHANCED,0u,0xFFFFu,2u)==expected[(65535u+1u)%8u]);
}
static void verify_winged_man_tactics(void)
{
    const uint32_t seed=CeimGS_WingedManSeed(0x1234u,0x7E10u,0x091Bu,3u);
    unsigned seen=0u;
    assert(seed==CeimGS_WingedManSeed(0x1234u,0x7E10u,0x091Bu,3u));
    for(unsigned slot=1u;slot<60u;++slot)
        for(unsigned frame=0u;frame<800u;frame+=80u) {
            const CeimGSWingedManPlan a=CeimGS_WingedManPlanForFrame(seed,(uint16_t)frame,(uint16_t)(slot*2u));
            const CeimGSWingedManPlan b=CeimGS_WingedManPlanForFrame(seed,(uint16_t)frame,(uint16_t)(slot*2u));
            assert(a.tactic==b.tactic && a.tick==b.tick && a.tick<80u);
            assert(a.tactic>=CEIMGS_WING_PURSUER && a.tactic<CEIMGS_WING_TACTIC_COUNT);
            seen|=1u<<(unsigned)a.tactic;
        }
    assert(seen==(1u<<CEIMGS_WING_TACTIC_COUNT)-1u);
    RastanDcbView base={0},player={0},v;
    CeimGSWingedManActor actor={0};
    base.type=RAST_WINGED_MAN_TYPE;base.x=60;base.y=80;
    base.action1=RAST_FLYING_FINE_PURSUIT;base.action2=RAST_PURSUIT_FLYER_ACTION2_PROXIMITY;
    base.xtra1=2u;base.face=0x8000u;base.life=6u;
    player.x=124;player.y=140;player.life=48u;player.face=0x8000u;
    actor.tactic=CEIMGS_WING_PURSUER;
    v=base;assert(CeimGS_WingedManSteer(&actor,&v,&player,0u,0u,0)==140);
    assert(v.xtra1==base.xtra1 && v.action1==base.action1);
    actor.tactic=CEIMGS_WING_AMBUSHER;
    v=base;assert(CeimGS_WingedManSteer(&actor,&v,&player,0u,0u,0)==116);
    actor.tactic=CEIMGS_WING_INTERCEPTOR;actor.enteredView=0u;actor.age=20u;
    v=base;(void)CeimGS_WingedManSteer(&actor,&v,&player,0u,0u,0);
    assert(v.action1==RAST_FLYING_FAST_PURSUIT && v.xtra2==0u);
    actor.tactic=CEIMGS_WING_IMPATIENT;
    v=base;(void)CeimGS_WingedManSteer(&actor,&v,&player,0u,0u,0);
    assert(v.action1==RAST_FLYING_FINE_PURSUIT);
    (void)CeimGS_WingedManSteer(&actor,&v,&player,0u,0u,2);
    assert(v.action1==RAST_FLYING_FAST_PURSUIT);
    v.xtra2=5u;(void)CeimGS_WingedManSteer(&actor,&v,&player,0u,0u,2);
    assert(v.xtra2==5u);

    /* True body geometry, not the biased steering target. */
    v=base;player.x=80;player.y=140;
    assert(!CeimGS_WingedManAllowAttack(&actor,&v,&player));
    player.y=90;player.x=90;
    assert(!CeimGS_WingedManAllowAttack(&actor,&v,&player));
    player.x=80;
    assert(CeimGS_WingedManAllowAttack(&actor,&v,&player));
    actor.tactic=CEIMGS_WING_AMBUSHER;actor.approaches=0u;
    assert(!CeimGS_WingedManAdmitAttack(&actor,&v,&player));
    assert(actor.approaches==1u && actor.retreat==16u);
    assert(!CeimGS_WingedManAdmitAttack(&actor,&v,&player) && actor.approaches==1u);
    assert(CeimGS_WingedManSteer(&actor,&v,&player,0u,0u,0)==74);
    assert(v.xtra1==0xFFFEu && actor.retreat==15u);
    actor.retreat=0u;
    assert(CeimGS_WingedManAdmitAttack(&actor,&v,&player) && actor.approaches==2u);
    actor.tactic=CEIMGS_WING_OPPORTUNIST;actor.approaches=0u;
    assert(!CeimGS_WingedManAdmitAttack(&actor,&v,&player));actor.retreat=0u;
    assert(!CeimGS_WingedManAdmitAttack(&actor,&v,&player));actor.retreat=0u;
    assert(CeimGS_WingedManAdmitAttack(&actor,&v,&player));
    v=base;v.action2=RAST_PURSUIT_FLYER_ACTION2_ATTACK;v.step2=3u;
    actor.retreat=16u;
    assert(CeimGS_WingedManSteer(&actor,&v,&player,0u,0u,0)==90);
    assert(v.xtra1==2u && v.step2==3u && actor.retreat==16u);
    v=base;v.x=16;player.x=80;
    (void)CeimGS_WingedManSteer(&actor,&v,&player,0u,0u,0);
    assert(v.xtra1==2u);
    v=base;player.life=0u;
    assert(CeimGS_WingedManSteer(&actor,&v,&player,0u,0u,0)==90);
    assert(v.x==base.x && v.y==base.y && v.life==base.life && v.xtra1==base.xtra1);
}
typedef struct WingedPersonalityScan {
    CeimGSWingedManActor *actors;
    uint32_t seed;
    uint16_t frame;
} WingedPersonalityScan;
static void observe_winged_personality(RastanDcbIndex dcb,RastanDcbType type,
    uint16_t selector,void *user)
{
    WingedPersonalityScan *scan=user;
    (void)selector;
    if(type==RAST_WINGED_MAN_TYPE)
        CeimGS_WingedManObserve(scan->actors,scan->seed,scan->frame,dcb,Rastan_DcbRead(dcb).timer);
}
static void verify_winged_man_personality_allocation(void)
{
    CeimGSWingedManActor actors[CEIMGS_WING_ACTOR_SLOTS]={0};
    RastanDcbIndex d[6];
    unsigned used=0u,duplicate=0u,other=0u;
    const uint32_t seed=UINT32_C(0x12345678);
    Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
    for(unsigned i=0u;i<6u;++i) {
        d[i]=Rastan_PursuitFlyerConstruct(RAST_PURSUIT_FLYER_WINGED_MAN,
            (int16_t)(60u+i),80,124);
        assert(d[i]!=RASTAN_DCB_INVALID_INDEX);
    }
    /* Mirror descending native dispatch. Before the sixth observation
     * each of the five available personalities must be different. */
    for(unsigned i=6u;i>0u;--i) {
        const unsigned k=i-1u;
        CeimGS_WingedManObserve(actors,seed,10u,d[k],Rastan_DcbRead(d[k]).timer);
        const unsigned persona=(unsigned)actors[d[k]/2u].tactic;
        assert(persona<CEIMGS_WING_TACTIC_COUNT);
        if(k!=0u)assert((used&(1u<<persona))==0u);
        used|=1u<<persona;
    }
    assert(used==(1u<<CEIMGS_WING_TACTIC_COUNT)-1u);
    for(unsigned k=1u;k<6u;++k)
        if(actors[d[k]/2u].tactic==actors[d[0]/2u].tactic)duplicate=k;
    assert(duplicate!=0u);

    /* Leave just the two actors that shared a persona in the crowded group.
     * Retired slots must not reserve their personalities. The first
     * dispatched survivor repairs the duplicate; the other is unchanged. */
    for(unsigned k=1u;k<6u;++k)
        if(k!=duplicate)Rastan_DcbFree(d[k]);
    other=(unsigned)actors[d[0]/2u].tactic;
    WingedPersonalityScan scan={actors,seed,11u};
    Rastan_DcbDispatchScan(observe_winged_personality,&scan);
    assert((unsigned)actors[d[0]/2u].tactic==other);
    assert(actors[d[duplicate]/2u].tactic!=actors[d[0]/2u].tactic);
    assert(actors[d[0]/2u].age==1u);
    const CeimGSWingedManTactic first=actors[d[0]/2u].tactic;
    scan.frame=12u;
    Rastan_DcbDispatchScan(observe_winged_personality,&scan);
    assert(actors[d[0]/2u].tactic==first && actors[d[0]/2u].age==2u);

    /* Reuse a retired slot; the new actor has no inherited approach state. */
    RastanDcbIndex newcomer=Rastan_PursuitFlyerConstruct(RAST_PURSUIT_FLYER_WINGED_MAN,70,80,124);
    assert(newcomer!=RASTAN_DCB_INVALID_INDEX);
    actors[newcomer/2u].approaches=7u;actors[newcomer/2u].retreat=9u;
    CeimGS_WingedManObserve(actors,seed,12u,newcomer,Rastan_DcbRead(newcomer).timer);
    assert(actors[newcomer/2u].age==0u && actors[newcomer/2u].approaches==0u &&
           actors[newcomer/2u].retreat==0u);
    assert(actors[newcomer/2u].tactic!=actors[d[0]/2u].tactic &&
           actors[newcomer/2u].tactic!=actors[d[duplicate]/2u].tactic);
    Rastan_DcbRuntimeReset();
}
static bool deny_green_attack(RastanDcbIndex dcb,const RastanDcbView *actor,void *user)
{
    unsigned *calls=user;(void)dcb;
    assert(actor->type==RAST_GREEN_WARRIOR_TYPE && actor->action2==0u);
    ++*calls;return false;
}
static void verify_green_warrior_personalities(void)
{
    CeimGSGroundWarriorActor actors[CEIMGS_WING_ACTOR_SLOTS]={0};
    RastanDcbIndex d[5];unsigned used=0u;
    Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
    for(unsigned i=0u;i<5u;++i) {
        d[i]=Rastan_GreenWarriorConstruct((int16_t)(60u+i),100,100);
        assert(d[i]!=RASTAN_DCB_INVALID_INDEX);
    }
    for(unsigned i=5u;i>0u;--i) {
        const RastanDcbIndex slot=d[i-1u];
        CeimGS_GroundWarriorObserve(actors,123u,10u,slot,Rastan_DcbRead(slot).timer);
        const unsigned persona=(unsigned)actors[slot/2u].tactic;
        assert(persona<CEIMGS_WING_TACTIC_COUNT && !(used&(1u<<persona)));
        used|=1u<<persona;
    }
    assert(used==31u);
    CeimGSGroundWarriorActor a={0};
    RastanDcbView v=Rastan_DcbRead(d[0]),player={0};
    player.x=80;player.y=v.y;player.life=48u;
    a.valid=1u;a.tactic=CEIMGS_WING_PURSUER;v.xtra1=0xFFFEu;
    CeimGS_GroundWarriorSteer(&a,&v,&player,0u,2);
    assert(v.xtra1==0xFFFEu);
    a.tactic=CEIMGS_WING_IMPATIENT;
    const int16_t x=v.x,y=v.y;
    CeimGS_GroundWarriorSteer(&a,&v,&player,0u,2);
    assert(v.xtra1==2u && v.x==x && v.y==y && v.action1==RAST_GROUND_WARRIOR_GROUND_MOVE);
    a.tactic=CEIMGS_WING_AMBUSHER;
    assert(!CeimGS_GroundWarriorAdmitAttack(&a,&v,&player));
    assert(a.approaches==1u && a.retreat==8u);
    CeimGS_GroundWarriorSteer(&a,&v,&player,0u,0);
    assert(v.xtra1==0xFFFEu && a.retreat==7u);
    v.action1=RAST_GROUND_WARRIOR_LEAP_RISE;
    CeimGS_GroundWarriorSteer(&a,&v,&player,0u,0);
    assert(v.xtra1==0xFFFEu && a.retreat==7u);
    a.retreat=0u;v.action1=RAST_GROUND_WARRIOR_GROUND_MOVE;
    assert(CeimGS_GroundWarriorAdmitAttack(&a,&v,&player));
    a.tactic=CEIMGS_WING_OPPORTUNIST;a.approaches=0u;
    assert(!CeimGS_GroundWarriorAdmitAttack(&a,&v,&player));a.retreat=0u;
    assert(!CeimGS_GroundWarriorAdmitAttack(&a,&v,&player));a.retreat=0u;
    assert(CeimGS_GroundWarriorAdmitAttack(&a,&v,&player));
    /* Native scheduler gate is optional and cannot interrupt a swing. */
    v.action1=RAST_GROUND_WARRIOR_COMBAT_OR_DRAW;v.action2=0u;v.step2=0u;
    Rastan_DcbWrite(d[0],&v);
    RastanGroundWarriorSchedulerContext c={0};unsigned calls=0u;
    c.playerX=player.x;c.playerY=player.y;c.allowAttack=deny_green_attack;c.attackUser=&calls;
    assert(Rastan_GroundWarriorScheduledStep(d[0],&c)==RAST_GW_STEP_UPDATED);
    assert(calls==1u && Rastan_DcbRead(d[0]).action2==0u);
    c.allowAttack=NULL;
    assert(Rastan_GroundWarriorScheduledStep(d[0],&c)==RAST_GW_STEP_UPDATED);
    assert(Rastan_DcbRead(d[0]).action2!=0u && Rastan_DcbRead(d[0]).step2==1u);
    c.allowAttack=deny_green_attack;
    assert(Rastan_GroundWarriorScheduledStep(d[0],&c)==RAST_GW_STEP_UPDATED);
    assert(calls==1u && Rastan_DcbRead(d[0]).step2==2u);
    Rastan_DcbRuntimeReset();
}
typedef struct GreenJumpTerrain {
    int16_t blockedX;
    unsigned hole,blocked;
} GreenJumpTerrain;
static RastanTerrain368CResult green_jump_surface(const RastanTerrainProbeSetup *setup,
    int16_t xShift,int16_t yShift,void *user)
{
    const GreenJumpTerrain *ground=user;
    const bool solid=!(ground->hole && setup->anchorX==ground->blockedX);
    (void)xShift;(void)yShift;
    return (RastanTerrain368CResult){solid?0x8000u:0u,solid};
}
static uint16_t green_jump_clearance(const RastanTerrainProbeSetup *setup,
    int16_t yShift,void *user)
{
    const GreenJumpTerrain *ground=user;
    (void)yShift;
    return ground->blocked && setup->anchorX==ground->blockedX?0u:1u;
}
static void verify_green_retreat_jump(void)
{
    GreenJumpTerrain ground={0};
    RastanTerrainProbeOps ops={green_jump_surface,green_jump_clearance,
        green_jump_clearance,&ground};
    for(unsigned side=0u;side<2u;++side) {
        CeimGSGroundWarriorActor a={0};
        RastanDcbView v={0},player={0},before,after;
        a.valid=1u;a.tactic=CEIMGS_WING_OPPORTUNIST;a.approaches=2u;
        v.type=RAST_GREEN_WARRIOR_TYPE;v.x=80;v.y=100;v.life=48u;
        v.action1=RAST_GROUND_WARRIOR_GROUND_MOVE;v.xtra1=2u;
        player.x=side?60:100;player.y=100;player.life=48u;
        assert(!CeimGS_GroundWarriorTryRetreatJump(&a,&v,&player,0u,&ops));
        assert(CeimGS_GroundWarriorAdmitAttack(&a,&v,&player));
        before=v;before.action1=RAST_GROUND_WARRIOR_COMBAT_OR_DRAW;before.action2=1u;
        before.step2=8u;after=v;
        CeimGS_GroundWarriorAttackCompleted(&a,&before,&after);
        assert(!CeimGS_GroundWarriorTryRetreatJump(&a,&v,&player,0u,&ops));
        before.step2=9u;CeimGS_GroundWarriorAttackCompleted(&a,&before,&after);
        CeimGSGroundWarriorActor copy=a;RastanDcbView test=v;
        ground.blockedX=side?92:68;ground.blocked=1u;
        assert(!CeimGS_GroundWarriorTryRetreatJump(&copy,&test,&player,0u,&ops));
        assert(test.action1==v.action1 && test.x==v.x);
        assert(copy.postAttackJumpCooldown==CEIMGS_GREEN_RETREAT_JUMP_COOLDOWN);
        ground.blocked=0u;ground.hole=1u;copy=a;test=v;
        assert(!CeimGS_GroundWarriorTryRetreatJump(&copy,&test,&player,0u,&ops));
        ground.hole=0u;copy=a;test=v;
        assert(!CeimGS_GroundWarriorTryRetreatJump(&copy,&test,&player,side?0u:40u,
            NULL));
        assert(CeimGS_GroundWarriorTryRetreatJump(&a,&v,&player,0u,&ops));
        assert(v.action1==RAST_GROUND_WARRIOR_LEAP_RISE && v.step1==0u &&
               v.x==80 && v.y==100 && v.life==48u);
        assert(v.xtra1==(side?2u:0xFFFEu));
        for(unsigned i=0u;i<5u;++i)Rastan_GroundWarriorAdvanceLeapRise(&v);
        assert(v.y==90 && v.action1==RAST_GROUND_WARRIOR_LEAP_FALL);
        for(unsigned i=0u;i<5u;++i)Rastan_GroundWarriorAdvanceLeapFall(&v);
        assert(v.x==(side?112:48) && v.y==100 &&
               v.action1==RAST_GROUND_WARRIOR_GROUND_MOVE);
        assert(!CeimGS_GroundWarriorTryRetreatJump(&a,&v,&player,0u,&ops));
        copy=a;copy.tactic=CEIMGS_WING_AMBUSHER;
        assert(!CeimGS_GroundWarriorTryRetreatJump(&copy,&v,&player,0u,&ops));
    }
}
static void verify_green_retreat_jump_cooldown(void)
{
    CeimGSGroundWarriorActor actors[CEIMGS_WING_ACTOR_SLOTS]={0};
    GreenJumpTerrain ground={0};
    RastanTerrainProbeOps ops={green_jump_surface,green_jump_clearance,
        green_jump_clearance,&ground};
    Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
    const RastanDcbIndex d=Rastan_GreenWarriorConstruct(80,120,100);
    assert(d!=RASTAN_DCB_INVALID_INDEX);
    Rastan_DcbTickAutoTimers();
    uint16_t frame=10u;
    CeimGS_GroundWarriorObserve(actors,123u,frame,d,Rastan_DcbRead(d).timer);
    CeimGSGroundWarriorActor *a=&actors[d/2u];
    a->tactic=CEIMGS_WING_OPPORTUNIST;
    RastanDcbView base=Rastan_DcbRead(d),v=base,player={0},before=base;
    player.x=100;player.y=base.y;player.life=48u;
    before.action1=RAST_GROUND_WARRIOR_COMBAT_OR_DRAW;before.action2=1u;before.step2=9u;
    a->approaches=2u;
    assert(CeimGS_GroundWarriorAdmitAttack(a,&v,&player));
    CeimGS_GroundWarriorAttackCompleted(a,&before,&base);
    assert(CeimGS_GroundWarriorTryRetreatJump(a,&v,&player,0u,&ops));
    assert(a->postAttackJumpCooldown==CEIMGS_GREEN_RETREAT_JUMP_COOLDOWN);
    for(unsigned i=1u;i<=CEIMGS_GREEN_RETREAT_JUMP_COOLDOWN;++i) {
        Rastan_DcbTickAutoTimers();++frame;
        CeimGS_GroundWarriorObserve(actors,123u,frame,d,Rastan_DcbRead(d).timer);
        assert(a->valid && a->tactic==CEIMGS_WING_OPPORTUNIST);
        assert(a->postAttackJumpCooldown==CEIMGS_GREEN_RETREAT_JUMP_COOLDOWN-i);
        v=base;
        /* Expiry alone cannot trigger a jump, and normal attacks remain
         * available during the cooldown without arming another leap. */
        assert(!CeimGS_GroundWarriorTryRetreatJump(a,&v,&player,0u,&ops));
        if(i==1u || i==CEIMGS_GREEN_RETREAT_JUMP_COOLDOWN-1u) {
            a->approaches=2u;
            assert(CeimGS_GroundWarriorAdmitAttack(a,&v,&player));
            CeimGS_GroundWarriorAttackCompleted(a,&before,&base);
            assert(!CeimGS_GroundWarriorTryRetreatJump(a,&v,&player,0u,&ops));
        }
    }
    a->approaches=2u;
    assert(CeimGS_GroundWarriorAdmitAttack(a,&v,&player));
    CeimGS_GroundWarriorAttackCompleted(a,&before,&base);
    assert(CeimGS_GroundWarriorTryRetreatJump(a,&v,&player,0u,&ops));
    assert(a->postAttackJumpCooldown==CEIMGS_GREEN_RETREAT_JUMP_COOLDOWN);
    /* New lifetime must not inherit the previous cooldown. */
    Rastan_DcbFree(d);
    const RastanDcbIndex fresh=Rastan_GreenWarriorConstruct(80,120,100);
    assert(fresh!=RASTAN_DCB_INVALID_INDEX);
    Rastan_DcbTickAutoTimers();++frame;
    CeimGS_GroundWarriorObserve(actors,123u,frame,fresh,Rastan_DcbRead(fresh).timer);
    assert(actors[fresh/2u].postAttackJumpCooldown==0u);
    Rastan_DcbRuntimeReset();
}
static bool allow_green_early_attack(RastanDcbIndex dcb,const RastanDcbView *actor,void *user)
{
    unsigned *calls=user;(void)dcb;
    assert(actor->type==RAST_GREEN_WARRIOR_TYPE && actor->action2==0u);
    ++*calls;return true;
}
static void verify_green_interceptor_early_attack(void)
{
    RastanDcbView v={0},player={0};
    v.type=RAST_GREEN_WARRIOR_TYPE;v.x=80;v.y=100;v.life=48u;
    v.action1=RAST_GROUND_WARRIOR_GROUND_MOVE;v.xtra1=2u;
    player.x=114;player.y=100;player.life=48u;
    unsigned yes=0u;
    for(uint32_t seed=0u;seed<4096u;++seed) {
        CeimGSGroundWarriorActor a={0};
        a.valid=1u;a.tactic=CEIMGS_WING_INTERCEPTOR;a.frame=100u;
        if(CeimGS_GroundWarriorTryEarlyAttack(&a,&v,&player,seed,2u))++yes;
        assert(a.earlyAttackTried);
        assert(!CeimGS_GroundWarriorTryEarlyAttack(&a,&v,&player,seed^123u,2u));
        player.x=127;
        CeimGS_GroundWarriorSteer(&a,&v,&player,0u,0);
        assert(a.earlyAttackTried);
        player.x=128;
        CeimGS_GroundWarriorSteer(&a,&v,&player,0u,0);
        assert(!a.earlyAttackTried);
        player.x=114;
    }
    assert(yes>1800u && yes<2300u);
    CeimGSGroundWarriorActor a={0};
    a.valid=1u;a.tactic=CEIMGS_WING_INTERCEPTOR;
    player.x=105;
    assert(!CeimGS_GroundWarriorTryEarlyAttack(&a,&v,&player,1u,2u));
    assert(!a.earlyAttackTried);
    assert(CeimGS_GroundWarriorAdmitAttack(&a,&v,&player) && a.earlyAttackTried);
    a.earlyAttackTried=0u;player.x=120;
    assert(!CeimGS_GroundWarriorTryEarlyAttack(&a,&v,&player,1u,2u));
    assert(!a.earlyAttackTried);
    player.x=114;player.y=150;
    assert(!CeimGS_GroundWarriorTryEarlyAttack(&a,&v,&player,1u,2u));
    assert(!a.earlyAttackTried);
    player.y=100;a.tactic=CEIMGS_WING_AMBUSHER;
    assert(!CeimGS_GroundWarriorTryEarlyAttack(&a,&v,&player,1u,2u));
    assert(!a.earlyAttackTried);

    /* Production scheduler: identical outside-range actor, optional early
     * permission is the only difference. The native attack tail runs once. */
    GreenJumpTerrain ground={0};
    RastanTerrainProbeOps ops={green_jump_surface,green_jump_clearance,
        green_jump_clearance,&ground};
    Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
    const RastanDcbIndex d=Rastan_GreenWarriorConstruct(80,120,114);
    assert(d!=RASTAN_DCB_INVALID_INDEX);
    const RastanDcbView entry=Rastan_DcbRead(d);
    RastanGroundWarriorSchedulerContext c={0};unsigned calls=0u;
    c.playerX=114;c.playerY=100;c.terrainOps=&ops;c.attackUser=&calls;
    assert(Rastan_GroundWarriorScheduledStep(d,&c)==RAST_GW_STEP_UPDATED);
    const RastanDcbView native=Rastan_DcbRead(d);
    assert(native.action2==0u && native.x==82);
    Rastan_DcbWrite(d,&entry);c.allowEarlyAttack=allow_green_early_attack;
    assert(Rastan_GroundWarriorScheduledStep(d,&c)==RAST_GW_STEP_UPDATED);
    const RastanDcbView early=Rastan_DcbRead(d);
    assert(calls==1u && early.action2==1u && early.step2==1u &&
        early.x==native.x && early.y==native.y && early.life==native.life);
    assert(Rastan_GroundWarriorScheduledStep(d,&c)==RAST_GW_STEP_UPDATED);
    assert(calls==1u && Rastan_DcbRead(d).step2==2u);
    Rastan_DcbRuntimeReset();
}
typedef struct CliffTestTerrain {
    int16_t edge;
    int direction;
    unsigned wall,hazard,gap;
} CliffTestTerrain;
static RastanTerrain368CResult cliff_surface(const RastanTerrainProbeSetup *s,
    int16_t xShift,int16_t yShift,void *user)
{
    const CliffTestTerrain *t=user;
    const int32_t d=((int32_t)s->anchorX+xShift-t->edge)*t->direction;
    const bool solid=d<0 || (t->gap && d>=16) || yShift>=96;
    return (RastanTerrain368CResult){solid?0x8000u:(t->hazard?0x0100u:0u),solid};
}
static uint16_t cliff_clearance(const RastanTerrainProbeSetup *s,int16_t yShift,void *user)
{
    const CliffTestTerrain *t=user;(void)s;(void)yShift;
    return t->wall?0u:1u;
}
static void verify_ground_cliff_pursuit(void)
{
    for(unsigned family=0u;family<2u;++family) for(unsigned side=0u;side<2u;++side) {
        CliffTestTerrain t={80,side?1:-1,0u,0u,0u};
        RastanTerrainProbeOps ops={cliff_surface,cliff_clearance,cliff_clearance,&t};
        CeimGSGroundWarriorActor a={0};RastanDcbView v={0},player={0};
        a.valid=1u;a.tactic=CEIMGS_WING_PURSUER;
        v.type=family?RAST_SWORD_WARRIOR_TYPE:RAST_GREEN_WARRIOR_TYPE;
        v.action1=2u;v.x=80;v.y=100;v.life=48u;v.xtra1=2u;
        player.x=side?110:50;player.y=240;player.life=48u;
        RastanDcbView probe=v;
        probe.xtra1=side?2u:0xFFFEu;
        assert(Rastan_ResidentGroundClassify(&probe,&ops).a==RAST_GROUND_REVERSE);
        /* Only Green Pursuers may initiate a cliff attack. */
        for(unsigned persona=0u;persona<CEIMGS_WING_TACTIC_COUNT;++persona) {
            CeimGSGroundWarriorActor candidate=a;
            RastanDcbView launch=v;
            candidate.tactic=(CeimGSWingedManTactic)persona;
            const bool eligible=family==0u && persona==(unsigned)CEIMGS_WING_PURSUER;
            assert(CeimGS_GroundWarriorTryCliffPursuit(&candidate,&launch,&player,&ops)==eligible);
            if(!eligible) {
                assert(!candidate.cliffFlight && launch.action1==RAST_GROUND_WARRIOR_GROUND_MOVE);
                continue;
            }
            assert(candidate.cliffFlight && launch.action1==RAST_GROUND_WARRIOR_LEAP_RISE);
            launch.action1=RAST_GROUND_WARRIOR_FALL_CONTINUE;
            launch.y=220;launch.x=player.x;
            assert(CeimGS_GroundWarriorCliffAttack(&candidate,&launch,&player)==1u);
        }
        if(family!=0u)continue;
        t.wall=1u;assert(!CeimGS_GroundWarriorTryCliffPursuit(&a,&v,&player,&ops));t.wall=0u;
        t.hazard=1u;assert(!CeimGS_GroundWarriorTryCliffPursuit(&a,&v,&player,&ops));t.hazard=0u;
        t.gap=1u;assert(!CeimGS_GroundWarriorTryCliffPursuit(&a,&v,&player,&ops));t.gap=0u;
        player.y=100;assert(!CeimGS_GroundWarriorTryCliffPursuit(&a,&v,&player,&ops));
        player.y=240;
        assert(CeimGS_GroundWarriorTryCliffPursuit(&a,&v,&player,&ops));
        assert(v.action1==RAST_GROUND_WARRIOR_LEAP_RISE && v.step1==0u &&
               v.x==80 && v.y==100 && v.life==48u && v.xtra1==(side?2u:0xFFFEu) && a.cliffFlight);
        /* Exercise the real scheduler's rise exit, not a second physics model. */
        Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
        const RastanDcbIndex d=family?Rastan_SwordWarriorConstruct(80,124,player.x):
            Rastan_GreenWarriorConstruct(80,120,player.x);
        assert(d!=RASTAN_DCB_INVALID_INDEX);
        Rastan_DcbWrite(d,&v);
        RastanGroundWarriorSchedulerContext ctx={0};
        ctx.terrainOps=&ops;ctx.playerX=player.x;ctx.playerY=player.y;ctx.cliffLeap=true;
        for(unsigned i=0u;i<4u;++i)
            assert(Rastan_GroundWarriorScheduledStep(d,&ctx)==RAST_GW_STEP_UPDATED);
        v=Rastan_DcbRead(d);
        assert(v.action1==RAST_GROUND_WARRIOR_LEAP_RISE && v.step1==4u &&
               v.y==90 && v.x==(side?96:64));
        RastanDcbView cancelled=v;
        assert(CeimGS_GroundWarriorReconcileCliffRise(&a,&cancelled));
        assert(cancelled.action1==RAST_GROUND_WARRIOR_FALL_START &&
               cancelled.x==v.x && cancelled.y==v.y && cancelled.action2==0u);
        for(unsigned i=0u;i<4u;++i)
            assert(Rastan_GroundWarriorScheduledStep(d,&ctx)==RAST_GW_STEP_UPDATED);
        v=Rastan_DcbRead(d);
        assert(v.action1==RAST_GROUND_WARRIOR_FALL_START && v.step1==4u &&
               v.y==100 && v.x==(side?104:56));
        Rastan_GroundWarriorAdvanceFallStart(&v);
        assert(v.action1==RAST_GROUND_WARRIOR_FALL_CONTINUE);
        for(unsigned i=0u;i<20u;++i)Rastan_GroundWarriorApplyFallGround(&v,false,0,21);
        assert(v.y==220 && v.action1==RAST_GROUND_WARRIOR_FALL_CONTINUE);
        player.y=260;
        assert(CeimGS_GroundWarriorCliffAttack(&a,&v,&player)==0u);
        player.y=240;
        for(unsigned frame=1u;frame<=9u;++frame) {
            assert(CeimGS_GroundWarriorCliffAttack(&a,&v,&player)==frame);
            assert(v.action1==RAST_GROUND_WARRIOR_FALL_CONTINUE && v.action2==0u);
        }
        assert(CeimGS_GroundWarriorCliffAttack(&a,&v,&player)==0u);
        v.action1=RAST_GROUND_WARRIOR_GROUND_MOVE;
        CeimGS_GroundWarriorCliffFinished(&a,&v);
        assert(!a.cliffFlight && !a.cliffAttackStep);
        Rastan_DcbRuntimeReset();
    }
}
typedef struct CliffAttackFixture {
    CeimGSGroundWarriorActor actor;
    RastanDcbView player;
    unsigned queries;
} CliffAttackFixture;
static uint16_t cliff_test_air_attack(RastanDcbIndex d,RastanDcbView *v,void *user)
{
    CliffAttackFixture *f=user;(void)d;++f->queries;
    return CeimGS_GroundWarriorCliffAttack(&f->actor,v,&f->player);
}
static void verify_cliff_air_attack_dispatch(void)
{
    CliffAttackFixture f={0};
    f.actor.valid=1u;f.actor.cliffFlight=1u;f.actor.tactic=CEIMGS_WING_PURSUER;
    f.player.x=105;f.player.y=130;f.player.life=48u;
    Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
    const RastanDcbIndex d=Rastan_GreenWarriorConstruct(80,120,105);
    assert(d!=RASTAN_DCB_INVALID_INDEX);
    RastanDcbView v=Rastan_DcbRead(d);
    Rastan_GroundWarriorApplyProbe(&v,RAST_GW_PROBE_FALL_START,0u);
    Rastan_DcbWrite(d,&v);
    RastanGroundWarriorSchedulerContext ctx={0};
    ctx.playerX=f.player.x;ctx.playerY=f.player.y;
    ctx.airAttack=cliff_test_air_attack;ctx.attackUser=&f;
    assert(Rastan_GroundWarriorScheduledStep(d,&ctx)==RAST_GW_STEP_UPDATED);
    v=Rastan_DcbRead(d);
    assert(ctx.airAttackFrame==1u && f.queries==1u && v.y==101 &&
           v.action1==RAST_GROUND_WARRIOR_FALL_START && v.action2==0u);
    assert(Rastan_GroundWarriorScheduledStep(d,&ctx)==RAST_GW_STEP_UPDATED);
    assert(ctx.airAttackFrame==2u && f.queries==2u);
    ctx.airAttack=NULL;
    assert(Rastan_GroundWarriorScheduledStep(d,&ctx)==RAST_GW_STEP_UPDATED);
    assert(ctx.airAttackFrame==0u && f.queries==2u);
    Rastan_DcbRuntimeReset();
}
static uint16_t mantis_test_rng(void *user)
{
    unsigned *count=user;++*count;return 0u;
}
static bool mantis_test_deny(RastanDcbIndex d,const RastanDcbView *v,uint16_t roll,void *user)
{
    unsigned *count=user;(void)d;assert(v->type==RAST_MANY_ARMED_BUG_TYPE && roll==0u);
    ++*count;return false;
}
static void mantis_test_shot(RastanDcbIndex parent,RastanDcbIndex child,
    const RastanBugProjectileSpawn *spawn,void *user)
{
    unsigned *count=user;(void)parent;
    assert(child!=RASTAN_DCB_INVALID_INDEX && spawn->initField2BB1==12u);++*count;
}
static void verify_mantis_personalities(void)
{
    GreenJumpTerrain ground={0};
    RastanTerrainProbeOps ops={green_jump_surface,green_jump_clearance,green_jump_clearance,&ground};
    CeimGSMantisActor actors[CEIMGS_WING_ACTOR_SLOTS]={0};
    RastanDcbIndex slots[5];unsigned used=0u;
    Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
    for(unsigned i=0u;i<5u;++i) {
        slots[i]=Rastan_ManyArmedBugConstruct((int16_t)(80u+i),120,130);
        assert(slots[i]!=RASTAN_DCB_INVALID_INDEX);
    }
    for(unsigned i=5u;i>0u;--i) {
        const RastanDcbIndex d=slots[i-1u];
        CeimGS_MantisObserve(actors,42u,10u,d,Rastan_DcbRead(d).timer);
        const unsigned persona=(unsigned)actors[d/2u].tactic;
        assert(persona<5u && !(used&(1u<<persona)));used|=1u<<persona;
    }
    assert(used==31u);
    CeimGSMantisActor a={0};RastanDcbView v=Rastan_DcbRead(slots[0]),player={0};
    a.valid=1u;a.tactic=CEIMGS_WING_PURSUER;
    player.x=130;player.y=v.y;player.life=48u;
    assert(CeimGS_MantisAdmitAttack(&a,&v,&player,0u,42u,2u,0));
    assert(!CeimGS_MantisAdmitAttack(&a,&v,&player,1u,42u,2u,0));
    a.tactic=CEIMGS_WING_IMPATIENT;player.x=110;
    assert(!CeimGS_MantisAdmitAttack(&a,&v,&player,0u,42u,2u,0));
    CeimGS_MantisSteer(&a,&v,&player,0u,0,&ops);assert(v.xtra1==0xFFFEu);
    player.x=130;assert(CeimGS_MantisAdmitAttack(&a,&v,&player,0u,42u,2u,0));
    a.tactic=CEIMGS_WING_AMBUSHER;
    assert(!CeimGS_MantisAdmitAttack(&a,&v,&player,0u,42u,2u,0) && a.retreat==12u);
    a.retreat=0u;assert(CeimGS_MantisAdmitAttack(&a,&v,&player,0u,42u,2u,0));
    a.tactic=CEIMGS_WING_INTERCEPTOR;
    unsigned extra=0u;
    for(uint32_t seed=0u;seed<256u;++seed) {
        if(CeimGS_MantisAdmitAttack(&a,&v,&player,1u,seed,2u,-2))++extra;
        assert(!CeimGS_MantisAdmitAttack(&a,&v,&player,1u,seed,2u,2));
    }
    assert(extra>0u && extra<64u);
    a.tactic=CEIMGS_WING_OPPORTUNIST;
    RastanDcbView before=v,after=v;
    before.action1=0u;before.action2=2u;before.step2=14u;after.action2=4u;
    CeimGS_MantisAttackCompleted(&a,&before,&after);
    assert(a.retreat==16u && !CeimGS_MantisAdmitAttack(&a,&after,&player,0u,42u,2u,0));
    CeimGS_MantisSteer(&a,&after,&player,0u,0,&ops);
    assert(after.xtra1==0xFFFEu && a.retreat==15u);

    /* Optional chooser keeps the original range gate and native RNG call,
     * and cannot suppress either shot once a volley begins. */
    const RastanDcbIndex d=slots[0];const RastanDcbView entry=Rastan_DcbRead(d);
    RastanManyArmedBugSchedulerContext c={0};
    unsigned rolls=0u,decisions=0u,shots=0u;
    c.playerX=130;c.playerY=100;c.terrainOps=&ops;c.rng=mantis_test_rng;c.rngUser=&rolls;
    c.chooseAttack=mantis_test_deny;c.attackUser=&decisions;
    c.projectileSpawned=mantis_test_shot;c.projectileSpawnedUser=&shots;
    assert(Rastan_ManyArmedBugScheduledStep(d,&c)==RAST_BUG_STEP_UPDATED);
    assert(decisions==1u && rolls==2u && Rastan_DcbRead(d).action2==0u);
    Rastan_DcbWrite(d,&entry);c.chooseAttack=NULL;
    assert(Rastan_ManyArmedBugScheduledStep(d,&c)==RAST_BUG_STEP_UPDATED);
    assert(Rastan_DcbRead(d).action2==2u && Rastan_DcbRead(d).step2==1u);
    c.chooseAttack=mantis_test_deny;
    for(unsigned i=0u;i<14u;++i)assert(Rastan_ManyArmedBugScheduledStep(d,&c)==RAST_BUG_STEP_UPDATED);
    assert(shots==2u && decisions==1u && Rastan_DcbRead(d).action2==4u);
    Rastan_DcbRuntimeReset();
}
static bool sword_test_admit(RastanDcbIndex d,const RastanDcbView *v,void *user)
{
    unsigned *calls=user;(void)d;assert(v->type==RAST_SWORD_WARRIOR_TYPE);
    ++*calls;return true;
}
static bool sword_test_deny(RastanDcbIndex d,const RastanDcbView *v,void *user)
{
    (void)sword_test_admit(d,v,user);return false;
}
static uint16_t sword_test_rng(void *user) { (void)user;return 4u; }
static void verify_sword_personalities(void)
{
    CeimGSGroundWarriorActor actors[CEIMGS_WING_ACTOR_SLOTS]={0};
    RastanDcbIndex slots[5];unsigned used=0u;
    Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
    for(unsigned i=0u;i<5u;++i) {
        slots[i]=Rastan_SwordWarriorConstruct((int16_t)(80u+i),124,100);
        assert(slots[i]!=RASTAN_DCB_INVALID_INDEX);
    }
    for(unsigned i=5u;i>0u;--i) {
        const RastanDcbIndex d=slots[i-1u];
        CeimGS_SwordWarriorObserve(actors,42u,10u,d,Rastan_DcbRead(d).timer);
        const unsigned persona=(unsigned)actors[d/2u].tactic;
        assert(persona<5u && !(used&(1u<<persona)));used|=1u<<persona;
    }
    assert(used==31u);
    CeimGSGroundWarriorActor a={0};
    RastanDcbView v=Rastan_DcbRead(slots[0]),player={0};
    player.x=100;player.y=v.y;player.life=48u;
    a.valid=1u;a.tactic=CEIMGS_WING_AMBUSHER;
    assert(!CeimGS_GroundWarriorAdmitAttack(&a,&v,&player) && a.retreat==8u);
    a.retreat=0u;assert(CeimGS_GroundWarriorAdmitAttack(&a,&v,&player));
    GreenJumpTerrain ground={0};
    RastanTerrainProbeOps ops={green_jump_surface,green_jump_clearance,green_jump_clearance,&ground};
    const uint16_t variants[3]={RAST_SWORD_WARRIOR_ATTACK_STANDING,
        RAST_SWORD_WARRIOR_ATTACK_JUMPING,RAST_SWORD_WARRIOR_ATTACK_LOW};
    for(unsigned i=0u;i<3u;++i) {
        a=(CeimGSGroundWarriorActor){0};a.valid=1u;a.tactic=CEIMGS_WING_OPPORTUNIST;a.approaches=2u;
        assert(CeimGS_GroundWarriorAdmitAttack(&a,&v,&player));
        RastanDcbView before=v,after=v;
        before.action1=i==1u?RAST_SWORD_WARRIOR_COMBAT_MACHINE:RAST_GROUND_WARRIOR_COMBAT_OR_DRAW;
        before.action2=variants[i];before.step2=9u;
        CeimGS_GroundWarriorAttackCompleted(&a,&before,&after);
        assert(CeimGS_GroundWarriorTryRetreatJump(&a,&after,&player,0u,&ops));
        assert(after.action1==RAST_GROUND_WARRIOR_LEAP_RISE && after.xtra1==0xFFFEu);
    }
    /* Early choice must use standing sword poses, native admission still
     * selects its original jumping variant with this RNG word. */
    const RastanDcbIndex d=slots[0];
    const RastanDcbView entry=Rastan_DcbRead(d);
    RastanGroundWarriorSchedulerContext ctx={0};unsigned calls=0u;
    ctx.playerX=114;ctx.playerY=100;ctx.terrainOps=&ops;
    ctx.rng=sword_test_rng;ctx.attackUser=&calls;
    ctx.allowEarlyAttack=sword_test_admit;
    assert(Rastan_GroundWarriorScheduledStep(d,&ctx)==RAST_GW_STEP_UPDATED);
    assert(calls==1u && Rastan_DcbRead(d).action2==RAST_SWORD_WARRIOR_ATTACK_STANDING);
    Rastan_DcbWrite(d,&entry);ctx.playerX=100;ctx.allowEarlyAttack=NULL;
    ctx.allowAttack=sword_test_deny;
    assert(Rastan_GroundWarriorScheduledStep(d,&ctx)==RAST_GW_STEP_UPDATED);
    assert(calls==2u && Rastan_DcbRead(d).action2==0u);
    Rastan_DcbWrite(d,&entry);ctx.allowAttack=NULL;
    assert(Rastan_GroundWarriorScheduledStep(d,&ctx)==RAST_GW_STEP_UPDATED);
    assert(Rastan_DcbRead(d).action2==RAST_SWORD_WARRIOR_ATTACK_JUMPING);
    Rastan_DcbRuntimeReset();
}
static void verify_skeleton_personalities(void)
{
    CeimGSGroundWarriorActor actors[CEIMGS_WING_ACTOR_SLOTS]={0};
    RastanDcbIndex slots[5];unsigned used=0u;
    Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
    for(unsigned i=0u;i<5u;++i) {
        slots[i]=Rastan_SkeletonConstruct((int16_t)(80u+i),126,100);
        assert(slots[i]!=RASTAN_DCB_INVALID_INDEX);
    }
    for(unsigned i=5u;i>0u;--i) {
        const RastanDcbIndex d=slots[i-1u];
        CeimGS_SkeletonObserve(actors,42u,10u,d,Rastan_DcbRead(d).timer);
        const unsigned persona=(unsigned)actors[d/2u].tactic;
        assert(persona<5u && !(used&(1u<<persona)));used|=1u<<persona;
    }
    assert(used==31u);
    CeimGSGroundWarriorActor a={0};
    RastanDcbView v=Rastan_DcbRead(slots[0]),player={0};
    player.x=100;player.y=v.y;player.life=48u;
    a.valid=1u;a.tactic=CEIMGS_WING_AMBUSHER;
    assert(!CeimGS_GroundWarriorAdmitAttack(&a,&v,&player) && a.retreat==8u);
    a.retreat=0u;assert(CeimGS_GroundWarriorAdmitAttack(&a,&v,&player));
    GreenJumpTerrain ground={0};
    RastanTerrainProbeOps ops={green_jump_surface,green_jump_clearance,green_jump_clearance,&ground};
    const uint16_t variants[3]={RAST_SKEL_ATTACK_A,RAST_SKEL_ATTACK_JUMP,RAST_SKEL_ATTACK_LOW};
    const uint16_t terminal[3]={6u,9u,8u};
    for(unsigned i=0u;i<3u;++i) {
        a=(CeimGSGroundWarriorActor){0};a.valid=1u;a.tactic=CEIMGS_WING_OPPORTUNIST;a.approaches=2u;
        assert(CeimGS_GroundWarriorAdmitAttack(&a,&v,&player));
        RastanDcbView before=v,after=v;
        before.action1=i==1u?RAST_SKEL_COMBAT_DRAW_ALIAS:RAST_SKEL_COMBAT_DRAW;
        before.action2=variants[i];before.step2=terminal[i];
        CeimGS_GroundWarriorAttackCompleted(&a,&before,&after);
        assert(CeimGS_GroundWarriorTryRetreatJump(&a,&after,&player,0u,&ops));
        assert(after.action1==RAST_SKEL_LEAP_RISE && after.xtra1==0xFFFEu);
    }
    a.tactic=CEIMGS_WING_PURSUER;player.y=240;
    assert(!CeimGS_GroundWarriorTryCliffPursuit(&a,&v,&player,&ops));
    a.cliffFlight=1u;v.action1=RAST_SKEL_LEDGE_FALL;
    assert(CeimGS_GroundWarriorCliffAttack(&a,&v,&player)==0u);
    Rastan_DcbRuntimeReset();
}
static void kemmler_test_fired(RastanDcbIndex parent,RastanDcbIndex child,
    const RastanChimeraFireballSpawn *spawn,void *user)
{
    unsigned *shots=user;(void)parent;(void)child;(void)spawn;++*shots;
}
static void verify_kemmler_cycle(void)
{
    CeimGSKemmlerActor actors[CEIMGS_WING_ACTOR_SLOTS]={0};
    Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
    const RastanDcbIndex d=Rastan_ChimeraConstruct(80,120,100);
    const RastanDcbIndex other=Rastan_ChimeraConstruct(90,120,100);
    assert(d!=RASTAN_DCB_INVALID_INDEX && other!=RASTAN_DCB_INVALID_INDEX);
    CeimGS_KemmlerObserve(actors,42u,10u,other,Rastan_DcbRead(other).timer);
    CeimGS_KemmlerObserve(actors,42u,10u,d,Rastan_DcbRead(d).timer);
    assert(actors[d/2u].evasive!=actors[other/2u].evasive);
    CeimGSKemmlerActor a={0};a.valid=1u;a.evasive=1u;
    RastanDcbView base=Rastan_DcbRead(d),player={0},before=base,v=base;
    player.x=100;player.y=100;player.life=48u;
    GreenJumpTerrain ground={0};
    RastanTerrainProbeOps ops={green_jump_surface,green_jump_clearance,green_jump_clearance,&ground};
    /* Real firing sequence creates exactly one native child. */
    RastanChimeraSchedulerContext ctx={0};unsigned shots=0u,rolls=0u;
    ctx.playerX=100;ctx.playerY=100;ctx.terrainOps=&ops;
    ctx.rng=mantis_test_rng;ctx.rngUser=&rolls;
    ctx.fireballSpawned=kemmler_test_fired;ctx.fireballSpawnedUser=&shots;
    assert(Rastan_ChimeraScheduledStep(d,&ctx)==RAST_CHIMERA_SCHEDULED_UPDATED);
    assert(Rastan_DcbRead(d).action2==2u);
    for(unsigned i=0u;i<18u;++i)
        assert(Rastan_ChimeraScheduledStep(d,&ctx)==RAST_CHIMERA_SCHEDULED_UPDATED);
    assert(shots==1u && Rastan_DcbRead(d).action1==RAST_CHIMERA_GROUND_MOVE);
    assert(CeimGS_KemmlerAllowAttack(&a));
    before.action1=RAST_CHIMERA_FIREBALL_ATTACK;before.action2=2u;before.step2=18u;
    CeimGS_KemmlerFired(&a);CeimGS_KemmlerAfterStep(&a,&before,&base);
    assert(a.pending && !CeimGS_KemmlerAllowAttack(&a));
    for(unsigned side=0u;side<2u;++side) {
        CeimGSKemmlerActor cycle=a;v=base;player.x=side?60:100;
        CeimGS_KemmlerPrepare(&cycle,&v,&player,0u,&ops);
        assert(!cycle.pending && cycle.walkTicks==CEIMGS_KEMMLER_WALK_TICKS);
        assert(v.action1==RAST_CHIMERA_LEAP_RISE && v.xtra1==(side?1u:0xFFFFu));
        for(unsigned i=0u;i<5u;++i)Rastan_ChimeraAdvanceLeapRise(&v);
        Rastan_ChimeraAdvanceLeapRise(&v);
        for(unsigned i=1u;i<6u;++i)Rastan_ChimeraAdvanceLeapFall(&v);
        assert(v.x==(side?113:47) && v.y==100);
        Rastan_ChimeraAdvanceLeapFall(&v);
        assert(v.action1==RAST_CHIMERA_GROUND_MOVE);
        for(unsigned i=0u;i<CEIMGS_KEMMLER_WALK_TICKS;++i) {
            assert(!CeimGS_KemmlerAllowAttack(&cycle));
            CeimGS_KemmlerAfterStep(&cycle,&v,&v);
        }
        assert(CeimGS_KemmlerAllowAttack(&cycle));
        CeimGS_KemmlerFired(&cycle);CeimGS_KemmlerAfterStep(&cycle,&before,&v);
        assert(cycle.pending);
    }
    v=base;player.x=100;
    CeimGS_KemmlerPrepare(&a,&v,&player,0u,NULL);
    assert(v.action1==RAST_CHIMERA_GROUND_MOVE && a.walkTicks==CEIMGS_KEMMLER_WALK_TICKS);
    a.evasive=0u;assert(CeimGS_KemmlerAllowAttack(&a));
    Rastan_DcbRuntimeReset();
}
static void verify_harpie_personalities(void)
{
    CeimGSWingedManActor actors[CEIMGS_WING_ACTOR_SLOTS]={0};
    RastanDcbIndex slots[5];unsigned used=0u;
    Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
    for(unsigned i=0u;i<5u;++i) {
        slots[i]=Rastan_PursuitFlyerConstruct(RAST_PURSUIT_FLYER_BAT,(int16_t)(60u+i),80,124);
        assert(slots[i]!=RASTAN_DCB_INVALID_INDEX);
    }
    for(unsigned i=5u;i>0u;--i) {
        const RastanDcbIndex d=slots[i-1u];
        CeimGS_HarpieObserve(actors,42u,10u,d,Rastan_DcbRead(d).timer);
        const unsigned persona=(unsigned)actors[d/2u].tactic;
        assert(persona<5u && !(used&(1u<<persona)));used|=1u<<persona;
    }
    assert(used==31u);
    CeimGSWingedManActor a={0};a.valid=1u;a.tactic=CEIMGS_WING_INTERCEPTOR;
    RastanDcbView flyer=Rastan_DcbRead(slots[0]),player={0};
    player.x=124;player.y=140;player.life=48u;
    (void)CeimGS_WingedManSteer(&a,&flyer,&player,0u,0u,0);
    assert(flyer.action1==RAST_FLYING_FAST_PURSUIT && flyer.life==RAST_BAT_LIFE);
    a.tactic=CEIMGS_WING_AMBUSHER;player.x=80;player.y=90;
    assert(!CeimGS_WingedManAdmitAttack(&a,&flyer,&player) && a.retreat==16u);
    a.retreat=0u;assert(CeimGS_WingedManAdmitAttack(&a,&flyer,&player));
    flyer.action2=RAST_PURSUIT_FLYER_ACTION2_ATTACK;flyer.step2=3u;
    (void)CeimGS_WingedManSteer(&a,&flyer,&player,0u,0u,0);
    assert(flyer.step2==3u && flyer.life==RAST_BAT_LIFE);
    Rastan_DcbRuntimeReset();
}
static bool serpent_test_allow(RastanDcbIndex d,const RastanDcbView *v,void *user)
{
    unsigned *calls=user;(void)d;assert(v->type==RAST_SNAKE_TYPE);
    ++*calls;return true;
}
static bool serpent_test_deny(RastanDcbIndex d,const RastanDcbView *v,void *user)
{
    (void)serpent_test_allow(d,v,user);return false;
}
static void verify_serpent_personalities(void)
{
    CeimGSGroundWarriorActor actors[CEIMGS_WING_ACTOR_SLOTS]={0};
    RastanDcbIndex slots[5];unsigned used=0u;
    Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
    for(unsigned i=0u;i<5u;++i) {
        slots[i]=Rastan_SnakeConstruct((int16_t)(80u+i),100,95);
        assert(slots[i]!=RASTAN_DCB_INVALID_INDEX);
    }
    for(unsigned i=5u;i>0u;--i) {
        const RastanDcbIndex d=slots[i-1u];
        CeimGS_SerpentObserve(actors,42u,10u,d,Rastan_DcbRead(d).timer);
        const unsigned persona=(unsigned)actors[d/2u].tactic;
        assert(persona<5u && !(used&(1u<<persona)));used|=1u<<persona;
    }
    assert(used==31u);
    CeimGSGroundWarriorActor a={0};a.valid=1u;a.tactic=CEIMGS_WING_AMBUSHER;
    RastanDcbView v=Rastan_DcbRead(slots[0]),player={0};
    player.x=100;player.y=100;player.life=48u;
    assert(!CeimGS_GroundWarriorAdmitAttack(&a,&v,&player) && !a.retreat);
    player.x=95;
    assert(!CeimGS_GroundWarriorAdmitAttack(&a,&v,&player) && a.retreat==8u);
    a.retreat=0u;assert(CeimGS_GroundWarriorAdmitAttack(&a,&v,&player));
    GreenJumpTerrain ground={0};
    RastanTerrainProbeOps ops={green_jump_surface,green_jump_clearance,green_jump_clearance,&ground};
    a=(CeimGSGroundWarriorActor){0};a.valid=1u;a.tactic=CEIMGS_WING_OPPORTUNIST;a.approaches=2u;
    assert(CeimGS_GroundWarriorAdmitAttack(&a,&v,&player));
    RastanDcbView before=v,after=v;
    before.action1=RAST_SNAKE_COMBAT_DRAW;before.action2=1u;before.step2=8u;
    CeimGS_GroundWarriorAttackCompleted(&a,&before,&after);
    assert(CeimGS_GroundWarriorTryRetreatJump(&a,&after,&player,0u,&ops));
    assert(after.action1==RAST_SNAKE_LEAP_RISE && after.xtra1==0xFFFEu);
    a.tactic=CEIMGS_WING_PURSUER;player.y=240;
    assert(!CeimGS_GroundWarriorTryCliffPursuit(&a,&v,&player,&ops));
    a.cliffFlight=1u;after.action1=RAST_SNAKE_LEDGE_FALL;
    assert(CeimGS_GroundWarriorCliffAttack(&a,&after,&player)==0u);

    /* Production scheduler, native range and optional admission. */
    const RastanDcbIndex d=slots[0];unsigned calls=0u;
    RastanSnakeSchedulerContext ctx={0};
    ctx.terrainOps=&ops;ctx.playerX=107;ctx.playerY=100;ctx.attackUser=&calls;
    assert(Rastan_SnakeScheduledStep(d,&ctx)==RAST_SNAKE_SCHEDULED_UPDATED);
    assert(Rastan_DcbRead(d).action2==0u);
    Rastan_DcbWrite(d,&v);ctx.allowEarlyAttack=serpent_test_allow;
    assert(Rastan_SnakeScheduledStep(d,&ctx)==RAST_SNAKE_SCHEDULED_UPDATED);
    assert(calls==1u && Rastan_DcbRead(d).action2==1u && Rastan_DcbRead(d).step2==1u);
    ctx.allowEarlyAttack=serpent_test_deny;ctx.allowAttack=serpent_test_deny;
    for(unsigned i=0u;i<8u;++i)
        assert(Rastan_SnakeScheduledStep(d,&ctx)==RAST_SNAKE_SCHEDULED_UPDATED);
    assert(calls==1u && Rastan_DcbRead(d).action2==0u);
    Rastan_DcbWrite(d,&v);ctx.playerX=95;ctx.allowEarlyAttack=NULL;
    assert(Rastan_SnakeScheduledStep(d,&ctx)==RAST_SNAKE_SCHEDULED_UPDATED);
    assert(calls==2u && Rastan_DcbRead(d).action2==0u);
    Rastan_DcbWrite(d,&v);ctx.allowAttack=NULL;
    assert(Rastan_SnakeScheduledStep(d,&ctx)==RAST_SNAKE_SCHEDULED_UPDATED);
    assert(Rastan_DcbRead(d).action2==1u);
    Rastan_DcbRuntimeReset();
}
static bool goat_test_allow(RastanDcbIndex d, const RastanDcbView *v, void *user)
{
    unsigned *calls = user;
    (void)d;
    assert(v->type == RAST_DCBSKEL_GOAT_MAN_TYPE && v->action2 == 0u);
    ++*calls;
    return true;
}

static bool goat_test_deny(RastanDcbIndex d, const RastanDcbView *v, void *user)
{
    (void)goat_test_allow(d, v, user);
    return false;
}

/* Synthetic flat terrain: support starts at y=130, clearance above is empty. */
static uint16_t goat_test_terrain(uint32_t address, void *user)
{
    (void)user;
    if (address >= 0xE1A000u && address < 0xE1A200u)
        return (uint16_t)(((address - 0xE1A000u) / 2u) * 64u);
    if (address >= 0x063000u && address < 0x067000u)
        return ((address - 0x063000u) / 64u >= 130u) ? 0x8000u : 0u;
    return 0u;
}

static uint16_t goat_test_rng(void *user)
{
    unsigned *calls = user;
    ++*calls;
    return 1u;
}

static void verify_goat_personalities(void)
{
    CeimGSGroundWarriorActor actors[CEIMGS_WING_ACTOR_SLOTS] = {0};
    RastanDcbIndex slots[5];
    unsigned used = 0u;
    Rastan_DcbRuntimeReset();
    Rastan_DcbRuntimeInitPlayerBase();
    for (unsigned i = 0u; i < 5u; ++i)
    {
        slots[i] = Rastan_GoatConstruct((int16_t)(80u + i), 128, 95);
        assert(slots[i] != RASTAN_DCB_INVALID_INDEX);
    }

    Rastan_DcbTickAutoTimers();
    for (unsigned i = 5u; i > 0u; --i)
    {
        const RastanDcbIndex d = slots[i - 1u];
        CeimGS_GoatObserve(actors, 42u, 10u, d, Rastan_DcbRead(d).timer);
        const unsigned persona = (unsigned)actors[d / 2u].tactic;
        assert(persona < 5u && !(used & (1u << persona)));
        used |= 1u << persona;
    }
    assert(used == 31u);

    const RastanDcbIndex d = slots[0];
    RastanDcbView v = Rastan_DcbRead(d), player = {0};
    player.x = 100;
    player.y = v.y;
    player.life = 48u;
    CeimGSGroundWarriorActor a = {0};
    a.valid = 1u;
    a.tactic = CEIMGS_WING_AMBUSHER;
    assert(!CeimGS_GroundWarriorAdmitAttack(&a, &v, &player) && !a.retreat);
    player.x = 95;
    assert(!CeimGS_GroundWarriorAdmitAttack(&a, &v, &player) && a.retreat == 8u);
    CeimGS_GroundWarriorSteer(&a, &v, &player, 0u, 0);
    assert(v.xtra1 == 0xFFFEu);
    a.retreat = 0u;
    assert(CeimGS_GroundWarriorAdmitAttack(&a, &v, &player));

    a = (CeimGSGroundWarriorActor){0};
    a.valid = 1u;
    a.tactic = CEIMGS_WING_PURSUER;
    CeimGS_GroundWarriorSteer(&a, &v, &player, 0u, 2);
    assert(v.xtra1 == 0xFFFEu);
    a.tactic = CEIMGS_WING_IMPATIENT;
    CeimGS_GroundWarriorSteer(&a, &v, &player, 0u, 2);
    assert(v.xtra1 == 2u && v.x == 80 && v.y == 100);

    /* Interceptor uses the Goat-specific short envelope, independent of the
     * original RNG. A declined decision is not retried until separation. */
    unsigned yes = 0u;
    player.x = 106;
    for (uint32_t seed = 0u; seed < 4096u; ++seed)
    {
        CeimGSGroundWarriorActor candidate = {0};
        candidate.valid = 1u;
        candidate.tactic = CEIMGS_WING_INTERCEPTOR;
        candidate.frame = 100u;
        if (CeimGS_GroundWarriorTryEarlyAttack(&candidate, &v, &player, seed, d))
            ++yes;
        assert(candidate.earlyAttackTried);
        assert(!CeimGS_GroundWarriorTryEarlyAttack(&candidate, &v, &player, seed, d));
        player.x = 128;
        CeimGS_GroundWarriorSteer(&candidate, &v, &player, 0u, 0);
        assert(!candidate.earlyAttackTried);
        player.x = 106;
    }
    assert(yes > 1800u && yes < 2300u);
    a = (CeimGSGroundWarriorActor){0};
    a.valid = 1u;
    a.tactic = CEIMGS_WING_INTERCEPTOR;
    player.x = 99;
    assert(!CeimGS_GroundWarriorTryEarlyAttack(&a, &v, &player, 1u, d));
    player.x = 112;
    assert(!CeimGS_GroundWarriorTryEarlyAttack(&a, &v, &player, 1u, d));
    player.x = 106;
    player.y = 150;
    assert(!CeimGS_GroundWarriorTryEarlyAttack(&a, &v, &player, 1u, d));
    assert(!a.earlyAttackTried);
    player.y = 100;

    /* A completed ten-frame native thrust sequence can arm one retreat. */
    GreenJumpTerrain ground = {0};
    RastanTerrainProbeOps ops = {green_jump_surface, green_jump_clearance,
        green_jump_clearance, &ground};
    for (unsigned side = 0u; side < 2u; ++side)
    {
        a = (CeimGSGroundWarriorActor){0};
        a.valid = 1u;
        a.tactic = CEIMGS_WING_OPPORTUNIST;
        a.approaches = 2u;
        player.x = side ? 65 : 95;
        assert(CeimGS_GroundWarriorAdmitAttack(&a, &v, &player));
        RastanDcbView before = v, after = v;
        before.action1 = RAST_GOAT_COMBAT_DRAW;
        before.action2 = 1u;
        before.step2 = 9u;
        CeimGS_GroundWarriorAttackCompleted(&a, &before, &after);
        assert(!CeimGS_GroundWarriorTryRetreatJump(&a, &after, &player, 0u, &ops));
        before.step2 = 10u;
        CeimGS_GroundWarriorAttackCompleted(&a, &before, &after);
        CeimGSGroundWarriorActor blocked = a;
        ground.blocked = 1u;
        ground.blockedX = side ? 92 : 68;
        assert(!CeimGS_GroundWarriorTryRetreatJump(&blocked, &after, &player, 0u, &ops));
        ground.blocked = 0u;
        blocked = a;
        ground.hole = 1u;
        assert(!CeimGS_GroundWarriorTryRetreatJump(&blocked, &after, &player, 0u, &ops));
        ground.hole = 0u;
        assert(CeimGS_GroundWarriorTryRetreatJump(&a, &after, &player, 0u, &ops));
        assert(after.action1 == RAST_GOAT_LEAP_RISE && after.xtra1 == (side ? 2u : 0xFFFEu));
        for (unsigned i = 0u; i < 5u; ++i)
            Rastan_GoatAdvanceLeapRise(&after);
        for (unsigned i = 0u; i < 5u; ++i)
            Rastan_GoatAdvanceLeapFall(&after);
        assert(after.x == (side ? 112 : 48) && after.y == 100);
        assert(after.action1 == RAST_GOAT_GROUND_MOVE && after.life == v.life);
        assert(a.postAttackJumpCooldown == CEIMGS_GREEN_RETREAT_JUMP_COOLDOWN);
        assert(!CeimGS_GroundWarriorTryRetreatJump(&a, &after, &player, 0u, &ops));
    }
    /* Goat Ambusher may jump on a feint, without completing an attack.
     * An unsafe route retains the original walking retreat. */
    for (unsigned side = 0u; side < 2u; ++side)
    {
        CeimGSGroundWarriorActor feint = {0};
        RastanDcbView jumping = v;
        feint.valid = 1u;
        feint.tactic = CEIMGS_WING_AMBUSHER;
        player.x = side ? 65 : 95;
        assert(!CeimGS_GroundWarriorAdmitAttack(&feint, &jumping, &player));
        assert(feint.retreat == 8u);

        CeimGSGroundWarriorActor blocked = feint;
        ground.blocked = 1u;
        ground.blockedX = side ? 92 : 68;
        assert(!CeimGS_GroundWarriorTryRetreatJump(&blocked, &jumping, &player, 0u, &ops));
        assert(blocked.retreat == 8u && jumping.action1 == RAST_GOAT_GROUND_MOVE);
        assert(blocked.postAttackJumpCooldown == CEIMGS_GREEN_RETREAT_JUMP_COOLDOWN);
        ground.blocked = 0u;

        assert(CeimGS_GroundWarriorTryRetreatJump(&feint, &jumping, &player, 0u, &ops));
        assert(jumping.action1 == RAST_GOAT_LEAP_RISE && jumping.action2 == 0u);
        assert(jumping.xtra1 == (side ? 2u : 0xFFFEu));
        assert(!feint.retreat && feint.postAttackJumpCooldown == CEIMGS_GREEN_RETREAT_JUMP_COOLDOWN);
        for (unsigned i = 0u; i < 5u; ++i)
            Rastan_GoatAdvanceLeapRise(&jumping);
        for (unsigned i = 0u; i < 5u; ++i)
            Rastan_GoatAdvanceLeapFall(&jumping);
        assert(jumping.x == (side ? 112 : 48) && jumping.y == v.y);
        assert(jumping.action1 == RAST_GOAT_GROUND_MOVE && jumping.life == v.life);
        assert(!CeimGS_GroundWarriorTryRetreatJump(&feint, &jumping, &player, 0u, &ops));
    }

    a.tactic = CEIMGS_WING_PURSUER;
    player.y = 240;
    assert(!CeimGS_GroundWarriorTryCliffPursuit(&a, &v, &player, &ops));

    /* Real Goat scheduler: native movement first, optional new attack only. */
    RastanTerrainMemory memory = {goat_test_terrain, NULL};
    RastanDcbskelSchedulerContext ctx = {0};
    unsigned calls = 0u, rolls = 0u;
    ctx.terrainMemory = &memory;
    ctx.playerX = 107;
    ctx.playerY = 100;
    ctx.rng = goat_test_rng;
    ctx.rngUser = &rolls;
    ctx.attackUser = &calls;
    Rastan_DcbWrite(d, &v);
    assert(Rastan_GoatScheduledStep(d, &ctx) == RAST_DCBSKEL_UPDATED);
    assert(Rastan_DcbRead(d).x == 82 && Rastan_DcbRead(d).action2 == 0u && rolls == 1u);

    Rastan_DcbWrite(d, &v);
    ctx.allowEarlyAttack = goat_test_allow;
    assert(Rastan_GoatScheduledStep(d, &ctx) == RAST_DCBSKEL_UPDATED);
    assert(calls == 1u && Rastan_DcbRead(d).step2 == 1u && rolls == 2u);
    ctx.allowAttack = goat_test_deny;
    ctx.allowEarlyAttack = goat_test_deny;
    for (unsigned i = 0u; i < 10u; ++i)
        assert(Rastan_GoatScheduledStep(d, &ctx) == RAST_DCBSKEL_UPDATED);
    assert(calls == 1u && rolls == 2u && Rastan_DcbRead(d).action2 == 0u);

    Rastan_DcbWrite(d, &v);
    ctx.playerX = 95;
    ctx.allowEarlyAttack = NULL;
    assert(Rastan_GoatScheduledStep(d, &ctx) == RAST_DCBSKEL_UPDATED);
    assert(calls == 2u && Rastan_DcbRead(d).action1 == RAST_GOAT_GROUND_MOVE);
    Rastan_DcbWrite(d, &v);
    ctx.allowAttack = NULL;
    assert(Rastan_GoatScheduledStep(d, &ctx) == RAST_DCBSKEL_UPDATED);
    assert(Rastan_DcbRead(d).action2 == 1u && Rastan_DcbRead(d).step2 == 1u);

    /* A reused slot must not inherit feints, retreat or jump cooldown. */
    actors[d / 2u].retreat = 12u;
    actors[d / 2u].postAttackJumpCooldown = 60u;
    Rastan_DcbFree(d);
    const RastanDcbIndex fresh = Rastan_GoatConstruct(80, 128, 95);
    assert(fresh != RASTAN_DCB_INVALID_INDEX);
    Rastan_DcbTickAutoTimers();
    CeimGS_GoatObserve(actors, 42u, 11u, fresh, Rastan_DcbRead(fresh).timer);
    assert(!actors[fresh / 2u].retreat && !actors[fresh / 2u].postAttackJumpCooldown);
    Rastan_DcbRuntimeReset();
}

static void verify_gameplay_hot_swap(void)
{
    CeimGSGame *g=calloc(1u,sizeof(*g));
    CeimGSPlay *p=calloc(1u,sizeof(*p));
    assert(g && p);
    CeimGS_GameSetGameplayEnhanced(g,1u);
    assert(g->gameplayEnhanced==1u && g->play==NULL);
    g->play=p;g->paused=1u;
    p->engine.frameCounter=123u;p->respawns=2u;
    CeimGS_GameSetGameplayEnhanced(g,1u);
    assert(g->gameplayEnhanced==1u && p->gameplayMode==CEIMGS_GAMEPLAY_ENHANCED);
    p->greenActors[1].valid=1u;p->greenActors[1].retreat=8u;
    p->greenActors[1].postAttackJumpCooldown=60u;
    p->swordActors[1].valid=1u;p->swordActors[1].retreat=8u;
    p->skeletonActors[1].valid=1u;p->skeletonActors[1].retreat=12u;
    p->kemmlerActors[1].valid=1u;p->kemmlerActors[1].walkTicks=16u;
    p->harpieActors[1].valid=1u;p->harpieActors[1].retreat=16u;
    p->serpentActors[1].valid=1u;p->serpentActors[1].retreat=12u;
    p->goatActors[1].valid=1u;p->goatActors[1].retreat=12u;
    p->mantisActors[1].valid=1u;p->mantisActors[1].retreat=16u;
    CeimGS_GameSetGameplayEnhanced(g,0u);
    assert(!p->greenActors[1].valid && !p->greenActors[1].retreat &&
           !p->greenActors[1].postAttackJumpCooldown);
    assert(!p->mantisActors[1].valid && !p->mantisActors[1].retreat);
    assert(!p->swordActors[1].valid && !p->swordActors[1].retreat);
    assert(!p->skeletonActors[1].valid && !p->skeletonActors[1].retreat);
    assert(!p->kemmlerActors[1].valid && !p->kemmlerActors[1].walkTicks);
    assert(!p->harpieActors[1].valid && !p->harpieActors[1].retreat);
    assert(!p->serpentActors[1].valid && !p->serpentActors[1].retreat);
    assert(!p->goatActors[1].valid && !p->goatActors[1].retreat);
    assert(g->gameplayEnhanced==0u && p->gameplayMode==CEIMGS_GAMEPLAY_ORIGINAL);
    assert(p->enhancedRulesUsed==1u); /* switching back retains the Enhanced name marker */
    assert(g->play==p && g->paused==1u && p->engine.frameCounter==123u && p->respawns==2u);
    CeimGS_GameSetGameplayEnhanced(g,2u);
    assert(g->gameplayEnhanced==0u && p->gameplayMode==CEIMGS_GAMEPLAY_ORIGINAL);
    g->demoActive=1u;p->demoActive=1u;p->enhancedRulesUsed=0u;
    CeimGS_GameSetGameplayEnhanced(g,1u);
    assert(g->gameplayEnhanced==1u && p->gameplayMode==CEIMGS_GAMEPLAY_ORIGINAL);
    assert(p->enhancedRulesUsed==0u);
    g->demoActive=0u;p->demoActive=0u;g->sessionEnded=1u;
    CeimGS_GameSetGameplayEnhanced(g,1u);
    assert(g->gameplayEnhanced==1u && p->gameplayMode==CEIMGS_GAMEPLAY_ORIGINAL);
    free(p);free(g);
}
static void verify_pause_layers(void)
{
    CeimGSHostPause state={0};
    static const CeimGSSettingsPrompt menus[]={
        CEIMGS_SETTINGS_HELP,CEIMGS_SETTINGS_KEYBOARD,CEIMGS_SETTINGS_JOYSTICK,
        CEIMGS_SETTINGS_SOUND,CEIMGS_SETTINGS_CHEATS,CEIMGS_SETTINGS_PRESENTATION,
        CEIMGS_SETTINGS_GAMEPLAY};
    for(unsigned manual=0u;manual<=1u;++manual) {
        memset(&state,0,sizeof(state));
        if(manual)assert(CeimGS_HostPauseToggleManual(&state)==1u);
        assert(CeimGS_HostPauseEffective(&state)==manual);
        for(unsigned i=0u;i<sizeof(menus)/sizeof(menus[0]);++i) {
            assert(CeimGS_HostPauseSetSettings(&state,menus[i])==1u);
            assert(state.manual==manual && CeimGS_HostPauseHasMenu(&state));
            assert(!CeimGS_HostPauseAllowsToggle(&state,0));
            assert(CeimGS_HostPauseToggleManual(&state)==1u && state.manual==manual);
            /* Switching from one information/sound panel to another must
             * neither resume the game nor acquire a new manual pause. */
            assert(CeimGS_HostPauseSetSettings(&state,menus[(i+1u)%(sizeof(menus)/sizeof(menus[0]))])==1u);
            assert(CeimGS_HostPauseSetSettings(&state,CEIMGS_SETTINGS_NONE)==manual);
            assert(state.manual==manual && !CeimGS_HostPauseHasMenu(&state));
        }
        assert(CeimGS_HostPauseSetQuit(&state,1u)==1u);
        assert(!CeimGS_HostPauseAllowsToggle(&state,0));
        assert(CeimGS_HostPauseSetQuit(&state,0u)==manual);
        static const unsigned toggleKeys[]={0x76u,0x77u,0x78u,0x79u,0x7Au};
        for(unsigned i=0u;i<sizeof(toggleKeys)/sizeof(toggleKeys[0]);++i) {
            assert(CeimGS_ToggleForKey(toggleKeys[i])!=CEIMGS_TOGGLE_NONE);
            assert(CeimGS_HostPauseAllowsToggle(&state,0));
            assert(!CeimGS_HostPauseAllowsToggle(&state,1));
            assert(CeimGS_HostPauseEffective(&state)==manual);
        }
        if(manual)assert(CeimGS_HostPauseToggleManual(&state)==0u);
        assert(!CeimGS_HostPauseEffective(&state));
    }
}

static void verify_upward_contact_damage(void)
{
    RastanDcbView v={0};
    RastanUpwardSegmentedFrame f;
    v.xtra1=5u;v.xtra2=25u;v.xtra3=2u;
    f=Rastan_UpwardSegmentedAdvance(&v);
    assert(v.action1==0u && f.extension==7u && f.collisionActive && f.contactDamage==48u);
    v.xtra3=62u;
    f=Rastan_UpwardSegmentedAdvance(&v);
    assert(v.action1==2u && f.extension==57u && f.collisionActive && f.contactDamage==12u);
    f=Rastan_UpwardSegmentedAdvance(&v);
    assert(f.extension==52u && f.collisionActive && f.contactDamage==12u);
    v.xtra3=2u;
    f=Rastan_UpwardSegmentedAdvance(&v);
    assert(v.action1==4u && v.step1==24u && f.extension==2u && !f.collisionActive && f.contactDamage==0u);
    v.step1=0u;
    f=Rastan_UpwardSegmentedAdvance(&v);
    assert(v.action1==0u && f.extension==7u && f.collisionActive && f.contactDamage==48u);
}
static void verify_viewport_publication(void)
{
    static uint8_t logical[65536], visible[65536];
    RastanVisibleViewportState viewport={logical,sizeof(logical),visible,sizeof(visible)};
    memset(logical,0x3Cu,sizeof(logical));
    memset(visible,0xA5u,sizeof(visible));
    assert(Rastan_VisibleViewportPublish(&viewport)==RASTAN_VISIBLE_VIEWPORT_OK);
    for(size_t i=0u;i<sizeof(visible);++i) {
        size_t delta=i>=0x2F10u?i-0x2F10u:sizeof(visible);
        unsigned inside=delta/160u<160u && delta%160u<128u;
        assert(visible[i]==(inside?0x3Cu:0xA5u));
    }
    memset(visible,0xA5u,sizeof(visible));
    viewport.visibleSize=sizeof(visible)-1u;
    assert(Rastan_VisibleViewportPublish(&viewport)==RASTAN_VISIBLE_VIEWPORT_INVALID_ARGUMENT);
    for(size_t i=0u;i<sizeof(visible);++i)assert(visible[i]==0xA5u);
    viewport.visibleBankE1=logical;
    viewport.visibleSize=sizeof(logical);
    assert(Rastan_VisibleViewportPublish(&viewport)==RASTAN_VISIBLE_VIEWPORT_OVERLAPPING_STORAGE);
    for(size_t i=0u;i<sizeof(logical);++i)assert(logical[i]==0x3Cu);
}
int main(void)
{
    verify_viewport_publication();
    verify_settings();
    verify_gameplay_hot_swap();
    verify_winged_man_animation();
    verify_winged_man_tactics();
    verify_winged_man_personality_allocation();
    verify_green_warrior_personalities();
    verify_green_retreat_jump();
    verify_green_retreat_jump_cooldown();
    verify_green_interceptor_early_attack();
    verify_ground_cliff_pursuit();
    verify_sword_personalities();
    verify_skeleton_personalities();
    verify_kemmler_cycle();
    verify_harpie_personalities();
    verify_serpent_personalities();
    verify_goat_personalities();
    verify_cliff_air_attack_dispatch();
    verify_mantis_personalities();
    verify_actor_presentation();
    {
        uint8_t palette[32]={0};
        /* Synthetic palette reflecting the observed IIgs color families,
         * not a copy of the original palette or its index assignments. */
        palette[2]=0x42u;palette[3]=0x0Bu; /* warm rock */
        palette[4]=0x80u;palette[5]=0x00u; /* dark green */
        palette[6]=0xC0u;palette[7]=0x00u; /* bright green */
        palette[8]=0xEEu;palette[9]=0x0Eu; /* near-white foam */
        palette[10]=0x9Fu;palette[11]=0x00u; /* unrelated cyan/blue */
        palette[12]=0xF0u;palette[13]=0x0Fu; /* yellow */
        palette[14]=0xAAu;palette[15]=0x0Au; /* gray */
        const CeimGSWaterColors colors=CeimGS_WaterColors(palette);
        assert(colors.valid && colors.highlight==4u && colors.dim==3u);
        assert(colors.greenValid && colors.greenDim==2u);
        unsigned selected=0u;
        for(unsigned y=9u;y<=15u;++y)
            for(unsigned x=57u;x<=61u;++x)
                for(unsigned map=0u;map<256u;++map)
                    selected+=(unsigned)CeimGS_WaterCell(0u,x,y,(uint16_t)map);
        assert(selected==28u);
        selected=0u;
        for(unsigned y=4u;y<=10u;++y)
            for(unsigned x=174u;x<=186u;++x)
                for(unsigned map=0u;map<256u;++map)
                    selected+=(unsigned)CeimGS_WaterCell(0u,x,y,(uint16_t)map);
        assert(selected==40u);
        assert(CeimGS_WaterCell(0u,175u,5u,0xD9u));
        assert(CeimGS_WaterCell(0u,182u,5u,0x68u));
        assert(CeimGS_WaterCell(0u,181u,7u,0x64u));
        assert(CeimGS_WaterCell(0u,184u,9u,0x58u));
        assert(!CeimGS_WaterCell(0u,181u,5u,0x64u));
        assert(!CeimGS_WaterCell(0u,181u,6u,0xFFFFu));
        assert(!CeimGS_WaterCell(0u,185u,7u,0x58u));
        assert(!CeimGS_WaterCell(0u,177u,8u,0x59u));
        assert(!CeimGS_WaterCell(0u,184u,9u,0x59u));
        assert(!CeimGS_WaterCell(6u,175u,5u,0xD9u));
        assert(!CeimGS_WaterCell(9u,175u,5u,0xD9u));
        for(unsigned phase=0u;phase<12u;++phase) {
            unsigned count=0u;
            assert(CeimGS_WaterPhase(phase)==(phase==0u || phase==6u || phase==9u));
            for(unsigned y=7u;y<=16u;++y)
                for(unsigned x=21u;x<=105u;++x)
                    for(unsigned map=0u;map<256u;++map)
                        if((phase!=0u || x<57u || x>61u || y<9u || y>15u) &&
                           CeimGS_WaterCell(phase,x,y,(uint16_t)map))++count;
            assert(count==(phase==6u?48u:phase==9u?66u:0u));
        }
        assert(CeimGS_WaterCell(6u,90u,11u,0x8Au));
        assert(CeimGS_WaterCell(6u,104u,14u,0x33u));
        assert(CeimGS_WaterCell(6u,102u,15u,0x2Fu));
        assert(!CeimGS_WaterCell(6u,103u,15u,0x2Fu));
        assert(!CeimGS_WaterCell(6u,93u,12u,0x2Cu));
        assert(CeimGS_WaterCell(9u,22u,8u,0x13u));
        assert(CeimGS_WaterCell(9u,37u,10u,0x60u));
        assert(CeimGS_WaterCell(9u,42u,11u,0x0Cu));
        assert(!CeimGS_WaterCell(9u,33u,10u,0x60u));
        assert(!CeimGS_WaterCell(9u,42u,12u,0x08u));
        assert(!CeimGS_WaterCell(9u,37u,13u,0xFFFFu));
        assert(CeimGS_WaterCell(0u,58u,10u,0x52u));
        assert(!CeimGS_WaterCell(1u,58u,10u,0x52u));
        assert(!CeimGS_WaterCell(0u,56u,10u,0x52u));
        assert(!CeimGS_WaterCell(0u,58u,10u,0x53u));
        const uint16_t word=0x4124u;
        unsigned different=0u;
        for(unsigned frame=0u;frame<8u;++frame) {
            uint16_t out=CeimGS_WaterWord(word,colors,58u*32u,10u*32u,frame);
            assert((out&0x0FF0u)==(word&0x0FF0u));
            assert((out&0xFu)==3u || (out&0xFu)==4u);
            assert((out>>12)==3u || (out>>12)==4u);
            if(out!=word)++different;
            assert(out==CeimGS_WaterWord(word,colors,58u*32u,10u*32u,frame+8u));
        }
        assert(different>0u && different<8u);
        CeimGSWaterColors foamOnly=colors;foamOnly.greenValid=false;
        for(unsigned word16=0u;word16<=0xFFFFu;++word16) {
            for(unsigned frame=0u;frame<8u;frame+=2u) {
                const uint16_t out=CeimGS_WaterWord((uint16_t)word16,colors,1824u,320u,frame);
                const uint16_t foam=CeimGS_WaterWord((uint16_t)word16,foamOnly,1824u,320u,frame);
                for(unsigned shift=0u;shift<16u;shift+=4u) {
                    const unsigned before=(word16>>shift)&15u,after=(out>>shift)&15u;
                    if(before==4u)assert(after==((foam>>shift)&15u));
                    else if(before==3u)assert(after==3u || after==2u);
                    else assert(before==after);
                }
            }
        }
        /* Every selected bright-green pixel alternates twice per
         * four-phase cycle, while the unselected pixels never change. */
        unsigned greenSamples=0u;
        for(unsigned y=288u;y<320u;++y)
            for(unsigned x=1824u;x<1856u;++x) {
                unsigned changed=0u;
                for(unsigned frame=0u;frame<8u;frame+=2u) {
                    const uint16_t out=CeimGS_WaterWord(0x0030u,colors,x,y,frame);
                    assert((out&0xFF0Fu)==0u);
                    if(out==0x0020u)++changed;
                    else assert(out==0x0030u);
                }
                const bool selectedGreen=CeimGS_WaterGreenSample(x,y);
                assert(changed==(selectedGreen?2u:0u));
                greenSamples+=(unsigned)selectedGreen;
            }
        assert(greenSamples>64u && greenSamples<192u);
        palette[4]=0u;
        const CeimGSWaterColors noDarker=CeimGS_WaterColors(palette);
        assert(noDarker.valid && !noDarker.greenValid);
        assert(CeimGS_WaterWord(0x3333u,noDarker,1824u,320u,0u)==0x3333u);
        palette[6]=0u; /* A dark green alone is not the selected bright shade. */
        palette[4]=0x40u;
        assert(!CeimGS_WaterColors(palette).valid);
        memset(palette,0,sizeof(palette));
        assert(CeimGS_WaterWord(word,CeimGS_WaterColors(palette),0u,0u,0u)==word);
    }
    verify_pause_layers();
    verify_upward_contact_damage();
    /* Different consequences from the same Escape prompt depend on whether
     * an actual player game is active (demos follow frontend Y/Escape policy). */
    assert(CeimGS_QuitSelect(1u,'T')==CEIMGS_QUIT_TITLE);
    assert(CeimGS_QuitSelect(1u,'W')==CEIMGS_QUIT_EXIT);
    assert(CeimGS_QuitSelect(1u,'R')==CEIMGS_QUIT_CONTINUE);
    assert(CeimGS_QuitSelect(1u,'E')==CEIMGS_QUIT_NONE);
    assert(CeimGS_QuitSelect(1u,'N')==CEIMGS_QUIT_NONE);
    assert(CeimGS_QuitSelect(1u,0x1Bu)==CEIMGS_QUIT_CONTINUE);
    assert(CeimGS_QuitSelect(1u,'Y')==CEIMGS_QUIT_NONE);
    assert(CeimGS_QuitSelect(0u,'Y')==CEIMGS_QUIT_EXIT);
    assert(CeimGS_QuitSelect(0u,'N')==CEIMGS_QUIT_CONTINUE);
    assert(CeimGS_QuitSelect(0u,0x1Bu)==CEIMGS_QUIT_CONTINUE);
    assert(CeimGS_QuitSelect(0u,'T')==CEIMGS_QUIT_NONE);
    assert(CeimGS_QuitSelect(0u,'E')==CEIMGS_QUIT_NONE);
    assert(CeimGS_QuitSelect(0u,'W')==CEIMGS_QUIT_NONE);
    assert(CeimGS_QuitSelect(0u,'R')==CEIMGS_QUIT_NONE);
    assert(CeimGS_SoundSelect('O')==CEIMGS_SOUND_ORIGINAL);
    assert(CeimGS_SoundSelect('E')==CEIMGS_SOUND_ENHANCED);
    assert(CeimGS_SoundSelect('N')==CEIMGS_SOUND_NONE);
    assert(CeimGS_SoundSelect(0x1Bu)==CEIMGS_SOUND_CANCEL);
    assert(CeimGS_SoundSelect(0x73u)==CEIMGS_SOUND_CANCEL);
    assert(CeimGS_SoundSelect(0x74u)==CEIMGS_SOUND_NONE);
    assert(CeimGS_SoundSelect(0x77u)==CEIMGS_SOUND_NONE);
    assert(CeimGS_SoundSelect(0x72u)==CEIMGS_SOUND_NONE);
    assert(CeimGS_SoundSelect(0x70u)==CEIMGS_SOUND_NONE);
    {
        const CeimGSSettingsPrompt menus[]={CEIMGS_SETTINGS_HELP,CEIMGS_SETTINGS_KEYBOARD,
            CEIMGS_SETTINGS_JOYSTICK,CEIMGS_SETTINGS_SOUND,CEIMGS_SETTINGS_CHEATS,
            CEIMGS_SETTINGS_GAMEPLAY,CEIMGS_SETTINGS_NONE,CEIMGS_SETTINGS_NONE,
            CEIMGS_SETTINGS_NONE,CEIMGS_SETTINGS_NONE,CEIMGS_SETTINGS_NONE,
            CEIMGS_SETTINGS_PRESENTATION};
        const CeimGSToggle toggles[]={CEIMGS_TOGGLE_NONE,CEIMGS_TOGGLE_NONE,
            CEIMGS_TOGGLE_NONE,CEIMGS_TOGGLE_NONE,CEIMGS_TOGGLE_NONE,
            CEIMGS_TOGGLE_NONE,CEIMGS_TOGGLE_TICKER,CEIMGS_TOGGLE_AUTOFIRE,
            CEIMGS_TOGGLE_SCALE_DOWN,CEIMGS_TOGGLE_SCALE_UP,CEIMGS_TOGGLE_CAMERA,
            CEIMGS_TOGGLE_NONE};
        for(unsigned i=0u;i<12u;++i) {
            assert(CeimGS_SettingsPromptForKey(0x70u+i)==menus[i]);
            assert(CeimGS_ToggleForKey(0x70u+i)==toggles[i]);
            assert((unsigned)(menus[i]!=CEIMGS_SETTINGS_NONE)+
                   (unsigned)(toggles[i]!=CEIMGS_TOGGLE_NONE)==1u);
        }
        assert(CeimGS_GameplaySelect('O')==CEIMGS_GAMEPLAY_SELECT_ORIGINAL);
        assert(CeimGS_GameplaySelect('E')==CEIMGS_GAMEPLAY_SELECT_ENHANCED);
        assert(CeimGS_GameplaySelect(0x75u)==CEIMGS_GAMEPLAY_CANCEL);
        assert(CeimGS_GameplaySelect(0x1Bu)==CEIMGS_GAMEPLAY_CANCEL);
        assert(CeimGS_GameplaySelect('P')==CEIMGS_GAMEPLAY_NONE);
        assert(CeimGS_PresentationSelect('O')==CEIMGS_PRESENTATION_ORIGINAL);
        assert(CeimGS_PresentationSelect('E')==CEIMGS_PRESENTATION_ENHANCED);
        assert(CeimGS_PresentationSelect('W')==CEIMGS_PRESENTATION_WATER);
        assert(CeimGS_PresentationSelect(0x7Bu)==CEIMGS_PRESENTATION_CANCEL);
        assert(CeimGS_PresentationSelect(0x1Bu)==CEIMGS_PRESENTATION_CANCEL);
        assert(CeimGS_PresentationSelect('P')==CEIMGS_PRESENTATION_NONE);
    }
    assert(CeimGS_SoundSelect('T')==CEIMGS_SOUND_NONE);
    assert(CeimGS_SoundSelect('P')==CEIMGS_SOUND_NONE);
    assert(CeimGS_SoundSelect('1')==CEIMGS_SOUND_NONE);
    {
        unsigned row=0u,music=10u,sfx=10u;
        assert(CeimGS_SoundAdjust(0x25u,&row,&music,&sfx) && music==9u && sfx==10u);
        assert(CeimGS_SoundAdjust(0x28u,&row,&music,&sfx) && row==1u);
        for(unsigned i=0u;i<12u;++i)assert(CeimGS_SoundAdjust(0x6Du,&row,&music,&sfx));
        assert(sfx==0u && music==9u);
        assert(CeimGS_SoundAdjust(0xBBu,&row,&music,&sfx) && sfx==1u);
        assert(CeimGS_SoundAdjust(0x26u,&row,&music,&sfx) && row==0u);
        assert(CeimGS_SoundAdjust(0x27u,&row,&music,&sfx) && music==10u);
        assert(CeimGS_SoundAdjust(0x27u,&row,&music,&sfx) && music==10u);
        assert(!CeimGS_SoundAdjust('O',&row,&music,&sfx));
    }
    {
        CeimGSCommands c={{0},0u};unsigned r=0u;
        const char *inv="DEATHDEFIER",*skip="LEAPFROGGER";
        /* The first D is both a cheat prefix and right-movement key.
         * Later characters of DEATHDEFIER must remain command-only. */
        {
            CeimGSCommands movement={{0},0u};
            unsigned cmd=CeimGS_CommandKey(&movement,'D',0);
            assert(cmd==RASTAN_COMMAND_TYPING);
            assert(CeimGS_CommandFeedsGameplayMovement(&movement,'D',cmd));
            cmd=CeimGS_CommandKey(&movement,'D',1);
            assert(cmd==RASTAN_COMMAND_TYPING);
            assert(CeimGS_CommandFeedsGameplayMovement(&movement,'D',cmd));
            cmd=CeimGS_CommandKey(&movement,'E',0);
            assert(cmd==RASTAN_COMMAND_TYPING);
            assert(!CeimGS_CommandFeedsGameplayMovement(&movement,'E',cmd));
            cmd=CeimGS_CommandKey(&movement,'A',0);
            assert(cmd==RASTAN_COMMAND_TYPING);
            cmd=CeimGS_CommandKey(&movement,'T',0);
            assert(cmd==RASTAN_COMMAND_TYPING);
            cmd=CeimGS_CommandKey(&movement,'H',0);
            assert(cmd==RASTAN_COMMAND_TYPING);
            cmd=CeimGS_CommandKey(&movement,'D',0);
            assert(cmd==RASTAN_COMMAND_TYPING);
            assert(!CeimGS_CommandFeedsGameplayMovement(&movement,'D',cmd));
        }
        for(unsigned i=0u;inv[i];++i) {
            r=CeimGS_CommandKey(&c,(unsigned)inv[i],0);
            assert(r==(inv[i+1u]?RASTAN_COMMAND_TYPING:RASTAN_COMMAND_INVULNERABILITY));
            if(inv[i+1u])assert(CeimGS_CommandKey(&c,(unsigned)inv[i],1)==RASTAN_COMMAND_TYPING);
        }
        for(unsigned i=0u;skip[i];++i)r=CeimGS_CommandKey(&c,(unsigned)skip[i],0);
        assert(r==RASTAN_COMMAND_SKIP && c.length==0u);
        /* Original I-leading cheat strings must no longer start a prefix. */
        assert(CeimGS_CommandKey(&c,'I',0)==RASTAN_COMMAND_NONE);
        assert(CeimGS_CommandKey(&c,'I',1)==RASTAN_COMMAND_NONE);
        assert(CeimGS_CommandKey(&c,'S',0)==RASTAN_COMMAND_NONE); /* retired SHAPESHIFTER */
        assert(CeimGS_CommandKey(&c,'X',0)==RASTAN_COMMAND_NONE);
        assert(CeimGS_CommandKey(&c,9u,0)==RASTAN_COMMAND_NONE);
        assert(CeimGS_CommandKey(&c,'M',0)==RASTAN_COMMAND_NONE);
        assert(CeimGS_CommandKey(&c,'D',1)==RASTAN_COMMAND_TYPING);
        assert(CeimGS_CommandKey(&c,'L',1)==RASTAN_COMMAND_TYPING);
        assert(c.length==0u);

        /* Recognizer can restart at L after a typo in DE..., and at D
         * after a typo in LE..., without requiring a second keypress. */
        assert(CeimGS_CommandKey(&c,'D',0)==RASTAN_COMMAND_TYPING);
        assert(CeimGS_CommandKey(&c,'E',0)==RASTAN_COMMAND_TYPING);
        assert(CeimGS_CommandKey(&c,'L',0)==RASTAN_COMMAND_TYPING);
        for(unsigned i=1u;skip[i];++i)
            r=CeimGS_CommandKey(&c,(unsigned)skip[i],0);
        assert(r==RASTAN_COMMAND_SKIP && c.length==0u);

        assert(CeimGS_CommandKey(&c,'L',0)==RASTAN_COMMAND_TYPING);
        assert(CeimGS_CommandKey(&c,'E',0)==RASTAN_COMMAND_TYPING);
        assert(CeimGS_CommandKey(&c,'D',0)==RASTAN_COMMAND_TYPING);
        for(unsigned i=1u;inv[i];++i)
            r=CeimGS_CommandKey(&c,(unsigned)inv[i],0);
        assert(r==RASTAN_COMMAND_INVULNERABILITY && c.length==0u);

        /* Verify lower-case typed phrases retain their original semantics. */
        for(const char *p="deathdefier";*p;++p)
            r=CeimGS_CommandKey(&c,(unsigned)*p,0);
        assert(r==RASTAN_COMMAND_INVULNERABILITY && c.length==0u);
        for(const char *p="leapfrogger";*p;++p)
            r=CeimGS_CommandKey(&c,(unsigned)*p,0);
        assert(r==RASTAN_COMMAND_SKIP && c.length==0u);
    }

    CeimGSGame *game;
    uint8_t *plain;
    uint8_t *packed;
    size_t packedSize = 0u;
    size_t i;

    game = (CeimGSGame *)calloc(1u, sizeof(*game));
    plain = (uint8_t *)malloc(CEIMGS_TITLE_PAGE_BYTES);
    packed = (uint8_t *)malloc(CEIMGS_TITLE_PAGE_BYTES * 2u);
    assert(game != NULL && plain != NULL && packed != NULL);

    for (i = 0u; i < CEIMGS_TITLE_PAGE_BYTES; ++i)
        plain[i] = (uint8_t)((i * 17u + (i >> 3u)) & 255u);

    assert(Rastan_LzwEncode(
        plain, CEIMGS_TITLE_PAGE_BYTES, packed,
        CEIMGS_TITLE_PAGE_BYTES * 2u, &packedSize) == RAST_LZW_OK);
    assert(CeimGS_GameStartTitle(game, packed, packedSize) ==
           CEIMGS_GAME_OK);
    assert(CeimGS_GameVisibleE1(game) == game->visibleE1);
    assert(memcmp(game->visibleE1 + 0x2000u, plain,
                  CEIMGS_TITLE_PAGE_BYTES) == 0);
    assert(game->frontend.inputDeviceOffset == RAST_FRONTEND_INPUT_KEYBOARD);
    assert(CeimGS_GameMenuKey(game, 0xCAu) == CEIMGS_GAME_OK); /* J */
    assert(game->frontend.inputDeviceOffset == RAST_FRONTEND_INPUT_JOYSTICK);
    assert(CeimGS_GameMenuKey(game, 0xCBu) == CEIMGS_GAME_OK); /* K */
    assert(game->frontend.inputDeviceOffset == RAST_FRONTEND_INPUT_KEYBOARD);
    assert(CeimGS_GameMenuKey(game, 0xB1u) ==
           CEIMGS_GAME_SESSION_NOT_CONNECTED); /* 1 */
    assert(game->frontend.playerMode == RAST_FRONTEND_ONE_PLAYER);
    assert(game->frontend.controlTarget == RAST_FRONTEND_KEYBOARD_HANDLER);
    assert(game->frontend.nextPc != RAST_FRONTEND_SESSION_PC);
    assert(CeimGS_GameMenuKey(game, 0xB2u) ==
           CEIMGS_GAME_SESSION_NOT_CONNECTED); /* 2 */
    assert(game->frontend.playerMode == RAST_FRONTEND_TWO_PLAYER);

    /* All-zero ART isolates the host glyphs and opaque panel interiors.
     * Scene pixels and SCBs/palettes outside the panel remain untouched. */
    {
        CeimGSResources *art=(CeimGSResources *)calloc(1u,sizeof(*art));
        uint8_t *page=(uint8_t *)calloc(65536u,1u);
        uint8_t *bgra=(uint8_t *)malloc(320u*200u*4u);
        assert(art!=NULL && page!=NULL && bgra!=NULL);
        game->resources=art;
        /* Synthetic source palette: distinct RGB values prove actual
         * checkpoint bytes, not a hardcoded gradient, are used. */
        {
            unsigned base=g_rastanCheckpoints[0].palettePtr;
            art->resident02[base]=0x23u;art->resident02[base+1u]=0x01u;
            art->resident02[base+30u]=0xEFu;art->resident02[base+31u]=0x0Du;
        }
        /* A transparent PAUSED pixel retains the scene colour; its
         * opaque neighbour uses the canonical palette, not the current SCB. */
        memset(page,0x55,65536u);memset(bgra,0xEE,320u*200u*4u);
        art->artE0[0x7D00u]=0x0Fu;
        art->artE0[0x7D20u]=0xF0u;
        assert(Rastan_PauseOverlay(page,65536u,art->artE0+0x7D00u,2430u));
        CeimGS_GameHostPanelBgra(game,page,bgra,CEIMGS_PANEL_PAUSE);
        assert(pixel(page,128u,90u)==5u && pixel(page,129u,90u)==15u);
        assert(bgra[(90u*320u+128u)*4u]==0xEEu);
        assert(bgra[(90u*320u+129u)*4u+2u]==221u);
        assert(bgra[(89u*320u+129u)*4u]==0xEEu);
        assert(bgra[(90u*320u+192u)*4u]==0xEEu);
        /* Compose each preference notice on the same paused page as the
         * Win32 presenter: separate rectangles, separate canonical colours. */
        for(unsigned notice=0u;notice<4u;++notice) {
            static const CeimGSHostPanel panels[]={CEIMGS_PANEL_CAMERA,
                CEIMGS_PANEL_AUTOFIRE,CEIMGS_PANEL_TICKER,CEIMGS_PANEL_SCALE};
            const unsigned noticeX=notice==3u?16u:72u;
            memset(page,0x55,65536u);memset(bgra,0xEE,320u*200u*4u);
            assert(Rastan_PauseOverlay(page,65536u,art->artE0+0x7D00u,2430u));
            switch(panels[notice]) {
            case CEIMGS_PANEL_CAMERA: assert(CeimGS_GameCameraOverlay(game,page,1));break;
            case CEIMGS_PANEL_AUTOFIRE: assert(CeimGS_GameAutoFireOverlay(game,page,1));break;
            case CEIMGS_PANEL_TICKER: assert(CeimGS_GameTickerOverlay(game,page,1));break;
            case CEIMGS_PANEL_SCALE: assert(CeimGS_GameScaleOverlay(game,page,2u));break;
            default: assert(0);
            }
            CeimGS_GameHostPanelBgra(game,page,bgra,CEIMGS_PANEL_PAUSE);
            CeimGS_GameHostPanelBgra(game,page,bgra,panels[notice]);
            assert(pixel(page,128u,90u)==5u && pixel(page,129u,90u)==15u);
            assert(bgra[(90u*320u+128u)*4u]==0xEEu);
            assert(bgra[(90u*320u+129u)*4u+2u]==221u);
            assert(bgra[(24u*320u+noticeX)*4u]==51u);
            assert(bgra[(24u*320u+noticeX-1u)*4u]==0xEEu);
        }
        memset(art->artE0+0x7D00u,0,20u*64u);
        memset(page,0,65536u);
        assert(!CeimGS_GameCanSkipEnding(game));
        assert(!CeimGS_GameSkipEnding(game));
        assert(CeimGS_GameQuitOverlay(game,page));
        assert(pixel(page,121u,81u)==15u); /* QUIT GAME? */
        assert(pixel(page,115u,97u)==15u); /* opening parenthesis */
        assert(pixel(page,120u,97u)==15u); /* Y */
        assert(pixel(page,184u,97u)==15u); /* N */
        assert(pixel(page,202u,97u)==15u); /* O */
        assert(pixel(page,112u,113u)==0u); /* no return row */

        memset(page,0x55,65536u);memset(bgra,0xEE,320u*200u*4u);
        assert(CeimGS_GameQuitChoicesOverlay(game,page));
        assert(pixel(page,117u,71u)==15u); /* Q of QUIT GAME ? */
        assert(pixel(page,135u,87u)==15u); /* ( */
        assert(pixel(page,140u,87u)==15u); /* T of (T)ITLE */
        assert(pixel(page,127u,103u)==15u); /* ( */
        assert(pixel(page,132u,103u)==15u); /* W of (W)INDOWS */
        assert(pixel(page,131u,119u)==15u); /* ( */
        assert(pixel(page,136u,119u)==15u); /* R of (R)ETURN */
        assert(pixel(page,160u,95u)==0u); /* blank between rows */
        assert(pixel(page,95u,87u)==5u && pixel(page,224u,103u)==5u);
        assert(pixel(page,96u,63u)==5u && pixel(page,96u,136u)==5u);
        CeimGS_GameHostPanelBgra(game,page,bgra,CEIMGS_PANEL_QUIT_CHOICES);
        assert(bgra[(87u*320u+140u)*4u+2u]==221u);
        assert(bgra[(87u*320u+95u)*4u]==0xEEu);

        for(int enhanced=0;enhanced<2;++enhanced) {
            /* Deliberately different packed scene and palette bytes. */
            memset(page,enhanced?0xAA:0x55,65536u);
            memset(bgra,enhanced?0x11:0xEE,320u*200u*4u);
            assert(CeimGS_GameSoundOverlay(game,page,enhanced,0u,7u,0u));
            assert(pixel(page,141u,55u)==15u); /* SOUND */
            assert(pixel(page,93u,87u)==15u); /* ORIGINAL */
            assert(pixel(page,84u,103u)==15u); /* ENHANCED */
            assert(pixel(page,56u,119u)==15u); /* selected marker */
            assert(pixel(page,139u,122u)==15u); /* filled square */
            assert(pixel(page,209u,122u)==0u); /* eighth square empty */
            assert(pixel(page,139u,138u)==0u); /* SFX zero */
            assert(pixel(page,136u,135u)==15u); /* empty square outline */
            assert(page[0x9D00u]==(enhanced?0xAAu:0x55u));
            assert(page[0x9E00u]==(enhanced?0xAAu:0x55u));
            assert(pixel(page,47u,119u)==(enhanced?10u:5u));
            CeimGS_GameHostPanelBgra(game,page,bgra,CEIMGS_PANEL_SOUND);
            assert(bgra[(55u*320u+141u)*4u]==255u);
            assert(bgra[(55u*320u+141u)*4u+1u]==238u);
            assert(bgra[(55u*320u+141u)*4u+2u]==221u);
            assert(bgra[(122u*320u+209u)*4u]==51u);
            assert(bgra[(122u*320u+209u)*4u+1u]==34u);
            assert(bgra[(122u*320u+209u)*4u+2u]==17u);
            assert(bgra[(119u*320u+47u)*4u]==(enhanced?0x11u:0xEEu));
        }
        for(int enhanced=0;enhanced<2;++enhanced) {
            memset(page,0x55,65536u);memset(bgra,0xEE,320u*200u*4u);
            assert(CeimGS_GamePresentationOverlay(game,page,enhanced,enhanced));
            for(unsigned row=0u;row<5u;++row) {
                unsigned ink=0u;
                for(unsigned y=63u+16u*row;y<70u+16u*row;++y)
                    for(unsigned x=56u;x<264u;++x)ink+=(unsigned)(pixel(page,x,y)==15u);
                assert(ink!=0u);
            }
            /* Both choices contain their FPS labels; the 4 and 6 glyphs
             * have different first rows, at the same centered X position. */
            assert(pixel(page,190u,95u)==0u && pixel(page,191u,95u)==15u); /* 4 */
            assert(pixel(page,190u,111u)==15u); /* 6 */
            assert(pixel(page,47u,56u)==5u && pixel(page,48u,55u)==5u);
            assert(pixel(page,48u,144u)==5u); /* new fifth row fits panel */
            CeimGS_GameHostPanelBgra(game,page,bgra,CEIMGS_PANEL_PRESENTATION);
            assert(bgra[(56u*320u+48u)*4u]==51u);
            assert(bgra[(56u*320u+47u)*4u]==0xEEu);
            assert(bgra[(144u*320u+48u)*4u]==0xEEu);
        }
        /* Each informational row renders inside the opaque PAUSED-style
         * panel, with no writes to the original page outside its bounds. */
        {
            static const struct {
                CeimGSHostPanel panel;
                unsigned left,top,width,height,rows;
                int (*render)(CeimGSGame *,uint8_t *);
            } info[]={
                {CEIMGS_PANEL_HELP,48u,8u,224u,184u,12u,CeimGS_GameHelpOverlay},
                {CEIMGS_PANEL_GAMEPLAY,48u,56u,224u,88u,5u,CeimGS_GameGameplayOverlay},
                {CEIMGS_PANEL_KEYBOARD,32u,16u,256u,168u,10u,CeimGS_GameKeyboardOverlay},
                {CEIMGS_PANEL_JOYSTICK,32u,24u,256u,152u,9u,joystick_default_overlay},
                {CEIMGS_PANEL_CHEATS,48u,40u,224u,120u,7u,CeimGS_GameCheatsOverlay}
            };
        for(unsigned panel=0u;panel<sizeof(info)/sizeof(info[0]);++panel) {
            const unsigned left=info[panel].left,top=info[panel].top;
            const unsigned width=info[panel].width,height=info[panel].height;
            const unsigned rows=info[panel].rows;
            const unsigned rowStep=info[panel].panel==CEIMGS_PANEL_HELP?14u:16u;
            memset(page,0x55,65536u);memset(bgra,0xEE,320u*200u*4u);
            assert(info[panel].render(game,page));
            for(unsigned row=0u;row<rows;++row) {
                unsigned ink=0u;
                for(unsigned y=top+7u+rowStep*row;y<top+14u+rowStep*row;++y)
                    for(unsigned x=left+8u;x<left+width-8u;++x)
                        ink+=(unsigned)(pixel(page,x,y)==15u);
                assert(ink!=0u);
            }
            assert(pixel(page,left-1u,top)==5u && pixel(page,left+width,top)==5u);
            assert(pixel(page,left,top-1u)==5u && pixel(page,left,top+height)==5u);
            assert(page[0x9D00u]==0x55u && page[0x9E00u]==0x55u);
            CeimGS_GameHostPanelBgra(game,page,bgra,info[panel].panel);
            assert(bgra[(top*320u+left)*4u]==51u);
            assert(bgra[(top*320u+left-1u)*4u]==0xEEu);
        }
        }
        /* Swapping changes the displayed mapping, not the surrounding page. */
        memset(page,0x55,65536u);
        assert(CeimGS_GameJoystickOverlay(game,page,1));
        assert(pixel(page,31u,24u)==5u && pixel(page,288u,175u)==5u);
        assert(page[0x9D00u]==0x55u && page[0x9E00u]==0x55u);
        for(int smooth=0;smooth<2;++smooth) {
            memset(page,0,65536u);
            assert(CeimGS_GameCameraOverlay(game,page,smooth));
            assert(pixel(page,smooth?109u:97u,31u)==15u);
            assert(pixel(page,71u,31u)==0u);
        }
        for(int on=0;on<2;++on) {
            for(unsigned ticker=0u;ticker<2u;++ticker) {
                unsigned ink=0u;
                CeimGSHostPanel panel=ticker?CEIMGS_PANEL_TICKER:CEIMGS_PANEL_AUTOFIRE;
                memset(page,0x55,65536u);memset(bgra,0xEE,320u*200u*4u);
                assert(ticker?CeimGS_GameTickerOverlay(game,page,on):CeimGS_GameAutoFireOverlay(game,page,on));
                for(unsigned y=31u;y<38u;++y)
                    for(unsigned x=80u;x<240u;++x)ink+=(unsigned)(pixel(page,x,y)==15u);
                assert(ink!=0u);
                assert(pixel(page,71u,31u)==5u && pixel(page,248u,31u)==5u);
                assert(pixel(page,72u,23u)==5u && pixel(page,72u,44u)==5u);
                assert(page[0x9D00u]==0x55u && page[0x9E00u]==0x55u);
                CeimGS_GameHostPanelBgra(game,page,bgra,panel);
                assert(bgra[(24u*320u+72u)*4u]==51u);
                assert(bgra[(24u*320u+71u)*4u]==0xEEu);
            }
        }
        for(unsigned scale=1u;scale<=12u;++scale) {
            unsigned ink=0u;
            memset(page,0x55,65536u);memset(bgra,0xEE,320u*200u*4u);
            assert(CeimGS_GameScaleOverlay(game,page,scale));
            for(unsigned y=31u;y<38u;++y)
                for(unsigned x=24u;x<296u;++x)ink+=(unsigned)(pixel(page,x,y)==15u);
            assert(ink!=0u && pixel(page,15u,31u)==5u && pixel(page,304u,31u)==5u);
            CeimGS_GameHostPanelBgra(game,page,bgra,CEIMGS_PANEL_SCALE);
            assert(bgra[(24u*320u+16u)*4u]==51u);
            assert(bgra[(24u*320u+15u)*4u]==0xEEu);
        }
        game->resources=NULL;
        free(bgra);free(page);free(art);
    }

    free(packed);
    free(plain);
    free(game);
    puts("PASS production CeimGS title/frontend owner and explicit session boundary");
    return 0;
}
