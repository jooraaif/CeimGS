/*
 CeimGS - Resource-backed production regression tests

 Exercise the integrated game using locally supplied original resources.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_pause.h"
#include "progression/rastan_scoreboard.h"
#include "rastan_initial_viewport.h"
#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "music.h"
#include "rastan_pause.h"
#include "rastan_player_locomotion.h"
#include "rastan_player_aux_terrain.h"
#include "rastan_player_retail_render.h"
#include "rastan_player_attack_geometry.h"
#include "rastan_player_defense.h"
#include "rastan_player_hit_pipeline.h"
#include "items/rastan_items.h"
#include "items/rastan_weapon_pickup_scheduler.h"
#include "enemies/rastan_resident_fish_runtime.h"
#include "enemies/rastan_fish_scheduler.h"
#include "hazards/rastan_rock_runtime.h"
#include "hazards/rastan_flame_ice_runtime.h"
#include "rastan_attract_control.h"
#include "hazards/rastan_fixed_activation_records.h"
#include "mechanics/rastan_terrain_primitives.h"
#include "mechanics/rastan_scheduled_collision.h"
#include "enemies/rastan_dcbb_movement_runtime.h"
#include "enemies/rastan_ground_warrior_scheduler.h"
#include "enemies/rastan_ground_warrior_collision.h"
#include "enemies/rastan_flying_pest_scheduler.h"
#include "enemies/rastan_pursuit_flyer_scheduler.h"
#include "enhanced/winged_man.h"
#include "rastan_session_supervisor.h"
#include "enemies/rastan_dcbb_scheduler.h"
#include "enemies/rastan_medusa_scheduler.h"
#include "bosses/rastan_graton_scheduler.h"
#include "bosses/rastan_slay_scheduler.h"
#include "bosses/rastan_symplegades_scheduler.h"
#include "bosses/rastan_dragon_scheduler.h"
#include "effects/rastan_cloud_scheduler.h"
#include "enemies/rastan_dcbskel_scheduler.h"
#include "enemies/rastan_dcbskel_skeleton_combat.h"
#include "enemies/rastan_many_armed_bug_scheduler.h"
#include "enemies/rastan_dcbskel_runtime.h"
#include "enemies/rastan_snake_scheduler.h"
#include "enemies/rastan_chimera_scheduler.h"
#include "enemies/rastan_resident_range.h"
#include "mechanics/rastan_stage_motion_runtime.h"
#include "rastan_win_keyboard_input.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); result=1;goto done; } } while(0)

typedef struct Reader { const char *root; const char *reject; unsigned calls; } Reader;
static int read_resource(const char *relative,uint8_t *out,size_t capacity,
                          size_t *size,void *user)
{
    Reader *reader=(Reader *)user;
    char path[4096]; FILE *file; long length;int ok;
    ++reader->calls;
    /* This suite starts from known native defaults; persistent-file import
     * has its own storage/relaunch coverage. Never read an operator table. */
    if(strcmp(relative,CEIMGS_HIGHSCORE_PATH)==0)return 0;
    if(reader->root==NULL || (reader->reject!=NULL && strcmp(reader->reject,relative)==0)) return 0;
    if(snprintf(path,sizeof(path),"%s/%s",reader->root,relative)<0) return 0;
    file=fopen(path,"rb");if(file==NULL)return 0;
    ok=fseek(file,0,SEEK_END)==0;
    length=ok?ftell(file):-1;
    ok=length>0 && (size_t)length<=capacity && fseek(file,0,SEEK_SET)==0;
    if(ok) { *size=fread(out,1,(size_t)length,file);ok=*size==(size_t)length; }
    fclose(file);return ok;
}

static unsigned live_dcb_count(void)
{
    unsigned slot,count=0u;
    for(slot=0u;slot<Rastan_DcbHighWaterCount();++slot)
        if((int16_t)Rastan_DcbRead((RastanDcbIndex)(slot*2u)).type>=0)++count;
    return count;
}

/* T.14b: actual Level 1A terrain-query seam. Use the same row-table
 * calculation and exact two local words captured at the native ledge.
 * Other FLG words in the clearance fixture are zero. */
typedef struct TerrainFirstWordFixture {
    uint32_t firstAddress,secondAddress;
    uint16_t firstWord,secondWord;
    unsigned reads,firstReads,secondReads;
} TerrainFirstWordFixture;
static uint16_t terrain_first_word_read(uint32_t address,void *user)
{
    TerrainFirstWordFixture *f=user;
    ++f->reads;
    if(address==f->firstAddress) { ++f->firstReads;return f->firstWord; }
    if(address==f->secondAddress) { ++f->secondReads;return f->secondWord; }
    if(address>=0xE1A000u && address<0xE1A400u)
        return (uint16_t)(((address-0xE1A000u)/64u)*512u);
    return 0u;
}

/* Isolate the original A2FA/A326 SEC/SBC20/BCC boundary. */
static RastanTerrain368CResult step_bound_surface(const RastanTerrainProbeSetup *s,int16_t x,int16_t y,void *u)
{ RastanTerrain368CResult r={0x8000u,true};(void)s;(void)x;(void)y;(void)u;return r; }
static uint16_t step_bound_clearance(const RastanTerrainProbeSetup *s,int16_t y,void *u)
{ (void)s;(void)y;++*(unsigned *)u;return 0u; }

/* D18 test-only collision input/observation; use the real pickup
 * scheduler, shared evaluator, snapshot and allocator. */
typedef struct PickupGateCapture {
    RastanCollisionInput input;
    RastanCollisionActions actions;
    uint16_t word,weapon,duration,reward,packed;
    unsigned queries,weaponCalls,durationCalls,scoreCalls,persistentCalls,packedCalls;
} PickupGateCapture;
static void pickup_gate_input(RastanDcbIndex d,const RastanDcbView *v,
    RastanCollisionInput *in,void *user)
{ PickupGateCapture *f=user;(void)d;(void)v;*in=f->input; }
static void pickup_gate_result(RastanDcbIndex d,RastanDcbView *v,uint16_t word,
    const RastanCollisionActions *actions,void *user)
{ PickupGateCapture *f=user;(void)d;(void)v;f->word=word;f->actions=*actions;++f->queries; }
static void pickup_gate_weapon(uint16_t w,void *user)
{ PickupGateCapture *f=user;f->weapon=w;++f->weaponCalls; }
static void pickup_gate_duration(uint16_t w,void *user)
{ PickupGateCapture *f=user;f->duration=w;++f->durationCalls; }
static void pickup_gate_score(uint16_t w,void *user)
{ PickupGateCapture *f=user;f->reward=w;++f->scoreCalls; }
static void pickup_gate_persistent(uint16_t i,uint16_t w,void *user)
{ PickupGateCapture *f=user;(void)i;(void)w;++f->persistentCalls; }
static void pickup_gate_packed(uint16_t w,void *user)
{ PickupGateCapture *f=user;f->packed=w;++f->packedCalls; }

/* T.03d: isolate terrain and collision inputs, not the live scheduler,
 * DCB store, or resident movement/attack routines under test. */
typedef struct WarriorMotionFixture {
    unsigned rngCalls, collisionCalls;
    int16_t collisionX[4],collisionY[4];
    unsigned rngAtCollision[4];
    int leap,kill,blocked;
} WarriorMotionFixture;

static RastanTerrain368CResult warrior_motion_surface(
    const RastanTerrainProbeSetup *s,int16_t x,int16_t y,void *user)
{
    WarriorMotionFixture *f=user;
    RastanTerrain368CResult r={0u,false};
    (void)s;(void)y;
    if(!f->leap || x!=0) { r.word=0x8000u;r.carrySet=true; }
    return r;
}
static uint16_t warrior_motion_clearance(
    const RastanTerrainProbeSetup *s,int16_t y,void *user)
{ (void)s;(void)y;return ((WarriorMotionFixture *)user)->blocked?0u:2u; }
static uint16_t warrior_motion_empty(uint32_t address,void *user)
{ (void)address;(void)user;return 0u; }
static uint16_t skeleton_jump_rng(void *user)
{ ++((WarriorMotionFixture *)user)->rngCalls;return 8u; }
static uint16_t warrior_motion_rng(void *user)
{ ++((WarriorMotionFixture *)user)->rngCalls;return 2u; }
static bool warrior_motion_collision(
    RastanDcbIndex d,const RastanDcbView *v,RastanCollisionInput *in,void *user)
{
    WarriorMotionFixture *f=user;
    unsigned i=f->collisionCalls++;
    (void)d;
    if(i<4u) {
        f->collisionX[i]=v->x;f->collisionY[i]=v->y;
        f->rngAtCollision[i]=f->rngCalls;
    }
    if(!f->kill)return false; /* observe live scheduler query pose */
    memset(in,0,sizeof(*in));in->rodBroadcastType=v->type;
    return true; /* real $3FC1 Rod accepted-hit path */
}

/* T.13f.3 test-only callback boundary: use live slot0, and model the
 * primary fatal action publication so the real second query must re-read. */
typedef struct PursuitCollisionCapture {
    unsigned prepares,queries,rngCalls;
    uint16_t results[2];
    bool fatalPrimary,movePrimary;
} PursuitCollisionCapture;
static uint16_t pursuit_test_rng(void *user)
{ ++((PursuitCollisionCapture *)user)->rngCalls;return 1u; }
static void pursuit_test_prepare(RastanDcbIndex d,const RastanDcbView *v,
    RastanCollisionInput *in,void *user)
{
    PursuitCollisionCapture *c=user;RastanDcbView p=Rastan_DcbRead(0u);
    (void)d;(void)v;++c->prepares;
    in->playerAction1=p.action1;in->playerX=(uint16_t)p.x;in->playerY=(uint16_t)p.y;
    in->meleeRect=(RastanRect16){0x8000u,0x8000u,0u,0u};
}
static void pursuit_test_consume(RastanDcbIndex d,RastanDcbView *v,
    RastanPursuitCollisionPhase phase,uint16_t result,
    const RastanCollisionActions *actions,void *user)
{
    PursuitCollisionCapture *c=user;(void)d;(void)v;
    if(c->queries<2u)c->results[c->queries]=result;
    ++c->queries;
    if(phase==RAST_PURSUIT_COLLISION_PRIMARY && c->fatalPrimary &&
       actions->requestChannel0EDamage) {
        RastanDcbView p=Rastan_DcbRead(0u);p.action1=0x18u;p.life=0u;
        Rastan_DcbWrite(0u,&p);
    }
    if(phase==RAST_PURSUIT_COLLISION_PRIMARY && c->movePrimary) {
        /* Boundary fixture changes the live pose between two queries.
         * Not a claim that the ordinary incoming damage service moves X. */
        RastanDcbView p=Rastan_DcbRead(0u);p.x=500;Rastan_DcbWrite(0u,&p);
    }
}
/* T.13g.3: observe the native score-source pose and death/render tail. */
typedef struct DestructionAudit {
    unsigned queries,scores,destroys,draws;
    unsigned killQuery;
    RastanDcbView scoreView,deathView,renderView;
    uint16_t scoreUnits,attackSelector;
} DestructionAudit;
static void destruction_prepare(RastanDcbIndex d,const RastanDcbView *v,
    RastanCollisionInput *in,void *user)
{
    DestructionAudit *a=user;(void)d;
    in->playerAction1=0u;in->playerX=500u;in->playerY=100u;
    in->meleeRect=(RastanRect16){0x8000u,0x8000u,0u,0u};
    if(++a->queries==a->killQuery)in->rodBroadcastType=v->type;
}
static void destruction_score(RastanDcbIndex d,uint16_t units,void *user)
{
    DestructionAudit *a=user;++a->scores;a->scoreUnits=units;a->scoreView=Rastan_DcbRead(d);
}
static void destruction_convert(RastanDcbIndex d,const RastanDcbView *v,void *user)
{
    DestructionAudit *a=user;RastanDcbView e=*v;
    ++a->destroys;a->deathView=Rastan_DcbRead(d);
    e.type=6u;e.priority=0u;e.step1=0u;Rastan_DcbWrite(d,&e);
}
static void destruction_snake(RastanDcbIndex d,uint16_t units,void *user)
{
    DestructionAudit *a=user;(void)units;
    ++a->destroys;a->deathView=Rastan_DcbRead(d);
}
static uint16_t destruction_rng(void *user){(void)user;return 1u;}
static void destruction_render(RastanDcbIndex d,RastanPursuitFlyerKind kind,
    const RastanPursuitFlyerRenderWork *work,uint16_t flight,uint16_t attack,
    const RastanDcbView *v,void *user)
{
    DestructionAudit *a=user;(void)kind;(void)work;(void)flight;(void)v;
    ++a->draws;a->attackSelector=attack;a->renderView=Rastan_DcbRead(d);
}
/* T.13f.6 capture only the external renderer/RNG/collision boundaries.
 * Gameplay still runs the same scheduled controller and collision evaluator. */
typedef struct MedusaCapture {
    unsigned rngCalls,draws,collisionCalls;
    uint16_t primary,selector,result;
    int16_t x,y;
    bool damage;
} MedusaCapture;
static uint16_t medusa_test_rng(void *user)
{ ++((MedusaCapture *)user)->rngCalls;return 0u; }
static void medusa_test_composite(RastanDcbIndex d,RastanShapeId primary,
    uint16_t selector,uint16_t face,int16_t x,int16_t y,void *user)
{
    MedusaCapture *m=user;(void)d;(void)face;
    ++m->draws;m->primary=primary;m->selector=selector;m->x=x;m->y=y;
}
static void medusa_test_shape(RastanDcbIndex d,RastanShapeId shape,
    int16_t x,int16_t y,void *user)
{
    MedusaCapture *m=user;(void)d;
    ++m->draws;m->primary=shape;m->x=x;m->y=y;
}
static bool medusa_test_gas_input(RastanDcbIndex d,const RastanDcbView *v,
    RastanCollisionInput *in,void *user)
{
    RastanDcbView p=Rastan_DcbRead(0u);(void)d;(void)v;(void)user;
    in->playerAction1=p.action1;in->playerX=(uint16_t)p.x;in->playerY=(uint16_t)p.y;
    in->meleeRect=(RastanRect16){0x8000u,0x8000u,0u,0u};
    return true;
}
static void medusa_test_consume(RastanDcbIndex d,const RastanDcbView *v,
    uint16_t result,const RastanCollisionActions *actions,void *user)
{
    MedusaCapture *m=user;(void)d;(void)v;++m->collisionCalls;
    m->result=result;m->damage=actions->requestChannel0EDamage && actions->channel0EDamage==12u;
}
typedef struct BodyCapture { unsigned count;uint16_t shape[4];int16_t x[4],y[4]; } BodyCapture;
static void capture_body(RastanDcbIndex d,RastanShapeId shape,int16_t x,int16_t y,uint16_t face,void *user)
{
    BodyCapture *c=user;(void)d;(void)face;
    if(c->count<4u) { c->shape[c->count]=shape;c->x[c->count]=x;c->y[c->count]=y; }
    ++c->count;
}

static void capture_snake(RastanShapeId shape,int16_t x,int16_t y,void *user)
{ capture_body(0u,shape,x,y,0u,user); }

/* Test-only external boundaries isolate $F0DD's retry loop. No production
 * RNG/collision/draw owner is replaced by these callbacks in the application. */
typedef struct SlayRetryFixture { unsigned calls; } SlayRetryFixture;
static uint16_t slay_retry_rng(void *user)
{ SlayRetryFixture *f=user;return f->calls++<32u?0x8000u:0u; }
static bool slay_retry_ground(RastanDcbIndex d,const RastanDcbView *v,int16_t *raw,void *user)
{ (void)d;(void)v;(void)user;*raw=26;return false; }
static uint16_t slay_retry_collision(RastanDcbIndex d,RastanSlayCollisionKind kind,
    RastanDcbView *v,int16_t x,int16_t y,uint16_t step,void *user)
{ (void)d;(void)kind;(void)v;(void)x;(void)y;(void)step;(void)user;return 0u; }
static bool slay_retry_draw(RastanDcbIndex d,uint16_t queue,uint16_t shape,int16_t x,int16_t y,
    uint16_t face,RastanSlayCollisionKind part,void *user)
{ (void)d;(void)queue;(void)shape;(void)x;(void)y;(void)face;(void)part;(void)user;return true; }

/* T.13f.7a: observe actual boss scheduler boundaries with deterministic
 * input, without installing alternate gameplay routines. */
typedef struct BossAuditCapture {
    unsigned rngCalls,drawCalls;
    uint16_t rngWords[2],lastQueue;
} BossAuditCapture;
static uint16_t boss_audit_rng(void *user)
{
    BossAuditCapture *c=user;unsigned i=c->rngCalls++;
    return c->rngWords[i<2u?i:1u];
}
static bool boss_audit_draw(RastanDcbIndex d,uint16_t q,uint16_t shape,
    int16_t x,int16_t y,uint16_t face,RastanSlayCollisionKind part,void *user)
{
    BossAuditCapture *c=user;(void)d;(void)shape;(void)x;(void)y;(void)face;(void)part;
    ++c->drawCalls;c->lastQueue=q;return true;
}
static void boss_audit_consume(RastanDcbIndex d,const RastanDcbView *v,
    uint16_t w,const RastanCollisionActions *a,void *user)
{ (void)d;(void)v;(void)w;(void)a;(void)user; }

/* T.13g.4c: observe live score/hurt state and draw allocation ordering. */
typedef struct CombatPublicationCapture {
    RastanDcbIndex actor,notice;
    RastanDcbView atScore,atWave;
    RastanScoreState *score;
    RastanDrawQueues *queues;
    unsigned scoreCalls,waveCalls,rngCalls,scoreCallsAtWave;
    uint16_t reward,rawWave,queueBytesAtWave,queueIndex;
    bool extraLife;
} CombatPublicationCapture;
static bool publication_hit_input(RastanDcbIndex d,const RastanDcbView *v,
    RastanCollisionInput *in,void *user)
{
    (void)d;(void)user;
    in->playerAction1=0u;in->playerX=500u;in->playerY=500u;
    in->meleeRect=(RastanRect16){(uint16_t)(v->x-16),(uint16_t)(v->x+16),
        (uint16_t)(v->y-16),(uint16_t)(v->y+16)};
    in->meleeDamage=1u;
    return true;
}
static void publication_score(bool extra,void *user)
{
    CombatPublicationCapture *f=user;
    ++f->scoreCalls;f->atScore=Rastan_DcbRead(f->actor);f->extraLife=extra;
    if(extra)f->notice=Rastan_DcbAlloc(0x82u,f->atScore.x,f->atScore.y);
}
static bool publication_wave(RastanDcbIndex d,uint16_t a,uint16_t x,uint16_t y,void *user)
{
    CombatPublicationCapture *f=user;(void)x;(void)y;
    ++f->waveCalls;f->rawWave=a;f->atWave=Rastan_DcbRead(d);
    f->scoreCallsAtWave=f->scoreCalls;
    f->queueBytesAtWave=f->queues->countBytes[f->queueIndex];
    return true;
}
static void publication_hurt(RastanDcbIndex d,void *user)
{
    CombatPublicationCapture *f=user;
    ++f->waveCalls;f->atWave=Rastan_DcbRead(d);
}
static uint16_t publication_rng(void *user)
{ CombatPublicationCapture *f=user;++f->rngCalls;return 1u; }
static void publication_pest_score(RastanDcbIndex d,uint16_t reward,void *user)
{
    CombatPublicationCapture *f=user;
    ++f->scoreCalls;f->atScore=Rastan_DcbRead(d);f->reward=reward;
}

/* T.13g.4d: Dragon private-state ownership at actual scheduler callbacks. */
typedef struct DragonTransactionCapture {
    RastanDragonPrivate *dragon;
    RastanDcbIndex actor,notice;
    RastanDcbView atScore;
    RastanDragonPrivate atRender,atScorePrivate;
    unsigned order,draws,primary,selector,scoreCalls,hurtCalls,rngCalls;
    unsigned drawOrder,primaryOrder,selectorOrder,scoreOrder,hurtOrder;
    uint16_t primaryWord,selectorWord,healthAtHurt,reward;
} DragonTransactionCapture;
static uint16_t dragon_transaction_rng(void *user)
{ DragonTransactionCapture *f=user;++f->rngCalls;return 0xFFFFu; }
static bool dragon_transaction_render(RastanDcbIndex d,uint16_t q,
    const RastanDragonPrivate *v,void *user)
{
    DragonTransactionCapture *f=user;(void)d;(void)q;
    ++f->draws;f->drawOrder=++f->order;f->atRender=*v;return true;
}
static uint16_t dragon_transaction_collision(RastanDcbIndex d,
    RastanDragonCollisionKind kind,const RastanDragonPrivate *v,void *user)
{
    DragonTransactionCapture *f=user;(void)d;(void)v;
    if(kind==RAST_DRAGON_COLLISION_PRIMARY){
        ++f->primary;f->primaryOrder=++f->order;return f->primaryWord;
    }
    ++f->selector;f->selectorOrder=++f->order;return f->selectorWord;
}
static void dragon_transaction_score(uint16_t reward,void *user)
{
    DragonTransactionCapture *f=user;
    ++f->scoreCalls;f->scoreOrder=++f->order;f->reward=reward;
    f->atScore=Rastan_DcbRead(f->actor);f->atScorePrivate=*f->dragon;
    /* Test-only observation of the resident $34E1 allocation boundary. */
    f->notice=Rastan_DcbAlloc(0x82u,f->atScore.x,f->atScore.y);
}
static void dragon_transaction_hurt(RastanDcbIndex d,void *user)
{
    DragonTransactionCapture *f=user;(void)d;
    ++f->hurtCalls;f->hurtOrder=++f->order;f->healthAtHurt=f->dragon->health;
}

/* T.13f.7b observe scheduled projectile and boss draw boundaries. */
static RastanSymRoamGroundResult sym_audit_roam(
    RastanDcbIndex d,const RastanDcbView *b,void *user)
{ (void)d;(void)b;(void)user;return RAST_SYM_ROAM_ADVANCE; }
static uint16_t sym_audit_collision(RastanDcbIndex d,RastanSymCollisionKind kind,
    uint16_t i,RastanDcbView *b,const RastanSymRawWork *w,void *user)
{ (void)d;(void)i;(void)b;(void)w;(void)user;return kind==RAST_SYM_COLLISION_BOLT?0x4000u:0u; }
static bool sym_audit_draw(RastanDcbIndex d,uint16_t q,uint16_t shape,
    int16_t x,int16_t y,void *user)
{
    BossAuditCapture *cap=user;(void)d;(void)shape;(void)x;(void)y;
    ++cap->drawCalls;cap->lastQueue=q;return true;
}
static bool dragon_audit_draw(RastanDcbIndex d,uint16_t q,
    const RastanDragonPrivate *v,void *user)
{
    BossAuditCapture *cap=user;(void)d;(void)v;
    ++cap->drawCalls;cap->lastQueue=q;return true;
}
static uint16_t dragon_audit_collision(RastanDcbIndex d,RastanDragonCollisionKind kind,
    const RastanDragonPrivate *v,void *user)
{ (void)d;(void)kind;(void)v;(void)user;return 0u; }

/* T.13g.2: real shared evaluator/allocator, controlled incoming callback
 * to expose allocation/reuse and live-read boundaries. */
typedef struct OrderedCollisionCapture {
    RastanDcbIndex target,retired,secondaryDcb,sparkDcb;
    unsigned contactCalls,secondaryCalls,sparkCalls;
    uint16_t targetTimerAtSpark,markedLaneAtSpark,playerActionAtSpark;
    bool releaseTargetTimer;
} OrderedCollisionCapture;
static void ordered_contact(uint16_t damage,void *user)
{
    OrderedCollisionCapture *c=user;
    RastanDcbView p=Rastan_DcbRead(0u);
    ++c->contactCalls;p.life=Rastan_ApplyPlayerDamage(p.life,damage);
    if(p.life==0u){p.action1=0x18u;p.step1=0u;}
    Rastan_DcbWrite(0u,&p);
}
static void ordered_secondary(uint16_t damage,uint16_t x,uint16_t y,void *user)
{
    OrderedCollisionCapture *c=user;
    ++c->secondaryCalls;
    ordered_contact(damage,user);--c->contactCalls;
    c->secondaryDcb=Rastan_DcbAlloc(0x04u,(int16_t)x,(int16_t)y);
    if(c->releaseTargetTimer) {
        RastanDcbView target=Rastan_DcbRead(c->target);
        target.timer=0xFFFFu;Rastan_DcbWrite(c->target,&target);
    }
}
static void ordered_spark(uint16_t x,uint16_t y,void *user)
{
    OrderedCollisionCapture *c=user;
    ++c->sparkCalls;
    c->targetTimerAtSpark=Rastan_DcbRead(c->target).timer;
    c->markedLaneAtSpark=Rastan_DcbRead(c->retired).xtra4;
    c->playerActionAtSpark=Rastan_DcbRead(0u).action1;
    c->sparkDcb=Rastan_DcbAlloc(0x08u,(int16_t)x,(int16_t)y);
}

static void capture_frame(const CeimGSGame *game,const char *name)
{
    const char *dir=getenv("RASTAN_CAPTURE_DIR");char path[4096];FILE *f;
    if(dir==NULL)return;
    if(snprintf(path,sizeof(path),"%s/%s.e1",dir,name)<0)return;
    f=fopen(path,"wb");if(f!=NULL) { (void)fwrite(game->visibleE1,1,65536u,f);fclose(f); }
}

/* Controlled death setup for the real single-player death/continue route. */
static int scoring_death(CeimGSGame *g)
{
    RastanDcbView v=Rastan_DcbRead(0u);
    g->play->player.life=0u;g->play->player.action1=0x18u;g->play->player.step1=0u;
    v.life=0u;v.action1=0x18u;v.step1=0u;Rastan_DcbWrite(0u,&v);
    for(unsigned i=0u;i<300u && !g->play->continueState.active &&
        !g->play->respawnWait && !g->sessionEnded;++i)
        if(CeimGS_GameFrame(g,0u)!=CEIMGS_GAME_OK)return 0;
    return g->play->continueState.active || g->play->respawnWait || g->sessionEnded;
}
/* Test-only entrance injection; every subsequent update is GameFrame. */
static int enter_fortress_fixture(CeimGSGame *game,const RastanRngReadTimeHex *clock)
{
    if(CeimGS_GamePrepareSession(game,clock)!=CEIMGS_GAME_OK)return 0;
    game->play->player.posX=0x0FE8u;
    game->resources->resident02[0x9D2Bu]=0x48u;game->resources->resident02[0x9D2Cu]=0x71u;
    return CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK;
}

typedef struct CameraReference { CeimGSPlay *play;uint8_t bytes[65536]; } CameraReference;
static uint16_t reference_read(uint32_t a,void *user)
{ CameraReference *r=user;return r->play->camera.updateHReadWord(a,r->play); }
static bool reference_write(uint16_t a,uint16_t v,void *user)
{
    uint8_t *b=((CameraReference *)user)->bytes;unsigned off=a&65535u;b[off]=(uint8_t)v;b[(off+1u)&65535u]=(uint8_t)(v>>8u);return true;
}
static unsigned compare_camera_background(CeimGSGame *g)
{
    CameraReference *reference=calloc(1u,sizeof(*reference));RastanUpdateHRequest request;
    RastanUpdateHResult result;unsigned mismatch=0u;
    if(reference==NULL)return 65535u;
    reference->play=g->play;
    {
        RastanInitialViewportCall call=Rastan_BuildRespawnViewportCall(g->session->newGame.phaseIndex,g->play->camera.virtualX,g->play->camera.virtualY);
        request.stackAddress=call.stackAddress;request.worldX=call.x;request.worldY=call.y;
    }
    request.lineCount=160u;request.mapWidthBytes=g->resources->stage.widthBytes;
    /* Reader uses the actual production map/tile bindings; writer is isolated. */
    if(!Rastan_UpdateHExecute(&request,reference_read,reference_write,reference,&result)) { free(reference);return 65535u; }
    for(unsigned y=24u;y<184u;++y)for(unsigned x=16u;x<144u;++x)
        if(reference->bytes[0x2000u+y*160u+x]!=g->play->screen[0x2000u+y*160u+x])++mismatch;
    free(reference);return mismatch;
}

typedef struct DemoRngFixture { uint16_t word[2];unsigned calls; } DemoRngFixture;
static uint16_t demo_rng_fixture(void *user)
{ DemoRngFixture *r=user;return r->word[(r->calls++)&1u]; }

static int presentation_matches(CeimGSGame *game)
{
    const CeimGSScene *scene=&game->play->scene;
    uint8_t owned[RAST_DRAW_QUEUE_COUNT][RAST_DRAW_QUEUE_CAPACITY]={{0}};
    for(unsigned i=0u;i<scene->actorCount;++i) {
        const CeimGSActorPresentationSample *s=&scene->actors[i];
        if(s->queue>=RAST_DRAW_QUEUE_COUNT || s->first>=s->end ||
           s->end>scene->queues.countBytes[s->queue]/2u)return 0;
        for(unsigned j=s->first;j<s->end;++j) {
            if(owned[s->queue][j])return 0;
            owned[s->queue][j]=1u;
        }
    }
    uint8_t *page=malloc(65536u);int ok=page!=NULL;
    if(ok)ok=CeimGS_PlayPresent(game->play,1000u,page);
    if(ok)for(unsigned y=24u;y<184u;++y)
        if(memcmp(page+0x2000u+y*160u+16u,game->visibleE1+0x2000u+y*160u+16u,128u)!=0) {
            fprintf(stderr,"present mismatch y%u player%04x,%04x camera%04x,%04x phase%u ropes%u offset%04x bg%u\n",y,game->play->player.posX,game->play->player.posY,game->play->camera.virtualX,game->play->camera.virtualY,game->session->newGame.phaseIndex,game->play->scene.ropeCount,game->play->scene.scrollOffset,compare_camera_background(game));
            ok=0;break; }
    free(page);return ok;
}

/* Retail $9AB4 snapshots the probe rectangle at handler entry. A narrow
 * shelf still blocks the horizontal probe after visible Y changes. */
static uint16_t jump_clearance_fixture(uint32_t a,void *user)
{
    (void)user;
    if(a>=0xE1A000u && a<0xE1A400u)return (uint16_t)(((a-0xE1A000u)/2u)*64u);
    if(a>=0x063000u && a<0x06B000u)return (a-0x063000u)/64u>=150u?0x8000u:0u;
    return 0u;
}

static uint16_t landing_origin_fixture(uint32_t a,void *user)
{
    (void)user;
    if(a>=0xE1A000u && a<0xE1A400u)return (uint16_t)(((a-0xE1A000u)/2u)*64u);
    if(a>=0x063000u && a<0x06B000u)return (a-0x063000u)/64u>=156u?0x8000u:0u;
    return 0u;
}

typedef struct DamageWaveCapture {
    CeimGSSession *session;
    unsigned calls;
    uint16_t usesAtWave,timerAtWave;
    unsigned deaths;
    uint16_t deathLife,deathAction,deathStep,deathTimer;
} DamageWaveCapture;
static void capture_damage_wave(uint16_t a,uint16_t x,uint16_t y,void *user)
{
    DamageWaveCapture *c=user;
    if(a!=0x481Bu || x!=0xFFFFu || y!=0x7F04u)return;
    ++c->calls;c->timerAtWave=Rastan_DcbRead(0u).timer;
    c->usesAtWave=(uint16_t)(CeimGS_SessionRead8(0x0245E3u,c->session) |
        ((uint16_t)CeimGS_SessionRead8(0x0245E4u,c->session)<<8u));
}
static void capture_damage_sampled(uint16_t a,uint16_t x,uint16_t y,void *user)
{
    DamageWaveCapture *c=user;
    if(a==0x1000u && x==0xFFFFu && y==0xFF00u) {
        const RastanDcbView p=Rastan_DcbRead(0u);
        ++c->deaths;c->deathLife=p.life;c->deathAction=p.action1;
        c->deathStep=p.step1;c->deathTimer=p.timer;
    }
}
typedef struct JumpSoundCapture { unsigned starts; } JumpSoundCapture;
static void count_jump_sound(uint16_t a,uint16_t x,uint16_t y,void *user)
{ (void)x;(void)y;if(a==0x5024u)++((JumpSoundCapture *)user)->starts; }
static uint16_t raft_hop_fixture(uint32_t a,void *user)
{
    (void)user;
    if(a>=0x063000u && a<0x067000u)return 0x1400u;
    return 0u;
}

int main(int argc,char **argv)
{
    CeimGSGame *game=(CeimGSGame *)calloc(1u,sizeof(*game));
    CeimGSResourceError error;
    Reader reader={NULL,NULL,0u};
    int result=0;
    CHECK(game!=NULL);
    /* T.14b E01: $36C3 is reached even when bit $2000 is clear.
     * Test original A/C return and ordered read short-circuit. */
    {
        static const struct {
            uint16_t first,second,anchor,word;
            unsigned carry,reads,firstReads,secondReads;
        } cases[]={
            {0x8001u,0x0000u,0x041Eu,0x8001u,1u,2u,1u,0u},
            {0x8001u,0x0100u,0x041Eu,0x8001u,1u,2u,1u,0u},
            {0x8000u,0x8002u,0x041Eu,0x8000u,1u,2u,1u,0u},
            {0x0100u,0x8002u,0x041Eu,0x8102u,1u,3u,1u,1u},
            {0x0100u,0x0000u,0x041Eu,0x0100u,0u,3u,1u,1u},
            {0x2001u,0x0000u,0x041Eu,0xA001u,1u,2u,1u,0u},
            {0x2001u,0x0000u,0x0412u,0x2001u,0u,3u,2u,0u},
            {0x2001u,0x0000u,0x0415u,0xA001u,1u,3u,2u,0u}
        };
        for(unsigned i=0u;i<sizeof(cases)/sizeof(cases[0]);++i) {
            TerrainFirstWordFixture f={0x064282u,0x064284u,
                cases[i].first,cases[i].second,0u,0u,0u};
            RastanTerrainMemory mem={terrain_first_word_read,&f};
            RastanTerrainProbeSetup setup={(int16_t)cases[i].anchor,0x010B,-15,20,-2,3};
            RastanTerrain368CResult r=Rastan_TerrainPrimitive368C(&setup,0,0,&mem);
            CHECK(r.word==cases[i].word && !!r.carrySet==cases[i].carry);
            CHECK(f.reads==cases[i].reads && f.firstReads==cases[i].firstReads &&
                  f.secondReads==cases[i].secondReads);
        }
    }
    /* Operator trace rows 1948/1987: the actual controller used to
     * leap/fall at these poses. Native first-word return -> class1.
     * Exercise both ground and direct landing owners, not a mock classifier. */
    for(unsigned site=0u;site<2u;++site)for(unsigned landing=0u;landing<2u;++landing) {
        int16_t x=site?0x0416:0x03C8;
        TerrainFirstWordFixture f={site?0x064282u:0x064278u,
            site?0x064284u:0x06427Au,0x8001u,site?0u:0x0100u,0u,0u,0u};
        RastanTerrainPrimitiveOpsContext terrain={{terrain_first_word_read,&f}};
        RastanTerrainProbeOps ops=Rastan_TerrainPrimitiveProbeOps(&terrain);
        RastanGroundWarriorSchedulerContext c={0};
        Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
        RastanDcbIndex actor=Rastan_DcbAlloc(2u,x,0x010B);
        CHECK(actor!=RASTAN_DCB_INVALID_INDEX);
        RastanDcbView v=Rastan_DcbRead(actor);
        v.action1=landing?0x000Au:2u;v.xtra1=2u;v.face=0x8000u;v.step1=0u;
        Rastan_DcbWrite(actor,&v);
        c.terrainOps=&ops;c.terrainMemory=&terrain.memory;c.playerX=(int16_t)(x+100);
        c.playerY=0x010B;
        CHECK(Rastan_GroundWarriorScheduledStep(actor,&c)==RAST_GW_STEP_UPDATED);
        v=Rastan_DcbRead(actor);
        CHECK(v.x==x+2 && v.y==0x010B && v.action1==2u && v.step1==1u &&
              v.action2==0u && c.lowerBodyShape==0x0105u);
        CHECK(f.secondReads==0u && f.firstReads==(landing?2u:1u));
        Rastan_DcbRuntimeReset();
    }
    /* T.03d: close player must not interrupt either resident locomotion
     * machine. Verify the actual production owner and real movement kernel. */
    for(unsigned typeIndex=0u;typeIndex<2u;++typeIndex) {
        const uint16_t type=typeIndex?0x1Eu:0x02u;
        static const int16_t dx[6]={4,4,2,0,0,2};
        static const int16_t dy[6]={-4,1,1,6,-6,-4};
        WarriorMotionFixture f={0};
        RastanTerrainProbeOps ops={warrior_motion_surface,
            warrior_motion_clearance,warrior_motion_clearance,&f};
        RastanTerrainMemory mem={warrior_motion_empty,NULL};
        RastanGroundWarriorSchedulerContext c={0};
        RastanDcbIndex d;
        RastanDcbView v;
        c.terrainOps=&ops;c.terrainMemory=&mem;
        c.playerX=112;c.playerY=200;c.rng=warrior_motion_rng;c.rngUser=&f;
        c.prepareCollisionInput=warrior_motion_collision;c.collisionInputUser=&f;
        Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
        d=Rastan_DcbAlloc(type,100,200);
        CHECK(d!=RASTAN_DCB_INVALID_INDEX);
        for(unsigned state=4u;state<=14u;state+=2u) {
            v=Rastan_DcbRead(d);v.x=100;v.y=200;v.xtra1=2u;
            v.action1=(uint16_t)state;v.action2=0u;v.step1=0u;v.step2=2u;
            Rastan_DcbWrite(d,&v);f.rngCalls=0u;f.collisionCalls=0u;
            CHECK(Rastan_GroundWarriorScheduledStep(d,&c)==RAST_GW_STEP_UPDATED);
            v=Rastan_DcbRead(d);
            CHECK(v.action1==state && v.action2==0u && v.step2==2u);
            CHECK(v.x==100+dx[(state-4u)/2u] && v.y==200+dy[(state-4u)/2u]);
            CHECK(f.rngCalls==0u && f.collisionCalls==1u);
            /* Green step/settle checks the new pose; other green and all
             * sword active movement checks occur before movement. */
            CHECK(f.collisionX[0]==(!typeIndex && state>=12u?v.x:100));
            CHECK(f.collisionY[0]==(!typeIndex && state>=12u?v.y:200));
        }
        /* A ground handler may immediately jump to rise; no attack/RNG. */
        f.leap=1;f.rngCalls=0u;f.collisionCalls=0u;
        v.x=100;v.y=200;v.action1=2u;v.action2=0u;v.step1=0u;v.step2=0u;
        Rastan_DcbWrite(d,&v);
        CHECK(Rastan_GroundWarriorScheduledStep(d,&c)==RAST_GW_STEP_UPDATED);
        v=Rastan_DcbRead(d);
        CHECK(v.action1==4u && v.action2==0u && v.y==196 && f.rngCalls==0u);
        /* Completed descent reaches the ground attack tail in the same call. */
        f.leap=0;f.rngCalls=0u;f.collisionCalls=0u;
        v.x=100;v.y=200;v.action1=6u;v.action2=0u;v.step1=4u;v.step2=0u;
        Rastan_DcbWrite(d,&v);
        CHECK(Rastan_GroundWarriorScheduledStep(d,&c)==RAST_GW_STEP_UPDATED);
        v=Rastan_DcbRead(d);
        CHECK(v.action1==0u && v.action2==(typeIndex?2u:1u) && v.step2==1u);
        CHECK(v.x==102 && v.y==200 && f.rngCalls==(typeIndex?2u:1u));
        CHECK(f.collisionCalls==2u && f.collisionX[0]==102 && f.collisionX[1]==102);
        CHECK(f.rngAtCollision[0]==0u && f.rngAtCollision[1]==(typeIndex?2u:1u));
        /* Continue the real attack and verify its terminal ground return. */
        f.rngCalls=0u;
        for(unsigned i=1u;i<9u;++i) {
            f.collisionCalls=0u;
            CHECK(Rastan_GroundWarriorScheduledStep(d,&c)==RAST_GW_STEP_UPDATED);
            v=Rastan_DcbRead(d);CHECK(v.step2==i+1u && v.action1==0u);
            CHECK(f.collisionCalls==1u);
        }
        f.collisionCalls=0u;
        CHECK(Rastan_GroundWarriorScheduledStep(d,&c)==RAST_GW_STEP_UPDATED);
        v=Rastan_DcbRead(d);
        CHECK(v.action1==2u && v.action2==0u && v.step2==0u && f.rngCalls==0u);
        CHECK(f.collisionCalls==0u && c.lowerBodyShape==(typeIndex?0x0205u:0x0105u));
        /* Exactly 26 apart after ground advance: ordinary direction RNG
         * still occurs; sword attack-selection RNG must not occur. */
        f.rngCalls=0u;c.playerX=128;
        v.x=100;v.y=200;v.action1=2u;v.action2=0u;v.step1=0u;v.step2=0u;
        Rastan_DcbWrite(d,&v);
        CHECK(Rastan_GroundWarriorScheduledStep(d,&c)==RAST_GW_STEP_UPDATED);
        v=Rastan_DcbRead(d);
        CHECK(v.x==102 && v.action1==2u && v.action2==0u && f.rngCalls==1u);

        /* Fatal body collision aborts original motion/attack/RNG tail. */
        c.playerX=112;f.kill=1;f.rngCalls=0u;f.collisionCalls=0u;
        v.x=100;v.y=200;v.action1=4u;v.action2=0u;v.step1=0u;v.step2=0u;
        Rastan_DcbWrite(d,&v);
        CHECK(Rastan_GroundWarriorScheduledStep(d,&c)==RAST_GW_STEP_KILLED);
        v=Rastan_DcbRead(d);
        CHECK(v.x==100 && v.y==200 && v.step1==0u && f.collisionCalls==1u && f.rngCalls==0u);
        v.action1=2u;Rastan_DcbWrite(d,&v);f.collisionCalls=0u;
        CHECK(Rastan_GroundWarriorScheduledStep(d,&c)==RAST_GW_STEP_KILLED);
        v=Rastan_DcbRead(d);
        CHECK(v.x==102 && v.action2==0u && f.rngCalls==0u && f.collisionCalls==1u);
        f.kill=0;f.blocked=1;f.rngCalls=0u;f.collisionCalls=0u;
        c.playerX=200;v.x=100;v.y=200;v.xtra1=2u;v.action1=2u;
        Rastan_DcbWrite(d,&v);
        CHECK(Rastan_GroundWarriorScheduledStep(d,&c)==RAST_GW_STEP_UPDATED);
        v=Rastan_DcbRead(d);
        CHECK(v.x==100 && v.xtra1==0xFFFEu && f.rngCalls==1u);
        CHECK(f.collisionCalls==(typeIndex?0u:1u)); /* sword reverse skips $A8BF */
        /* Green removes outside its pre-motion window; sword body check
         * is not a window check, and its airborne handler draws directly. */
        f.blocked=0;f.collisionCalls=0u;f.rngCalls=0u;c.playerX=359;
        v.x=100;v.y=200;v.xtra1=2u;v.action1=4u;v.step1=0u;
        Rastan_DcbWrite(d,&v);
        CHECK(Rastan_GroundWarriorScheduledStep(d,&c)==
              (typeIndex?RAST_GW_STEP_UPDATED:RAST_GW_STEP_OFFSCREEN));
        v=Rastan_DcbRead(d);
        CHECK(v.x==(typeIndex?104:100) && f.collisionCalls==(typeIndex?1u:0u));
    }
    Rastan_DcbRuntimeReset();
    /* T.13f.1: raw carry-based window vs sign-based attack envelope. */
    {
        RastanGroundWarriorSchedulerContext c={0};
        WarriorMotionFixture f={0};
        RastanDcbIndex d;RastanDcbView v;
        Rastan_DcbRuntimeInitPlayerBase();
        d=Rastan_GreenWarriorConstruct((int16_t)0xFFFFu,220,0);
        CHECK(d!=RASTAN_DCB_INVALID_INDEX);
        v=Rastan_DcbRead(d);CHECK(v.face==0u && v.xtra1==0xFFFEu);
        CHECK(Rastan_GroundWarriorAttackInRange(&v,0,200));
        CHECK(!Rastan_GroundWarriorAttackInRange(&v,25,200));
        c.playerX=0;c.playerY=200;c.prepareCollisionInput=warrior_motion_collision;
        c.collisionInputUser=&f;
        v.action1=4u;v.step1=0u;Rastan_DcbWrite(d,&v);
        CHECK(Rastan_GroundWarriorScheduledStep(d,&c)==RAST_GW_STEP_OFFSCREEN);
        CHECK(f.collisionCalls==0u);
        /* $7FFF/$8000 differ by one unsigned coordinate unit. */
        c.playerX=0x7FFF;v.x=(int16_t)0x8000u;v.y=200;v.xtra1=2u;
        Rastan_DcbWrite(d,&v);f.collisionCalls=0u;
        CHECK(Rastan_GroundWarriorScheduledStep(d,&c)==RAST_GW_STEP_UPDATED);
        CHECK(f.collisionCalls==1u);
        v.x=100;v.y=200;
        CHECK(Rastan_GroundWarriorAttackInRange(&v,125,249));
        CHECK(!Rastan_GroundWarriorAttackInRange(&v,126,200));
        CHECK(!Rastan_GroundWarriorAttackInRange(&v,100,250));
        Rastan_DcbRuntimeReset();
    }
    /* T.13g.2: incoming allocation before snapshot mark, live timer
     * before outgoing spark, and one ACT1 entry gate. */
    {
        RastanCollisionBodyRecord body={200u,100u,-2,3,-2,3,8u,4u};
        RastanCollisionSecondaryRecord secondary={-102,-97,-2,3,-100,0};
        RastanPlayerOffenseState offense={0};
        uint16_t rod=0u;
        OrderedCollisionCapture cap={0};
        RastanCollisionServices services={&cap.target,ordered_contact,
            ordered_secondary,ordered_spark,&cap};
        RastanCollisionSharedState shared={&offense,&rod,&services};
        RastanCollisionInput in;
        RastanCollisionActions act;
        RastanFireSwordSnapshotState snap;
        Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
        RastanDcbView player=Rastan_DcbRead(0u);player.x=100;player.y=100;player.life=8u;
        player.action1=0u;Rastan_DcbWrite(0u,&player);
        cap.retired=Rastan_DcbAlloc(0x10u,200,100);
        cap.target=Rastan_DcbAlloc(2u,200,100);
        CHECK(cap.retired!=RASTAN_DCB_INVALID_INDEX && cap.target!=RASTAN_DCB_INVALID_INDEX);
        RastanDcbView target=Rastan_DcbRead(cap.target);
        target.timer=0xFFFFu;Rastan_DcbWrite(cap.target,&target);
        CHECK(Rastan_FireSwordSnapshotBuild(&snap)==RASTAN_FIRE_SNAPSHOT_OK);
        Rastan_DcbFree(cap.retired);Rastan_DcbRawCounter6CDecrement();
        offense.left=0x8000u;offense.right=0x8000u;
        CHECK(Rastan_BuildCollisionInput(&shared,&in));
        in.fireSwordSnapshotState=&snap;
        in.targetType=0x5Cu;in.targetTimer=0u;
        CHECK(Rastan_EvaluateCollision(&body,&secondary,&in,&act)==0xC106u);
        CHECK(act.executedInline && act.requestChannel0CDamage &&
            act.fireProjectileConsumed && !act.setTargetTimer);
        CHECK(cap.secondaryCalls==1u && cap.contactCalls==0u && cap.sparkCalls==1u);
        CHECK(cap.secondaryDcb==cap.retired && cap.sparkDcb!=cap.retired);
        CHECK(Rastan_DcbRead(cap.retired).type==0x04u &&
            Rastan_DcbRead(cap.retired).xtra4==0x28u && cap.markedLaneAtSpark==0x28u);
        CHECK(cap.targetTimerAtSpark==0xFFFFu && cap.playerActionAtSpark==0x18u);
        CHECK(snap.entryCount==1u && snap.entry[0].dcb==cap.retired);
        CHECK(Rastan_BuildCollisionInput(&shared,&in));
        in.fireSwordSnapshotState=&snap;
        CHECK(Rastan_EvaluateCollision(&body,&secondary,&in,&act)==0u);
        CHECK(cap.secondaryCalls==1u && cap.sparkCalls==1u);
        /* Melee: read target timer after incoming service, publish 3 before
         * spark. Same-call death does not cancel it. */
        player.action1=0u;player.life=8u;Rastan_DcbWrite(0u,&player);
        target.timer=0u;Rastan_DcbWrite(cap.target,&target);
        cap.releaseTargetTimer=true;
        offense.left=190u;offense.right=210u;offense.top=90u;offense.bottom=110u;
        offense.damage=3u;offense.sparkX=201u;offense.sparkY=102u;
        CHECK(Rastan_BuildCollisionInput(&shared,&in));
        CHECK(Rastan_EvaluateCollision(&body,&secondary,&in,&act)==0xC003u);
        CHECK(act.executedInline && act.setTargetTimer && act.targetTimer==3u);
        CHECK(cap.secondaryCalls==2u && cap.sparkCalls==2u &&
            cap.targetTimerAtSpark==3u && cap.playerActionAtSpark==0x18u);
        CHECK(Rastan_DcbRead(cap.target).timer==3u);
        Rastan_DcbRuntimeReset();
    }
    /* T.13g.4b: captured offset recycled as the current scripted rock.
     * Actual hazard scheduler must retain the raw $4176 XTRA4 store while
     * continuing its own motion. This fixture establishes alias semantics,
     * not the frequency/reachability of this state in ordinary play. */
    for(unsigned same=0u;same<2u;++same) {
        Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
        RastanDcbView player=Rastan_DcbRead(0u);player.x=500;player.y=500;
        player.action1=0u;player.life=48u;Rastan_DcbWrite(0u,&player);
        OrderedCollisionCapture cap={0};
        cap.retired=Rastan_DcbAlloc(0x10u,100,200);
        CHECK(cap.retired!=RASTAN_DCB_INVALID_INDEX);
        RastanFireSwordSnapshotState snap;
        CHECK(Rastan_FireSwordSnapshotBuild(&snap)==RASTAN_FIRE_SNAPSHOT_OK);
        Rastan_DcbFree(cap.retired);Rastan_DcbRawCounter6CDecrement();
        if(!same)CHECK(Rastan_DcbAlloc(0x04u,300,300)==cap.retired);
        cap.target=Rastan_DcbAlloc(0x14u,100,200);
        CHECK(cap.target!=RASTAN_DCB_INVALID_INDEX);
        CHECK((cap.target==cap.retired)==(same!=0u));
        RastanDcbView rock=Rastan_DcbRead(cap.target);
        rock.timer=0xFFFFu;rock.xtra1=30u;rock.xtra2=3u;rock.xtra3=2u;rock.xtra4=0x1000u;
        Rastan_DcbWrite(cap.target,&rock);
        RastanPlayerOffenseState offense={0};offense.left=0x8000u;offense.right=0x8000u;
        uint16_t rod=0u;
        RastanCollisionServices services={&cap.target,ordered_contact,ordered_secondary,ordered_spark,&cap};
        RastanCollisionSharedState shared={&offense,&rod,&services};
        RastanScheduledCollisionContext c={0};
        c.collisionSharedState=&shared;c.fireSwordSnapshotState=&snap;
        CHECK(Rastan_ScheduledHazardStep(cap.target,&c)==RAST_SCHEDULED_UPDATED_COLLISION);
        rock=Rastan_DcbRead(cap.target);
        CHECK(cap.sparkCalls==1u && cap.markedLaneAtSpark==0x28u && cap.contactCalls==0u);
        CHECK(rock.type==0x14u && rock.x==103 && rock.y==202 && rock.step1==2u && rock.xtra1==29u);
        CHECK(rock.xtra4==(same?0x28u:0x1000u) && rock.timer==0xFFFFu);
        CHECK(Rastan_DcbRead(cap.retired).xtra4==0x28u && snap.entryCount==1u && snap.entry[0].dcb==cap.retired);
        Rastan_DcbRuntimeReset();
    }
    /* T.13g.1 D-04: run the actual slot-zero render/weapon owner with
     * nonzero cursors. Test all four weapons, both faces and five valid
     * shared subphases, then the native downward phase boundaries. */
    {
        Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
        RastanDrawQueues queues={0};uint16_t groups[128]={0};
        RastanPlayerOffenseState offense={0};
        RastanPlayerSlot0Context c={0};
        c.queues=&queues;c.groupBase128=groups;c.offense=&offense;
        for(unsigned weapon=0u;weapon<4u;++weapon)
            for(unsigned face=0u;face<2u;++face)
                for(unsigned sub=0u;sub<5u;++sub)
                    for(unsigned mode=0u;mode<4u;++mode) {
                        RastanDcbView p=Rastan_DcbRead(0u);
                        p.x=100;p.y=100;p.xtra1=(uint16_t)weapon;
                        p.face=(uint16_t)(face*0x8000u);p.xtra2=(uint16_t)sub;
                        p.action1=mode==1u?6u:0u;
                        p.action2=mode<2u?0u:(uint16_t)((mode-1u)*2u);
                        p.step2=4u;
                        Rastan_DcbWrite(0u,&p);Rastan_DrawQueuesReset(&queues);
                        CHECK(Rastan_PlayerSlot0ScheduledStep(0u,0u,&c).status==RAST_PLAYER_SLOT0_EXECUTED);
                        p=Rastan_DcbRead(0u);
                        CHECK(p.step2==(mode==0u?4u:6u));
                        CHECK(p.xtra2==(mode<2u?(sub+1u)%5u:sub));
                    }
        RastanDcbView p=Rastan_DcbRead(0u);
        p.x=100;p.y=100;p.xtra1=0u;p.action1=0x0Cu;p.action2=6u;
        p.step2=0u;p.xtra2=3u;Rastan_DcbWrite(0u,&p);
        Rastan_DrawQueuesReset(&queues);
        CHECK(Rastan_PlayerSlot0ScheduledStep(0u,0u,&c).status==RAST_PLAYER_SLOT0_EXECUTED);
        p=Rastan_DcbRead(0u);CHECK(p.step2==2u && p.xtra2==3u);
        Rastan_DrawQueuesReset(&queues);
        CHECK(Rastan_PlayerSlot0ScheduledStep(0u,0u,&c).status==RAST_PLAYER_SLOT0_EXECUTED);
        p=Rastan_DcbRead(0u);CHECK(p.step2==4u && p.xtra2==0u);
        for(unsigned sub=0u;sub<5u;++sub) {
            Rastan_DrawQueuesReset(&queues);
            CHECK(Rastan_PlayerSlot0ScheduledStep(0u,0u,&c).status==RAST_PLAYER_SLOT0_EXECUTED);
            p=Rastan_DcbRead(0u);
            CHECK(p.step2==(sub==4u?6u:4u) && p.xtra2==(sub+1u)%5u);
        }
        Rastan_DcbRuntimeReset();
    }
    /* T.13f.7b: exact facing-normalized Dragon aim, retained return-idle
     * state and Symplegades active-volley selector/retirement. */
    {
        RastanDragonPrivate dragon={0};
        dragon.x=100;dragon.y=432;dragon.face=0u;
        CHECK(Rastan_DragonAimFromPlayer(&dragon,120,350)==0u);
        CHECK(Rastan_DragonAimFromPlayer(&dragon,80,350)==8u);
        dragon.face=0x8000u;
        CHECK(Rastan_DragonAimFromPlayer(&dragon,120,350)==8u);
        CHECK(Rastan_DragonAimFromPlayer(&dragon,80,350)==0u);
        dragon.x=0;dragon.y=0;dragon.face=0u;
        CHECK(Rastan_DragonAimFromPlayer(&dragon,0,(int16_t)65468u)==16u);
        CHECK(Rastan_DragonChooseAimSelector(1,8192)==8u);
        CHECK(Rastan_DragonChooseAimSelector(20000,8192)==0u);
        dragon.x=100;dragon.y=432;dragon.action1=RAST_DRAGON_RETURN_IDLE;
        CHECK(!Rastan_DragonAdvanceReturnIdle(&dragon,160,364));
        CHECK(dragon.action1==RAST_DRAGON_RETURN_IDLE && dragon.y==432);
        CHECK(Rastan_DragonAdvanceReturnIdle(&dragon,160,400));
        CHECK(dragon.action1==RAST_DRAGON_TRACK_IDLE && dragon.y==432);
        Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
        memset(&dragon,0,sizeof(dragon));
        RastanDcbIndex d=Rastan_DragonConstruct(&dragon,100,448);
        CHECK(d!=RASTAN_DCB_INVALID_INDEX);
        dragon.raw20=10;dragon.raw22=10;
        RastanDcbView p=Rastan_DcbRead(0u);p.x=120;p.y=350;
        Rastan_DcbWrite(0u,&p);
        BossAuditCapture cap={0};RastanDragonSchedulerContext dc={0};
        dc.dragon=&dragon;dc.rngNext=boss_audit_rng;dc.rngUser=&cap;
        dc.render=dragon_audit_draw;dc.renderUser=&cap;dc.collision=dragon_audit_collision;
        RastanDragonScheduledResult dres=Rastan_DragonMasterScheduledStep(d,4u,&dc);
        CHECK(dres.status==RAST_DRAGON_SCHEDULED_UPDATED &&
              dres.spawnedFireDcb!=RASTAN_DCB_INVALID_INDEX);
        CHECK(cap.rngCalls==1u && dragon.renderSelector==0u && dragon.trajectoryFamily==0u);
        CHECK(dragon.fireFace==0u && dragon.fireGrowth==0u && dres.collisionCalls==2u);
        d=Rastan_SymplegadesConstruct(100,339);
        CHECK(d!=RASTAN_DCB_INVALID_INDEX);
        RastanDcbView v=Rastan_DcbRead(d);v.action1=RAST_SYM_CAST;v.xtra2=0u;
        Rastan_DcbWrite(d,&v);
        RastanSymBoltState bolts={0};bolts.activeTicks=1u;
        bolts.bolt[0]=(RastanSymBolt){100,300,true};
        bolts.bolt[1]=(RastanSymBolt){-1,300,true};
        RastanSymplegadesSchedulerContext sc={0};memset(&cap,0,sizeof(cap));
        sc.bolts=&bolts;sc.rngNext=boss_audit_rng;sc.rngUser=&cap;
        sc.roamTerrain=sym_audit_roam;sc.fallGround=slay_retry_ground;
        sc.collision=sym_audit_collision;sc.draw=sym_audit_draw;sc.drawUser=&cap;
        RastanSymScheduledResult sres=Rastan_SymplegadesScheduledStep(d,4u,&sc);
        CHECK(sres.status==RAST_SYM_SCHEDULED_UPDATED && sres.boltCollisions==1u);
        CHECK(cap.drawCalls==4u && cap.lastQueue==0u);
        CHECK(bolts.bolt[0].x==-1 && !bolts.bolt[0].active && bolts.bolt[1].y==300);
        v=Rastan_DcbRead(d);CHECK(v.xtra2==60u && v.step2==1u);
        v.xtra2=0u;bolts.activeTicks=0u;
        CHECK(Rastan_SymplegadesTickCycle(&v,&bolts)==RAST_SYM_CYCLE_VOLLEY_ACTIVE);
        CHECK(bolts.activeTicks==0xFFFFu);
        v.x=-1;v.action1=RAST_SYM_ROAM;
        CHECK(Rastan_SymplegadesTryBeginTeleport(&v,0,0u));
        v.xtra3=1u;
        CHECK(Rastan_SymplegadesAdvanceTeleport(&v,0,0u)==RAST_SYM_TELEPORT_FINISHED);
        CHECK((uint16_t)v.x==65439u);
        Rastan_DcbRuntimeReset();
    }
    /* T.13f.7a: native RNG gating, draw-selector ownership and private
     * scratch publication. Uses real production schedulers. */
    {
        Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
        RastanDcbView p=Rastan_DcbRead(0u);p.x=200;p.y=100;p.action1=0u;
        Rastan_DcbWrite(0u,&p);
        RastanDcbIndex d=Rastan_GratonConstruct(100,132);
        CHECK(d!=RASTAN_DCB_INVALID_INDEX);
        RastanDcbView v=Rastan_DcbRead(d);v.action1=GRATON_ATTACK_STAND;
        Rastan_DcbWrite(d,&v);
        RastanGratonKnifeSystem knives;Rastan_GratonInitKnives(&knives);
        RastanDrawQueues queues={0};uint16_t groups[128]={0};
        RastanScoreState score={0};WarriorMotionFixture ground={0};
        RastanTerrainProbeOps ops={warrior_motion_surface,
            warrior_motion_clearance,warrior_motion_clearance,&ground};
        BossAuditCapture cap={0};cap.rngWords[0]=0u;cap.rngWords[1]=0x1730u;
        RastanGratonSchedulerContext c={0};
        c.knives=&knives;c.terrainOps=&ops;c.queues=&queues;c.groupBase128=groups;
        c.rng=boss_audit_rng;c.rngUser=&cap;c.scoreState=&score;
        c.prepareCollisionInput=medusa_test_gas_input;c.consumeCollisionResult=boss_audit_consume;
        CHECK(Rastan_GratonScheduledStep(d,4u,&c).status==RAST_GRATON_SCHEDULED_UPDATED);
        v=Rastan_DcbRead(d);
        CHECK(cap.rngCalls==1u && v.action2==GRATON_HALBERD_RAISE_CYCLE && v.step2==1u);
        p.x=120;Rastan_DcbWrite(0u,&p);v.action2=0u;v.step2=0u;Rastan_DcbWrite(d,&v);
        cap.rngCalls=0u;Rastan_DrawQueuesReset(&queues);
        CHECK(Rastan_GratonScheduledStep(d,4u,&c).status==RAST_GRATON_SCHEDULED_UPDATED);
        v=Rastan_DcbRead(d);
        CHECK(cap.rngCalls==1u && v.action2==GRATON_HALBERD_THRUST && v.step2==1u);
        v.action2=0u;v.step2=0u;Rastan_DcbWrite(d,&v);
        cap.rngCalls=0u;cap.rngWords[0]=7u;cap.rngWords[1]=0u;Rastan_DrawQueuesReset(&queues);
        CHECK(Rastan_GratonScheduledStep(d,4u,&c).status==RAST_GRATON_SCHEDULED_UPDATED);
        v=Rastan_DcbRead(d);
        CHECK(cap.rngCalls==2u && v.action2==GRATON_HALBERD_RAISE_CYCLE);
        knives.centerX=32;Rastan_GratonTrackKnifeWarning(&knives,0,50);
        CHECK(knives.centerX==30 && knives.warningY==60);
        knives.centerX=65;Rastan_GratonTrackKnifeWarning(&knives,1,50);
        CHECK(knives.centerX==65);
        d=Rastan_SlayConstruct(100,327);
        CHECK(d!=RASTAN_DCB_INVALID_INDEX);
        v=Rastan_DcbRead(d);v.action1=SLAY_HOVER;v.step1=0u;v.xtra2=1u;
        Rastan_DcbWrite(d,&v);p.x=110;p.y=340;Rastan_DcbWrite(0u,&p);
        RastanSlayOrbSystem orbs;Rastan_SlayInitOrbs(&orbs);
        RastanSlaySwoopTarget target={0};
        RastanSlaySchedulerContext sc={0};memset(&cap,0,sizeof(cap));
        sc.orbs=&orbs;sc.swoopTarget=&target;sc.rng=boss_audit_rng;sc.rngUser=&cap;
        sc.ground=slay_retry_ground;sc.collision=slay_retry_collision;
        sc.draw=boss_audit_draw;sc.drawUser=&cap;
        CHECK(Rastan_SlayScheduledStep(d,4u,&sc).status==RAST_SLAY_SCHEDULED_UPDATED);
        v=Rastan_DcbRead(d);
        CHECK(v.action1==SLAY_SWOOP && v.xtra2==110u && v.xtra3==340u);
        CHECK(target.x==110 && target.y==340 && cap.drawCalls==2u && cap.lastQueue==0u);
        v.action1=SLAY_HOVER;v.xtra2=0u;
        CHECK(Rastan_SlayAdvanceHover(&v,&target,110,340)==SLAY_STATE_CONTINUE);
        CHECK(v.xtra2==0xFFFFu && v.action1==SLAY_HOVER);
        orbs.orb[0][0].x=100;orbs.orb[0][0].y=510;orbs.orb[0][0].active=true;
        Rastan_SlayAdvanceOrbs(&orbs);
        CHECK(!orbs.orb[0][0].active && orbs.orb[0][0].x==-1);
        Rastan_DcbRuntimeReset();
    }
    /* T.13f.6: native gas result gate, ground-to-attack compositor,
     * and resident cloud growth/cutoff. */
    {
        for(unsigned raw=0u;raw<65536u;++raw)for(unsigned weapon=0u;weapon<4u;++weapon) {
            bool impact=(raw&0x2000u)!=0u || ((raw&0x8000u)!=0u && weapon==3u);
            CHECK((Rastan_MedusaGasClassifyCollision((uint16_t)raw,(uint16_t)weapon)
                ==RAST_MEDUSA_GAS_COLLISION_TO_IMPACT)==impact);
        }
        RastanDcbView v={0};v.x=(int16_t)0xFFFFu;v.y=200;
        CHECK(Rastan_MedusaTryBeginAttack(&v,0,200,0u));
        CHECK(v.face==0u && v.xtra1==0xFFFEu);
        CHECK(Rastan_MedusaApplyBodyHit(&v,0,200,0u)==RAST_MEDUSA_HIT_OFFSCREEN_CLEANUP);
        Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
        RastanDcbIndex d=Rastan_MedusaConstruct(100,216,110);
        CHECK(d!=RASTAN_DCB_INVALID_INDEX);
        v=Rastan_DcbRead(d);v.step1=8u;Rastan_DcbWrite(d,&v);
        WarriorMotionFixture ground={0};
        RastanTerrainProbeOps ops={warrior_motion_surface,
            warrior_motion_clearance,warrior_motion_clearance,&ground};
        MedusaCapture cap={0};RastanMedusaSchedulerContext c={0};
        c.terrainOps=&ops;c.playerX=110;c.playerY=200;
        c.rng=medusa_test_rng;c.rngUser=&cap;c.submitComposite=medusa_test_composite;c.compositeUser=&cap;
        CHECK(Rastan_MedusaScheduledStep(d,&c)==RAST_MEDUSA_SCHEDULED_UPDATED);
        v=Rastan_DcbRead(d);
        CHECK(cap.rngCalls==2u && cap.draws==1u && cap.primary==0x080Cu && cap.selector==2u);
        CHECK(v.action1==0u && v.action2==2u && v.step1==9u && v.step2==1u && v.x==102);
        /* Body overlap must convert immediately even without terrain service.
         * This callback observes requested damage; it does not apply HP loss. */
        RastanDcbView p=Rastan_DcbRead(0u);p.x=200;p.y=200;p.action1=0u;p.xtra1=0u;
        p.timer=12u;Rastan_DcbWrite(0u,&p);
        v.x=214;v.y=220;v.face=0u;
        RastanDcbIndex gas=Rastan_MedusaSpawnGas(&v);
        CHECK(gas!=RASTAN_DCB_INVALID_INDEX);
        memset(&cap,0,sizeof(cap));memset(&c,0,sizeof(c));
        c.prepareCollisionInput=medusa_test_gas_input;
        c.consumeCollisionResult=medusa_test_consume;c.collisionResultUser=&cap;
        c.submitShape=medusa_test_shape;c.shapeUser=&cap;
        CHECK(Rastan_MedusaGasScheduledStep(gas,&c)==RAST_MEDUSA_GAS_IMPACT);
        v=Rastan_DcbRead(gas);
        CHECK(cap.collisionCalls==1u && cap.result==0x2000u && cap.damage);
        CHECK(v.type==0x24u && v.step1==2u && v.x==200 && v.y==200);
        CHECK(cap.draws==1u && cap.primary==0x0069u && cap.x==200 && cap.y==200);
        CHECK(Rastan_DcbRead(0u).timer==12u);
        Rastan_DcbRuntimeReset();
        {
            RastanDcbView cloud={0};RastanCloudDrawList draw;
            cloud.type=0x60u;cloud.action1=4u;cloud.x=50;cloud.y=100;
            cloud.xtra1=0x1000u;cloud.step1=1u;
            RastanCloudUpdateResult u=Rastan_CloudUpdate(&cloud,0u,0,0,&draw);
            CHECK(!u.collisionActive && !u.transitionSound && draw.count==3u);
            CHECK(draw.puff[0].y==100 && draw.puff[1].y==101 && draw.puff[2].y==117);
            cloud.step1=57u;
            u=Rastan_CloudUpdate(&cloud,0u,0,0,&draw);
            CHECK(u.transitionSound && cloud.action1==6u && cloud.step1==49u);
            cloud.action1=4u;cloud.step1=57u;cloud.x=160;
            u=Rastan_CloudUpdate(&cloud,0u,0,0,&draw);
            CHECK(!u.transitionSound && cloud.action1==6u);
            cloud.action1=6u;cloud.step1=65526u;cloud.y=175;
            u=Rastan_CloudUpdate(&cloud,0u,0,0,&draw);
            CHECK(u.collisionActive && cloud.action1==0u && cloud.step1==0u);
        }
    }
    /* T.13g.4d: $EC3C anchor vs private EC00/EC02, native primary-first
     * damage, private LIFE publication, score before death. */
    for(unsigned mode=0u;mode<5u;++mode) {
        Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
        RastanDcbView player=Rastan_DcbRead(0u);player.x=140;player.y=350;
        Rastan_DcbWrite(0u,&player);
        RastanDragonPrivate dragon={0};
        RastanDcbIndex d=Rastan_DragonConstruct(&dragon,100,448);
        CHECK(d!=RASTAN_DCB_INVALID_INDEX && dragon.x==100 && dragon.y==432);
        RastanDcbView owner=Rastan_DcbRead(d);
        CHECK(owner.type==RAST_DCB_DRAGON_MASTER && owner.priority==2u &&
              owner.x==100 && owner.y==448 && owner.life==0u);
        dragon.breathCooldown=50;dragon.raw20=10;dragon.raw22=10;dragon.raw26=10;
        dragon.health=mode==0u?3u:mode==1u?6u:7u;
        DragonTransactionCapture f={0};f.dragon=&dragon;f.actor=d;
        f.notice=RASTAN_DCB_INVALID_INDEX;
        f.primaryWord=(mode==0u||mode==2u)?0x8003u:0u;
        f.selectorWord=mode==4u?0u:0x8003u;
        RastanDragonDeathRuntime death={0};
        RastanDragonSchedulerContext c={0};
        c.dragon=&dragon;c.death=&death;c.rngNext=dragon_transaction_rng;c.rngUser=&f;
        c.render=dragon_transaction_render;c.renderUser=&f;
        c.collision=dragon_transaction_collision;c.collisionUser=&f;
        c.score=dragon_transaction_score;c.scoreUser=&f;
        c.hitEffect=dragon_transaction_hurt;c.hitEffectUser=&f;
        RastanDragonScheduledResult z=Rastan_DragonMasterScheduledStep(d,4u,&c);
        CHECK(f.draws==1u && f.primary==1u && f.drawOrder<f.primaryOrder);
        CHECK(f.selector==(f.primaryWord==0u?1u:0u));
        CHECK(z.collisionCalls==1u+f.selector && f.atRender.x==99 && f.atRender.y==432);
        if(f.selector)CHECK(f.primaryOrder<f.selectorOrder);
        owner=Rastan_DcbRead(d);
        CHECK(owner.type==RAST_DCB_DRAGON_MASTER && owner.x==100 && owner.y==448 && owner.life==0u);
        if(mode<2u) {
            CHECK(z.status==RAST_DRAGON_SCHEDULED_KILLED && f.scoreCalls==1u &&
                  f.hurtCalls==0u && f.reward==300u);
            CHECK(f.scoreOrder>(f.selector?f.selectorOrder:f.primaryOrder));
            CHECK(f.atScorePrivate.health==0u && f.atScorePrivate.action1==RAST_DRAGON_TRACK_IDLE &&
                  f.atScorePrivate.x==99 && f.atScorePrivate.y==432);
            CHECK(f.atScore.x==100 && f.atScore.y==448 &&
                  Rastan_DcbRead(f.notice).type==0x82u && Rastan_DcbRead(f.notice).y==448);
            CHECK(dragon.action1==RAST_DRAGON_DEATH && dragon.previousAction1==RAST_DRAGON_DEATH);
            CHECK(z.spawnedDeathDcb!=RASTAN_DCB_INVALID_INDEX && f.notice<z.spawnedDeathDcb);
            RastanDcbView dd=Rastan_DcbRead(z.spawnedDeathDcb);
            CHECK(dd.type==RAST_DCB_DRAGON_DEATH && dd.x==85 && dd.y==447 &&
                  dd.step1==40u && dd.step2==30u);
            CHECK(death.lifeTimer==40u && death.releaseMasterTimer==30u);
        } else {
            CHECK(z.status==RAST_DRAGON_SCHEDULED_UPDATED && f.scoreCalls==0u &&
                  z.spawnedDeathDcb==RASTAN_DCB_INVALID_INDEX);
            CHECK(dragon.health==(mode==2u?4u:mode==3u?1u:7u));
            CHECK(f.hurtCalls==(mode==4u?0u:1u));
            if(f.hurtCalls)CHECK(f.healthAtHurt==dragon.health &&
                f.hurtOrder>(f.selector?f.selectorOrder:f.primaryOrder));
        }
        Rastan_DcbRuntimeReset();
    }
    /* T.13g.4c: Graton $3498 -> $39E9 -> draw -> $4520. Test the
     * actual scheduler with and without the knife owner's DP42 override. */
    for(unsigned mode=0u;mode<3u;++mode) {
        Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
        RastanDcbView p=Rastan_DcbRead(0u);p.x=500;p.y=500;p.action1=0u;
        Rastan_DcbWrite(0u,&p);
        RastanDcbIndex d=Rastan_GratonConstruct(100,132);
        CHECK(d!=RASTAN_DCB_INVALID_INDEX);
        RastanDcbView v=Rastan_DcbRead(d);
        v.action1=GRATON_ATTACK_STAND;v.action2=0u;v.timer=0xFFFFu;
        v.life=mode==2u?3u:1u;Rastan_DcbWrite(d,&v);
        RastanGratonKnifeSystem knives;Rastan_GratonInitKnives(&knives);
        if(mode==1u){knives.countdown=2;knives.centerX=64;}
        RastanDrawQueues queues={0};uint16_t groups[128]={0};
        RastanScoreState score={0};score.extraLifeProgress=749u;
        WarriorMotionFixture ground={0};
        RastanTerrainProbeOps ops={warrior_motion_surface,
            warrior_motion_clearance,warrior_motion_clearance,&ground};
        BossAuditCapture rngCap={0};rngCap.rngWords[0]=0xFFFFu;rngCap.rngWords[1]=0xFFFFu;
        CombatPublicationCapture cap={0};cap.actor=d;cap.notice=RASTAN_DCB_INVALID_INDEX;
        cap.score=&score;cap.queues=&queues;cap.queueIndex=mode==1u?0u:2u;
        RastanGratonSchedulerContext c={0};
        c.knives=&knives;c.terrainOps=&ops;c.queues=&queues;c.groupBase128=groups;
        c.rng=boss_audit_rng;c.rngUser=&rngCap;c.scoreState=&score;
        c.prepareCollisionInput=publication_hit_input;c.consumeCollisionResult=boss_audit_consume;
        c.scorePublished=publication_score;c.scorePublishedUser=&cap;
        c.waveService=publication_wave;c.waveUser=&cap;
        RastanGratonScheduledResult gr=Rastan_GratonScheduledStep(d,4u,&c);
        CHECK(cap.waveCalls==1u && cap.atWave.type==0x54u);
        if(mode!=2u) {
            CHECK(gr.status==RAST_GRATON_SCHEDULED_KILLED && gr.extraLifeGranted);
            CHECK(cap.scoreCalls==1u && cap.extraLife && cap.scoreCallsAtWave==1u);
            CHECK(cap.atScore.type==0x54u && cap.atScore.life==0u &&
                  cap.atScore.x==v.x && cap.atScore.y==v.y && cap.atWave.life==0u);
            CHECK(score.score==50u && score.reserveLives==1u && score.extraLifeProgress==49u);
            CHECK(cap.rawWave==0x802Du && cap.notice!=RASTAN_DCB_INVALID_INDEX &&
                  gr.postBossDcb!=RASTAN_DCB_INVALID_INDEX && cap.notice<gr.postBossDcb);
            CHECK(Rastan_DcbRead(cap.notice).type==0x82u && Rastan_DcbRead(cap.notice).x==v.x &&
                  Rastan_DcbRead(cap.notice).y==v.y && Rastan_DcbRead(gr.postBossDcb).type==0x56u);
            CHECK(queues.countBytes[cap.queueIndex]==cap.queueBytesAtWave+2u);
            CHECK(queues.entry[cap.queueIndex][cap.queueBytesAtWave/2u].compiledShapeToken==0x75u);
            CHECK(queues.countBytes[mode==1u?2u:0u]==0u);
            v=Rastan_DcbRead(d);CHECK(v.type==6u && v.priority==0u && v.step1==0u);
        } else {
            CHECK(gr.status==RAST_GRATON_SCHEDULED_UPDATED &&
                  cap.rawWave==0x7024u && cap.atWave.life==2u);
            CHECK(cap.scoreCalls==0u && score.score==0u &&
                  Rastan_DcbRead(d).life==2u);
        }
        Rastan_DcbRuntimeReset();
    }
    /* $FFAB: ordinary ACT2=2 may enter sink; jump and low cannot.
     * Observe LIFE at the hurt callback before the RNG/evade tail. */
    for(unsigned phase=0u;phase<3u;++phase) {
        Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
        RastanDcbIndex d=Rastan_SkeletonConstruct(100,226,100);
        CHECK(d!=RASTAN_DCB_INVALID_INDEX);
        RastanDcbView v=Rastan_DcbRead(d);
        v.action1=phase==1u?0x10u:0u;v.action2=(uint16_t)(2u+2u*phase);
        v.step2=0u;v.timer=0xFFFFu;v.y=phase==2u?209:200;
        Rastan_DcbWrite(d,&v);
        RastanTerrainMemory mem={warrior_motion_empty,NULL};
        CombatPublicationCapture cap={0};
        RastanDcbskelSchedulerContext c={0};
        c.terrainMemory=&mem;c.playerX=100;c.playerY=200;
        c.rng=publication_rng;c.rngUser=&cap;
        c.prepareCollisionInput=publication_hit_input;
        c.nonlethalHit=publication_hurt;c.nonlethalUser=&cap;
        CHECK(Rastan_SkeletonScheduledStep(d,&c)==RAST_DCBSKEL_UPDATED);
        v=Rastan_DcbRead(d);
        CHECK(cap.waveCalls==1u && cap.atWave.life==8u && v.life==8u);
        CHECK(cap.atWave.y==(phase==1u?184:phase==2u?209:200));
        CHECK(cap.rngCalls==(phase==0u?2u:0u));
        if(phase==0u)CHECK(v.action1==0x12u && v.action2==0u && v.step2==4u && v.y==200);
        else CHECK(v.action2==2u+2u*phase && v.step2==1u && v.y==cap.atWave.y);
        Rastan_DcbRuntimeReset();
    }
    /* Pest: $C5A5 scores after motion and before conversion to $24. */
    {
        Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
        RastanDcbIndex d=Rastan_DcbAlloc(0x5Eu,100,200);
        CHECK(d!=RASTAN_DCB_INVALID_INDEX);
        RastanDcbView v=Rastan_DcbRead(d);
        v.action1=2u;v.action2=10u;v.xtra4=3u;v.xtra5=2u;v.timer=0xFFFFu;
        Rastan_DcbWrite(d,&v);
        CombatPublicationCapture cap={0};
        RastanPestSchedulerContext c={0};
        c.prepareCollisionInput=publication_hit_input;
        c.score=publication_pest_score;c.scoreUser=&cap;
        CHECK(Rastan_PestScheduledStep(d,&c)==RAST_PEST_SCHEDULED_IMPACT);
        CHECK(cap.scoreCalls==1u && cap.reward==1u && cap.atScore.type==0x5Eu &&
              cap.atScore.x==103 && cap.atScore.y==202 && cap.atScore.step1==1u);
        CHECK(Rastan_DcbRead(d).type==0x24u && Rastan_DcbRead(d).step1==2u);
        Rastan_DcbRuntimeReset();
    }
    /* T.13f.5: original overlay admission, fallback and scheduler
     * clearance. Fixtures exercise production code, not replacement AI. */
    {
        RastanDcbView v={0};
        v.x=100;v.y=200;v.xtra3=8u;
        for(unsigned i=0u;i<8u;++i)
            CHECK(!Rastan_DcbbAttackReady(&v,100,200));
        CHECK(v.xtra3==0u);
        CHECK(Rastan_DcbbAttackReady(&v,100,200));
        CHECK(v.xtra3==0xFFFFu);
        CHECK(Rastan_DcbbChooseAttack(&v,100,200,0u,false)==RAST_DCBB_ATTACK_LOW);
        CHECK(v.action2==6u && v.y==213);
        v.x=(int16_t)0xFFFFu;v.y=200;v.action2=0u;v.xtra3=0u;
        CHECK(Rastan_DcbbAttackReady(&v,0,200));
        CHECK(Rastan_GoatTryBeginAttack(&v,0,200));
        v.action1=0u;v.action2=0u;v.step2=0u;
        CHECK(Rastan_SkeletonChooseCombat(&v,0,200,2u,true,0u)==RAST_SKEL_CHOICE_ATTACK_A);
        CHECK(Rastan_SkeletonClassifyBodyHit(&v,0,200,0u,false)==RAST_SKEL_HIT_OFFSCREEN_CLEANUP);
        Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
        RastanDcbIndex d=Rastan_DcbbConstruct(100,225,100,0u);
        CHECK(d!=RASTAN_DCB_INVALID_INDEX);
        v=Rastan_DcbRead(d);v.action1=0u;v.action2=0u;v.xtra3=8u;Rastan_DcbWrite(d,&v);
        WarriorMotionFixture f={0};
        RastanTerrainMemory mem={warrior_motion_empty,NULL};
        RastanDcbbSchedulerContext c={0};
        c.terrainMemory=&mem;c.playerX=100;c.playerY=200;c.rng=warrior_motion_rng;c.rngUser=&f;
        for(unsigned i=0u;i<8u;++i) {
            CHECK(Rastan_DcbbScheduledStep(d,&c)==RAST_DCBB_SCHEDULED_UPDATED);
            CHECK(f.rngCalls==0u && Rastan_DcbRead(d).action2==0u);
        }
        CHECK(Rastan_DcbbScheduledStep(d,&c)==RAST_DCBB_SCHEDULED_UPDATED);
        v=Rastan_DcbRead(d);CHECK(f.rngCalls==1u && v.action2==2u && v.step2==1u);
        d=Rastan_SkeletonConstruct(100,226,100);
        CHECK(d!=RASTAN_DCB_INVALID_INDEX);
        v=Rastan_DcbRead(d);v.action1=0u;v.action2=0u;Rastan_DcbWrite(d,&v);
        f.rngCalls=0u;
        RastanDcbskelSchedulerContext sk={0};
        sk.terrainMemory=&mem;sk.playerX=100;sk.playerY=200;sk.rng=skeleton_jump_rng;sk.rngUser=&f;
        CHECK(Rastan_SkeletonScheduledStep(d,&sk)==RAST_DCBSKEL_UPDATED);
        v=Rastan_DcbRead(d);
        CHECK(f.rngCalls==1u && v.action1==0x10u && v.action2==4u && v.y==184 && v.step2==1u);
        Rastan_DcbRuntimeReset();
    }
    /* T.13f.4: authored pose arithmetic, and actual hazard draw/advance
     * ordering.  Raw edges isolate native carry propagation; normal
     * coordinates retain the pre-existing traversal and damage values. */
    {
        static const uint16_t cases[][10]={
            /* ACT1, X, Y, STEP1, extent, base, poseX, poseY, shape, nextStep */
            {4,100,10,4,32,0x0E0B,104,65505,0x8E0C,8},
            {6,65530,10,6,32,0x0E0B,17,65481,0x8E0D,12},
            {8,65520,1,4,32,0x0E0B,37,65480,0x8E0E,8},
            {16,100,1,4,32,0x0E0B,160,65496,0x0E0E,8},
            {18,100,10,6,32,0x0E0B,142,65481,0x0E0D,12},
            {20,65520,100,5,32,0x0E0B,65531,46,0x0E0C,9},
            {20,100,100,5,32,0x0E0B,111,46,0x0E0C,10},
            {4,100,100,4,32,0xFFFF,104,60,0x8000,9},
            {6,100,100,6,32,0x7FFE,122,36,0,13}
        };
        for(unsigned i=0u;i<sizeof(cases)/sizeof(cases[0]);++i) {
            const uint16_t *q=cases[i];RastanDcbView v={0};RastanFishPose pose={0};
            v.type=0x48u;v.action1=q[0];v.x=(int16_t)q[1];v.y=(int16_t)q[2];
            v.step1=q[3];v.xtra4=q[4];v.xtra2=q[5];
            CHECK(Rastan_FishAdvance(&v,&pose)==RAST_FISH_UPDATE_POSE);
            CHECK((uint16_t)pose.x==q[6] && (uint16_t)pose.y==q[7] &&
                  pose.shape==q[8] && v.step1==q[9] && v.action1==q[0]);
            CHECK((uint16_t)v.x==q[1] && (uint16_t)v.y==q[2]);
        }
        Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
        RastanDcbIndex d=Rastan_DcbAlloc(0x14u,100,200);
        CHECK(d!=RASTAN_DCB_INVALID_INDEX);
        RastanDcbView rock=Rastan_DcbRead(d);
        rock.xtra1=30u;rock.xtra2=3u;rock.xtra3=2u;rock.xtra4=0x1000u;
        Rastan_DcbWrite(d,&rock);
        BodyCapture draw={0};RastanScheduledCollisionContext c={0};
        c.submitShape=capture_snake;c.shapeUser=&draw;
        for(unsigned i=0u;i<8u;++i) {
            memset(&draw,0,sizeof(draw));
            CHECK(Rastan_ScheduledHazardStep(d,&c)==RAST_SCHEDULED_UPDATED);
            rock=Rastan_DcbRead(d);
            CHECK(draw.count==1u && draw.shape[0]==0x1000u+i/2u &&
                  draw.x[0]==(int16_t)(100u+3u*i) && draw.y[0]==(int16_t)(200u+2u*i));
            CHECK(rock.step1==((2u*i+2u)&14u));
        }
        Rastan_DcbRuntimeReset();
    }
    /* T.13g.3: Fish scores at its anchor, then converts at the drawn pose.
     * Both pursuit families publish movement/LIFE before score; the
     * secondary lethal query alone continues into the render tail. */
    {
        Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
        RastanDcbIndex d=Rastan_DcbAlloc(0x48u,100,100);
        CHECK(d!=RASTAN_DCB_INVALID_INDEX);
        RastanDcbView v=Rastan_DcbRead(d);
        v.action1=4u;v.step1=4u;v.xtra4=32u;v.xtra2=0x0E0Bu;
        Rastan_DcbWrite(d,&v);
        DestructionAudit a={0};a.killQuery=1u;
        RastanFishSchedulerContext c={0};
        c.prepareCollisionInput=destruction_prepare;c.collisionInputUser=&a;
        c.awardScore=destruction_score;c.scoreUser=&a;
        c.destroy=destruction_convert;c.destroyUser=&a;
        CHECK(Rastan_FishScheduledStep(d,&c)==RAST_FISH_SCHEDULED_KILLED);
        CHECK(a.scores==1u && a.destroys==1u && a.scoreUnits==4u);
        CHECK(a.scoreView.x==100 && a.scoreView.y==100);
        CHECK(a.deathView.x==104 && a.deathView.y==60 && Rastan_DcbRead(d).type==6u);
        for(unsigned family=0u;family<2u;++family)for(unsigned query=1u;query<=2u;++query){
            Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
            RastanPursuitFlyerKind kind=family?RAST_PURSUIT_FLYER_BAT:RAST_PURSUIT_FLYER_WINGED_MAN;
            d=Rastan_PursuitFlyerConstruct(kind,100,100,102);
            CHECK(d!=RASTAN_DCB_INVALID_INDEX);
            v=Rastan_DcbRead(d);v.action1=0u;v.action2=2u;v.step2=2u;v.xtra1=2u;
            Rastan_DcbWrite(d,&v);
            memset(&a,0,sizeof(a));a.killQuery=query;
            RastanPursuitFlyerSchedulerContext pc={0};
            pc.playerX=102;pc.playerY=100;pc.rng=destruction_rng;
            pc.prepareCollisionInput=destruction_prepare;pc.collisionInputUser=&a;
            pc.awardScore=destruction_score;pc.scoreUser=&a;
            pc.destroy=destruction_convert;pc.destroyUser=&a;
            pc.submitRender=destruction_render;pc.renderUser=&a;
            CHECK(Rastan_PursuitFlyerScheduledStep(d,kind,&pc)==RAST_PURSUIT_SCHEDULED_KILLED);
            CHECK(a.scores==1u && a.destroys==1u && a.scoreUnits==5u && a.queries==query);
            CHECK(a.scoreView.x!=100 && a.scoreView.x==a.deathView.x &&
                  a.scoreView.life==a.deathView.life);
            v=Rastan_DcbRead(d);CHECK(v.type==6u && v.priority==0u && v.step1==0u);
            CHECK(a.draws==(query==2u?1u:0u));
            if(query==2u)CHECK(v.step2==3u && a.renderView.type==6u &&
                a.renderView.step2==3u && a.attackSelector==6u);
        }
        Rastan_DcbRuntimeReset();
    }
    /* T.13f.3: live query gate, old counters, stale links and 16-bit motion. */
    {
        const uint16_t wing[]={0u,0u,2u,2u,4u,4u,6u,6u,4u,4u,2u};
        const uint16_t bat[]={0u,0u,2u,2u,4u,4u,2u,2u};
        for(unsigned family=0u;family<2u;++family) {
            const RastanPursuitFlyerKind kind=family?
                RAST_PURSUIT_FLYER_BAT:RAST_PURSUIT_FLYER_WINGED_MAN;
            const unsigned count=family?8u:11u;
            RastanDcbView v={0};
            for(unsigned n=0u;n<count;++n)
                CHECK(Rastan_PursuitFlyerAdvanceAnimation(&v,kind)==(family?bat[n]:wing[n]));
            CHECK(v.step1==0u);
            Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
            RastanDcbIndex d=Rastan_PursuitFlyerConstruct(kind,100,100,102);
            CHECK(d!=RASTAN_DCB_INVALID_INDEX);
            RastanDcbView p=Rastan_DcbRead(0u);
            p.x=102;p.y=100;p.action1=0u;p.life=4u;Rastan_DcbWrite(0u,&p);
            v=Rastan_DcbRead(d);v.action2=2u;v.step2=2u;v.timer=0xFFFFu;
            Rastan_DcbWrite(d,&v);
            PursuitCollisionCapture cap={0};cap.fatalPrimary=true;
            RastanPursuitFlyerSchedulerContext c={0};
            /* T.13g.1: live collision provider must override even a
             * deliberately divergent movement-context coordinate. */
            c.playerX=500;c.playerY=p.y;c.rng=pursuit_test_rng;c.rngUser=&cap;
            c.prepareCollisionInput=pursuit_test_prepare;c.collisionInputUser=&cap;
            c.consumeCollisionResult=pursuit_test_consume;c.collisionResultUser=&cap;
            CHECK(Rastan_PursuitFlyerScheduledStep(d,kind,&c)==RAST_PURSUIT_SCHEDULED_UPDATED);
            CHECK(cap.prepares==2u && cap.queries==2u && cap.results[0]==0x2000u && cap.results[1]==0u);
            CHECK(Rastan_DcbRead(0u).action1==0x18u);
            /* Separate live-pose refresh check without closing ACT1 gate.
             * The second query must not resurrect the entry coordinate. */
            v=Rastan_DcbRead(d);v.x=100;v.y=100;v.action1=2u;
            v.action2=2u;v.step2=2u;v.xtra1=2u;Rastan_DcbWrite(d,&v);
            p.x=102;p.y=100;p.action1=0u;p.life=48u;Rastan_DcbWrite(0u,&p);
            c.playerX=102;memset(&cap,0,sizeof(cap));cap.movePrimary=true;
            CHECK(Rastan_PursuitFlyerScheduledStep(d,kind,&c)==RAST_PURSUIT_SCHEDULED_UPDATED);
            CHECK(cap.prepares==2u && cap.queries==2u && cap.results[0]==0x2000u && cap.results[1]==0u);
            CHECK(Rastan_DcbRead(0u).x==500 && Rastan_DcbRead(0u).action1==0u);
            /* Both terminal fast updates take the fast route, no fine RNG. */
            v=Rastan_DcbRead(d);v.action1=0u;v.action2=0u;v.step1=0u;
            v.xtra2=31u;v.x=100;v.y=100;v.xtra1=2u;Rastan_DcbWrite(d,&v);
            c.playerX=500;c.playerY=100;p.x=500;p.action1=0u;Rastan_DcbWrite(0u,&p);
            memset(&cap,0,sizeof(cap));
            CHECK(Rastan_PursuitFlyerScheduledStep(d,kind,&c)==RAST_PURSUIT_SCHEDULED_UPDATED);
            v=Rastan_DcbRead(d);CHECK(v.xtra2==32u && v.action1==0u && cap.rngCalls==0u);
            CHECK(Rastan_PursuitFlyerScheduledStep(d,kind,&c)==RAST_PURSUIT_SCHEDULED_UPDATED);
            v=Rastan_DcbRead(d);CHECK(v.xtra2==0u && v.action1==2u && cap.rngCalls==0u);
            CHECK(Rastan_PursuitFlyerScheduledStep(d,kind,&c)==RAST_PURSUIT_SCHEDULED_UPDATED);
            CHECK(cap.rngCalls==1u);
        }
        Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
        RastanDcbView p=Rastan_DcbRead(0u);p.x=300;p.y=400;Rastan_DcbWrite(0u,&p);
        RastanDcbIndex target=Rastan_DcbAlloc(0x4Eu,100,200);
        CHECK(target!=RASTAN_DCB_INVALID_INDEX);
        RastanDcbView v={0};RastanPestMotion m={2,3,1u};
        v.step2=(uint16_t)(0x4E00u|target);
        Rastan_PestRefreshLinkedBounds(&v,&m);
        CHECK(m.vx==2 && m.vy==3 && v.xtra1==100u && v.xtra2==200u);
        /* Full type compare, stale link falls through without ASLs. */
        v.step2=(uint16_t)(0x5000u|target);
        Rastan_PestRefreshLinkedBounds(&v,&m);
        CHECK(v.step2==0u && m.vx==2 && m.vy==3 && v.xtra1==300u && v.xtra2==400u);
        Rastan_PestRefreshLinkedBounds(&v,&m);
        CHECK(m.vx==4 && m.vy==6);
        v.x=32767;v.y=-1;v.action1=2u;m.vx=1;m.vy=1;m.phaseTicks=0u;
        CHECK(!Rastan_PestAdvanceActive(&v,&m));
        CHECK(v.x==0 && v.y==0 && m.phaseTicks==0xFFFFu && v.action1==2u);
        v.x=100;v.y=100;m.vx=-2;m.vy=3;m.phaseTicks=1u;
        CHECK(Rastan_PestAdvanceActive(&v,&m));
        CHECK(v.x==98 && v.y==103 && m.phaseTicks==0u && v.action1==0u);
        Rastan_DcbRuntimeReset();
    }
    /* T.13f.2: distinguish native carry-based windows from modular attack
     * gates, and compare the two projectile conversion contracts. */
    {
        RastanDcbView v={0};
        RastanCollisionInput in={0};
        RastanChimeraFrame frame;
        CHECK(Rastan_UnsignedCoordinateDistance(0,(int16_t)0xFFFFu)==0xFFFFu);
        CHECK(Rastan_UnsignedCoordinateDistance(0x7FFF,(int16_t)0x8000u)==1u);
        CHECK(Rastan_ModularAttackDistance(0,(int16_t)0xFFFFu)==1u);
        CHECK(Rastan_ModularAttackDistance(0,(int16_t)0x8000u)==0x8000u);
        v.type=0x40u;v.x=(int16_t)0xFFFFu;v.y=200;
        CHECK(Rastan_SnakeClassifyBodyHit(&v,0,200,0u)==RAST_SNAKE_HIT_OFFSCREEN_CLEANUP);
        CHECK(Rastan_SnakeTryBeginAttack(&v,0,200));
        CHECK(v.action2==1u);
        v.action2=0u;v.type=0x20u;
        CHECK(Rastan_ManyArmedBugTryBeginAttack(&v,0,200,0u));
        CHECK(v.face==0u && v.xtra1==0xFFFEu);
        v.action2=0u;v.type=0x26u;
        CHECK(Rastan_ChimeraTryBeginAttack(&v,0,200,0u,&frame));
        CHECK(v.face==0u && v.xtra1==0xFFFFu);
        /* Native fireball launch reads FACE; intentionally disagreeing
         * raw lanes isolate that dependency rather than a natural pose. */
        v.step2=6u;v.face=0x8000u;v.xtra1=0xFFFFu;
        frame=Rastan_ChimeraAdvanceAttack(&v,0u);
        CHECK(frame.spawnFireball && frame.fireball.childAction1==2u &&
              frame.fireball.xOffset==12);
        v.x=100;v.y=100;v.timer=0xFFFFu;
        in.playerX=200u;in.playerY=200u;in.meleeRect=(RastanRect16){90u,110u,90u,110u};
        in.meleeDamage=3u;
        for(unsigned w=0u;w<4u;++w) {
            v.type=0x28u;
            RastanChimeraFireballCollisionOutcome c=
                Rastan_ChimeraFireballEvaluateCollision(&v,(uint16_t)w,&in);
            CHECK(c.resultWord==0x8003u && c.convertToImpact==(w==3u));
            v.type=0x22u;
            RastanBugProjectileCollisionOutcome b=Rastan_BugProjectileEvaluateCollision(&v,&in);
            CHECK(b.resultWord==0x8003u && b.convertToImpact);
        }
        in.playerX=100u;in.playerY=100u;
        in.meleeRect=(RastanRect16){0x8000u,0x8000u,0u,0u};
        v.type=0x28u;
        RastanChimeraFireballCollisionOutcome c=Rastan_ChimeraFireballEvaluateCollision(&v,0u,&in);
        CHECK(c.resultWord==0x2000u && c.convertToImpact && c.actions.channel0EDamage==12u);
    }
    /* T.12: the released Snake airborne/step handlers draw directly,
     * not through the ground/combat attack tail. Exercise the real owner
     * with a player inside the attack window and observe collision order. */
    {
        static const uint16_t actions[]={4u,6u,8u,0x0Cu,0x0Eu};
        static const int16_t dx[]={4,4,2,0,2},dy[]={-4,1,1,-6,-4};
        RastanSnakeSchedulerContext c={0};
        WarriorMotionFixture f={0};
        BodyCapture draw={0};
        RastanDcbIndex d;
        Rastan_DcbRuntimeInitPlayerBase();
        d=Rastan_SnakeConstruct(100,200,110);
        CHECK(d!=RASTAN_DCB_INVALID_INDEX);
        c.playerX=110;c.playerY=200;
        c.prepareCollisionInput=warrior_motion_collision;c.collisionInputUser=&f;
        c.submitShape=capture_snake;c.shapeUser=&draw;
        c.rng=warrior_motion_rng;c.rngUser=&f;
        for(unsigned n=0u;n<sizeof(actions)/sizeof(actions[0]);++n) {
            RastanDcbView v=Rastan_DcbRead(d);
            v.x=100;v.y=200;v.xtra1=2u;v.face=0x8000u;
            v.action1=actions[n];v.step1=0u;v.action2=0u;
            v.step2=actions[n]==0x0Cu?1u:0u;
            Rastan_DcbWrite(d,&v);f.collisionCalls=0u;f.rngCalls=0u;draw.count=0u;
            CHECK(Rastan_SnakeScheduledStep(d,&c)==RAST_SNAKE_SCHEDULED_UPDATED);
            v=Rastan_DcbRead(d);
            CHECK(v.action1==actions[n] && v.action2==0u && v.step1==1u);
            CHECK(v.x==100+dx[n] && v.y==200+dy[n]);
            CHECK(f.collisionCalls==1u && f.rngCalls==0u);
            CHECK(f.collisionX[0]==(n<3u?100:v.x) && f.collisionY[0]==(n<3u?200:v.y));
            CHECK(draw.count==1u && draw.shape[0]==0x8D00u && draw.x[0]==v.x && draw.y[0]==v.y);
        }
        {
            RastanDcbView v=Rastan_DcbRead(d);
            v.x=100;v.y=200;v.action1=0u;v.action2=0u;v.step2=0u;
            Rastan_DcbWrite(d,&v);f.rngCalls=0u;draw.count=0u;
            CHECK(Rastan_SnakeScheduledStep(d,&c)==RAST_SNAKE_SCHEDULED_UPDATED);
            v=Rastan_DcbRead(d);
            CHECK(v.action1==0u && v.action2==1u && v.step2==1u);
            CHECK(f.rngCalls==1u && draw.count==1u && draw.shape[0]==0x8D03u);
        }
        {
            RastanDcbView v=Rastan_DcbRead(d);DestructionAudit a={0};
            v.x=100;v.y=200;v.action1=4u;v.step1=0u;v.action2=0u;
            Rastan_DcbWrite(d,&v);f.kill=true;
            c.awardScore=destruction_score;c.scoreUser=&a;
            c.killed=destruction_snake;c.killedUser=&a;
            CHECK(Rastan_SnakeScheduledStep(d,&c)==RAST_SNAKE_SCHEDULED_KILLED);
            CHECK(a.scores==1u && a.destroys==1u && a.scoreUnits==3u);
            CHECK(a.scoreView.y==200 && a.deathView.y==184 && a.scoreView.x==a.deathView.x);
        }
        Rastan_DcbRuntimeReset();
    }
    /* T.12g: native $B059 spawn origin and all six airborne/step paths.
     * Controlled terrain/collision callbacks isolate the real scheduler. */
    {
        static const uint16_t actions[]={4u,6u,8u,0x0Au,0x0Cu,0x0Eu};
        static const int16_t dx[]={4,4,2,0,0,2},dy[]={-4,1,1,6,-6,-4};
        WarriorMotionFixture f={0};
        RastanTerrainProbeOps ops={warrior_motion_surface,
            warrior_motion_clearance,warrior_motion_clearance,&f};
        RastanTerrainMemory mem={warrior_motion_empty,NULL};
        RastanManyArmedBugSchedulerContext c={0};
        RastanDcbIndex d;
        RastanDcbView base,v;
        Rastan_DcbRuntimeInitPlayerBase();
        d=Rastan_ManyArmedBugConstruct(100,220,110);
        CHECK(d!=RASTAN_DCB_INVALID_INDEX);
        base=Rastan_DcbRead(d);
        CHECK(base.x==100 && base.y==200 && base.type==0x20u &&
              base.action1==2u && base.priority==2u && base.xtra1==2u &&
              base.face==0x8000u && base.life==48u);
        c.playerX=110;c.playerY=200;c.terrainOps=&ops;c.terrainMemory=&mem;
        c.prepareCollisionInput=warrior_motion_collision;c.collisionInputUser=&f;
        c.rng=warrior_motion_rng;c.rngUser=&f;
        for(unsigned face=0u;face<2u;++face)for(unsigned n=0u;n<6u;++n) {
            v=base;v.action1=actions[n];v.step1=0u;
            v.step2=actions[n]==0x0Cu?1u:0u;
            v.xtra1=face?2u:0xFFFEu;v.face=face?0x8000u:0u;
            Rastan_DcbWrite(d,&v);f.rngCalls=0u;f.collisionCalls=0u;
            CHECK(Rastan_ManyArmedBugScheduledStep(d,&c)==RAST_BUG_STEP_UPDATED);
            v=Rastan_DcbRead(d);
            CHECK(v.action1==actions[n] && v.action2==0u);
            CHECK(v.x==100+(face?dx[n]:-dx[n]) && v.y==200+dy[n]);
            CHECK(f.collisionCalls==1u && f.rngCalls==0u && c.bodyShape==0x031Bu);
            CHECK(f.collisionX[0]==(n<4u?100:v.x) && f.collisionY[0]==(n<4u?200:v.y));
        }
        /* The shared landing formula uses the native SEC/CLC/SBC result. */
        v=base;v.action1=0x0Au;
        Rastan_ManyArmedBugApplyFallGround(&v,true,20);
        CHECK(v.action1==2u && v.y==203 && v.step1==0u);
        /* Ground direction consumes one RNG; attack consumes another only
         * when both strict proximity comparisons permit it. */
        for(unsigned n=0u;n<4u;++n) {
            v=base;Rastan_DcbWrite(d,&v);f.rngCalls=0u;f.collisionCalls=0u;
            c.playerX=n==0u?202:201;c.playerY=n==2u?300:299;
            if(n==3u)c.playerX=202;
            CHECK(Rastan_ManyArmedBugScheduledStep(d,&c)==RAST_BUG_STEP_UPDATED);
            v=Rastan_DcbRead(d);
            CHECK(v.x==102 && v.y==200 && v.action1==2u && v.step1==1u);
            CHECK(c.bodyShape==0x031Cu && f.collisionCalls==1u);
            CHECK(f.rngCalls==(n==1u?2u:1u));
        }
        /* Final rise tick tail-enters descent in the same update. */
        v=base;v.action1=4u;v.step1=4u;Rastan_DcbWrite(d,&v);
        c.playerX=110;c.playerY=200;f.rngCalls=0u;f.collisionCalls=0u;
        CHECK(Rastan_ManyArmedBugScheduledStep(d,&c)==RAST_BUG_STEP_UPDATED);
        v=Rastan_DcbRead(d);
        CHECK(v.action1==6u && v.step1==1u && v.x==104 && v.y==201 &&
              f.rngCalls==0u && f.collisionCalls==1u);
        /* Both authored attack origins and both projectile directions. */
        for(unsigned side=0u;side<2u;++side)for(unsigned lower=0u;lower<2u;++lower) {
            v=base;v.action1=0u;v.action2=lower?6u:2u;
            v.face=side?0x8000u:0u;v.xtra1=side?2u:0xFFFEu;
            for(unsigned shot=0u;shot<2u;++shot) {
                unsigned count=Rastan_DcbHighWaterCount();
                RastanDcbView child;
                v.step2=shot?10u:3u;Rastan_DcbWrite(d,&v);
                CHECK(Rastan_ManyArmedBugScheduledStep(d,&c)==RAST_BUG_STEP_UPDATED);
                CHECK(Rastan_DcbHighWaterCount()==count+1u);
                child=Rastan_DcbRead((RastanDcbIndex)(count*2u));
                CHECK(child.type==0x22u && child.life==12u &&
                      child.x==100+(side?14:-14) && child.y==200+(lower?6:-16) &&
                      child.action1==(side?2u:0u));
            }
        }
        Rastan_DcbRuntimeReset();
    }
    /* T.03e: unchanged retail preframe and $C26F owners, four waves.
     * First-wave removal models the aftermath of killing all ten;
     * later waves replace survivors via the original typed owner. */
    {
        static const unsigned delay[4]={640u,320u,160u,160u};
        RastanSessionState stall={0};
        RastanSessionHooks hooks={0};
        RastanSessionPestWaveBinding binding={0};
        RastanPestWaveScratch scratch={0};
        RastanPestWaveResult wave={0};
        RastanPestSchedulerContext pest={0};
        stall.dpB6=224u;stall.dpB8=640u;
        stall.world2E81=1000u;stall.dpBC=1000u;
        binding.viewX=900u;binding.viewY=64u;
        binding.scratch=&scratch;binding.resultOut=&wave;
        hooks.pestWaveBinding=&binding;
        Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
        for(unsigned n=0u;n<4u;++n) {
            for(unsigned tick=1u;tick<=delay[n];++tick) {
                memset(&wave,0,sizeof(wave));
                Rastan_SessionPreFrame(&stall,&hooks);
                CHECK(wave.spawnAttempts==(tick==delay[n]?10u:0u));
            }
            CHECK(wave.spawned==10u && wave.removedExisting==(n>=2u?10u:0u));
            CHECK(stall.dpB4==0u && stall.dpBC==1000u);
            CHECK(stall.dpBA==(n==0u?1u:2u));
            CHECK(stall.dpB8==(n==0u?320u:160u) && stall.dpB6==(n==0u?112u:56u));
            CHECK(Rastan_DcbRawCounter6C()==11u && live_dcb_count()==11u);
            unsigned normalized=0u;
            for(unsigned slot=1u;slot<Rastan_DcbHighWaterCount();++slot) {
                RastanDcbIndex d=(RastanDcbIndex)(slot*2u);
                RastanDcbView v=Rastan_DcbRead(d);
                if(v.type!=0x5Eu)continue;
                CHECK(v.xtra3==0x1Au);
                CHECK(Rastan_PestScheduledStep(d,&pest)==RAST_PEST_SCHEDULED_UPDATED);
                v=Rastan_DcbRead(d);
                CHECK(v.xtra3==0x18u);++normalized;
                if(n==0u) {
                    Rastan_DcbFree(d);Rastan_DcbRawCounter6CDecrement();
                }
            }
            CHECK(normalized==10u);
            CHECK(Rastan_DcbRawCounter6C()==(n==0u?1u:11u));
            CHECK(Rastan_PestRandomSpeedMagnitudeMasked(0xFFFFu,
                Rastan_PestVariant18Mask(stall.dpBA))==(n==0u?3u:5u));
        }
        /* Movement exactly at the final threshold wins over wave admission. */
        stall.dpB4=159u;stall.world2E81=1056u;memset(&wave,0,sizeof(wave));
        Rastan_SessionPreFrame(&stall,&hooks);
        CHECK(wave.spawnAttempts==0u && stall.dpB4==0u &&
              stall.dpBC==1056u && stall.dpBA==2u && stall.dpB8==160u);
    }
    Rastan_DcbRuntimeReset();
    /* T.03b: all eleven released scripted rock sequences must retire
     * their DCB and the raw population word together. No original files,
     * injected gameplay state, or renderer is needed for this owner test. */
    for(unsigned script=0u;script<=0x14u;script+=2u) {
        RastanScheduledCollisionContext context={0};
        RastanDcbIndex rock;RastanDcbView v;
        Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
        rock=Rastan_DcbAlloc(0x14u,0,0);
        CHECK(rock!=RASTAN_DCB_INVALID_INDEX);
        v=Rastan_DcbRead(rock);v.action1=(uint16_t)script;Rastan_DcbWrite(rock,&v);
        CHECK(Rastan_DcbRawCounter6C()==2u);
        for(unsigned step=0u;step<512u && (int16_t)Rastan_DcbRead(rock).type>=0;++step) {
            CHECK(Rastan_ScheduledHazardStep(rock,&context)!=RAST_SCHEDULED_UNSUPPORTED);
            CHECK(Rastan_DcbRawCounter6C()==live_dcb_count());
        }
        CHECK((int16_t)Rastan_DcbRead(rock).type<0);
        CHECK(Rastan_DcbRawCounter6C()==1u);
        CHECK(Rastan_ScheduledHazardStep(rock,&context)==RAST_SCHEDULED_UNSUPPORTED);
        CHECK(Rastan_DcbRawCounter6C()==1u);
    }
    {
        RastanScheduledCollisionContext context={0};
        RastanDcbIndex ice;RastanDcbView v;
        Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
        ice=Rastan_DcbAlloc(0x78u,0,0x0378);
        CHECK(ice!=RASTAN_DCB_INVALID_INDEX);
        v=Rastan_DcbRead(ice);v.action1=2u;Rastan_DcbWrite(ice,&v);
        for(unsigned step=0u;step<6u;++step) {
            CHECK(Rastan_ScheduledHazardStep(ice,&context)!=RAST_SCHEDULED_UNSUPPORTED);
            CHECK(Rastan_DcbRawCounter6C()==live_dcb_count());
        }
        CHECK((int16_t)Rastan_DcbRead(ice).type<0);
        CHECK(Rastan_DcbRawCounter6C()==1u);
        CHECK(Rastan_ScheduledHazardStep(ice,&context)==RAST_SCHEDULED_UNSUPPORTED);
        CHECK(Rastan_DcbRawCounter6C()==1u);
    }
    Rastan_DcbRuntimeReset();
    for(unsigned face=0u;face<2u;++face)for(unsigned weapon=0u;weapon<4u;++weapon)
        for(unsigned step=0u;step<=14u;step+=2u) {
            RastanPlayerAttackGeometryPlan attack;
            CHECK(Rastan_PlayerPlanNormalAttackGeometry((RastanPlayerWeapon)weapon,
                0u,(uint16_t)step,(uint8_t)face,100u,100u,&attack));
            /* The hotspot must use the side of the authored box farther from
             * Rastan's position, not the near edge that leaves it on his body. */
            int leftDistance=abs((int16_t)(attack.left-100u));
            int rightDistance=abs((int16_t)(attack.right-100u));
            CHECK(attack.sparkX==(leftDistance>rightDistance?attack.left:attack.right));
            CHECK(attack.sparkY==(uint16_t)(attack.top+(weapon==3u?5u:0u)));
        }
    /* T.13b: $9AD8 raw Action1 selector and unsigned $3FC1 edge tests.
     * No invented immunity or symmetric AABB convention. */
    {
        static const uint16_t positions[][2]={{100u,100u},{0u,0u},{0xFFFFu,0xFFFFu},
            {4u,14u},{0xFFFDu,0xFFF0u}};
        for(unsigned action=0u;action<=0x20u;++action) {
            for(unsigned i=0u;i<sizeof(positions)/sizeof(positions[0]);++i) {
                const uint16_t x=positions[i][0],y=positions[i][1];
                const bool crouch=action==6u;
                RastanRect16 r=Rastan_PlayerBodyRect((uint16_t)action,x,y);
                CHECK(r.left==(uint16_t)(x-(crouch?6u:4u)));
                CHECK(r.right==(uint16_t)(x+(crouch?4u:3u)));
                CHECK(r.top==(uint16_t)(y-(crouch?0u:14u)));
                CHECK(r.bottom==(uint16_t)(y+23u));
            }
            {
                RastanCollisionInput in={0};
                RastanCollisionActions actions;
                RastanCollisionBodyRecord body={100u,100u,0,1,0,1,0,4};
                in.playerAction1=(uint16_t)action;in.playerX=100u;in.playerY=100u;
                in.targetType=2u;in.targetTimer=0xFFFFu;
                const bool suppressed=action>=0x14u && action<0x19u;
                CHECK(Rastan_EvaluateCollision(&body,&g_rastanDisabledSecondaryCollision,
                    &in,&actions)==(suppressed?0u:0x2000u));
                CHECK(actions.requestChannel0EDamage==!suppressed);
            }
        }
        for(unsigned crouch=0u;crouch<2u;++crouch) {
            RastanCollisionInput in={0};
            RastanCollisionActions actions;
            in.playerAction1=(uint16_t)(crouch?6u:0u);
            in.playerX=100u;in.playerY=100u;in.targetType=2u;in.targetTimer=0xFFFFu;
            const int16_t l=(int16_t)(crouch?-6:-4),r=(int16_t)(crouch?4:3);
            const int16_t t=(int16_t)(crouch?0:-14);
            const RastanCollisionBodyRecord edges[]={
                {100u,100u,(int16_t)(l-1),l,0,1,0,4},
                {100u,100u,r,(int16_t)(r+1),0,1,0,4},
                {100u,100u,0,1,(int16_t)(t-1),t,0,4},
                {100u,100u,0,1,23,24,0,4}};
            for(unsigned i=0u;i<4u;++i) {
                CHECK(Rastan_EvaluateCollision(&edges[i],&g_rastanDisabledSecondaryCollision,
                    &in,&actions)==((i%2u)==0u?0x2000u:0u));
                CHECK(actions.requestChannel0EDamage==((i%2u)==0u));
            }
        }
    }
    /* T.13c: passive ascending attack, original chained SBC at $82B1/$82B5. */
    {
        static const uint16_t y[]={0u,12u,13u,100u,65535u};
        static const uint16_t top[]={0xFFDAu,0xFFE6u,0xFFE8u,63u,0xFFDAu};
        for(unsigned w=0u;w<4u;++w)for(unsigned face=0u;face<2u;++face)
        for(unsigned act=0x0Au;act<=0x0Eu;act+=4u)for(unsigned i=0u;i<5u;++i) {
            RastanPlayerAttackGeometryPlan a;
            CHECK(Rastan_PlayerPlanIdleWeaponGeometry(
                (RastanPlayerWeapon)w,(uint16_t)act,0u,(uint8_t)face,100u,y[i],&a));
            CHECK(a.meleeEnabled && a.damage==3u && a.writeMask==RAST_PLAYER_GEOM_WRITE_ALL);
            CHECK(a.drawY==(uint16_t)(y[i]-13u));
            CHECK(a.top==top[i] && a.sparkY==top[i] && a.bottom==y[i]);
        }
    }
    /* T.13d.1: original $401A bypasses secondary, not player offense. */
    {
        RastanCollisionBodyRecord body={100u,100u,-2,3,-15,20,8u,4u};
        const RastanCollisionSecondaryRecord secondary={-3,3,-6,-3,5,-2};
        RastanCollisionInput in={0};
        RastanCollisionActions a;
        in.playerX=100u;in.playerY=100u;in.targetType=2u;
        in.meleeRect=(RastanRect16){90u,110u,80u,130u};
        in.meleeDamage=3u;in.targetTimer=0xFFFFu;
        CHECK(Rastan_EvaluateCollision(&body,&secondary,&in,&a)==0xA003u);
        CHECK(a.requestChannel0EDamage && a.channel0EDamage==4u);
        CHECK(!a.requestChannel0CDamage && a.spawnTargetHitSpark && a.setTargetTimer);
        /* Rejected melee still cannot reopen secondary after primary. */
        in.targetTimer=0u;
        CHECK(Rastan_EvaluateCollision(&body,&secondary,&in,&a)==0x2000u);
        CHECK(a.requestChannel0EDamage && !a.requestChannel0CDamage && !a.spawnTargetHitSpark);
        /* Zero primary damage preserves the secondary call and both overlap bits. */
        body.channel0EDamage=0u;in.targetTimer=0xFFFFu;
        CHECK(Rastan_EvaluateCollision(&body,&secondary,&in,&a)==0xE003u);
        CHECK(!a.requestChannel0EDamage && a.requestChannel0CDamage && a.channel0CDamage==8u);
        CHECK(a.channel0CImpactX==105u && a.channel0CImpactY==98u && a.spawnTargetHitSpark);
        /* Primary misses; secondary is still eligible even with nonzero +0E. */
        body.channel0EDamage=4u;body.bodyLeft=20;body.bodyRight=25;
        in.targetTimer=0xFFFFu;
        CHECK(Rastan_EvaluateCollision(&body,&secondary,&in,&a)==0x4000u);
        CHECK(!a.requestChannel0EDamage && a.requestChannel0CDamage && !a.spawnTargetHitSpark);
        /* Original secondary service is called even with a zero +0C word. */
        body.channel0CDamage=0u;
        CHECK(Rastan_EvaluateCollision(&body,&secondary,&in,&a)==0x4000u);
        CHECK(a.requestChannel0CDamage && a.channel0CDamage==0u);
    }
    for(unsigned face=0u;face<2u;++face) {
        RastanCollisionInput in={0};
        RastanDcbView enemy={0};
        RastanGroundWarriorCollisionOutcome out;
        in.playerX=100u;in.playerY=100u;
        in.meleeRect=(RastanRect16){90u,110u,80u,130u};in.meleeDamage=3u;
        enemy.type=2u;enemy.x=100;enemy.y=100;enemy.timer=0xFFFFu;
        enemy.face=(uint16_t)(face?0x8000u:0u);
        /* Authored active phase 3 intersects body and secondary for either face. */
        out=Rastan_GroundWarriorEvaluateCollision(&enemy,true,3u,&in);
        CHECK(out.killed && out.resultWord==0xA003u);
        CHECK(out.actions.requestChannel0EDamage && !out.actions.requestChannel0CDamage);
        CHECK(out.actions.spawnTargetHitSpark);
        /* Sword warrior has zero body damage, so its secondary must survive. */
        enemy.type=0x1Eu;
        out=Rastan_GroundWarriorEvaluateCollision(&enemy,true,3u,&in);
        CHECK(out.killed && out.resultWord==0xE003u);
        CHECK(!out.actions.requestChannel0EDamage && out.actions.requestChannel0CDamage);
        CHECK(out.actions.channel0CDamage==8u && out.actions.spawnTargetHitSpark);
    }
    /* T.13d.2: offensive return contract and compact projectile ordering. */
    {
        const RastanCollisionBodyRecord body={100u,100u,-2,3,-2,3,0,0};
        RastanCollisionInput in={0};RastanCollisionActions a;
        RastanFireSwordSnapshotState snap;
        RastanDcbIndex low,high;
        Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
        low=Rastan_DcbAlloc(0x10u,100,100);high=Rastan_DcbAlloc(0x10u,100,100);
        CHECK(low!=RASTAN_DCB_INVALID_INDEX && high!=RASTAN_DCB_INVALID_INDEX && low<high);
        CHECK(Rastan_FireSwordSnapshotBuild(&snap)==RASTAN_FIRE_SNAPSHOT_OK);
        CHECK(snap.entryCount==2u && snap.entry[0].dcb==high && snap.entry[1].dcb==low);
        in.playerX=200u;in.playerY=200u;in.targetType=2u;in.targetTimer=0xFFFFu;
        in.fireSwordSnapshotState=&snap;
        in.meleeRect=(RastanRect16){90u,110u,90u,110u};
        in.meleeDamage=0x1003u;in.meleeSparkX=101u;in.meleeSparkY=102u;
        CHECK(Rastan_EvaluateCollision(&body,&g_rastanDisabledSecondaryCollision,&in,&a)==0x9003u);
        CHECK(a.setTargetTimer && a.targetTimer==3u && a.spawnTargetHitSpark &&
              a.targetHitSparkX==101u && a.targetHitSparkY==102u && !a.fireProjectileConsumed);
        CHECK(Rastan_EvaluateCollision(&body,&g_rastanDisabledSecondaryCollision,&in,&a)==0u);
        CHECK(!a.fireProjectileConsumed && !a.spawnTargetHitSpark);
        in.rodBroadcastType=2u;
        CHECK(Rastan_EvaluateCollision(&body,&g_rastanDisabledSecondaryCollision,&in,&a)==0x8064u);
        CHECK(!a.setTargetTimer && !a.fireProjectileConsumed && !a.spawnTargetHitSpark);
        in.rodBroadcastType=0u;in.meleeRect=(RastanRect16){0x8000u,0x8000u,0u,0u};
        in.targetTimer=0xFFFFu;in.targetType=0x5Cu;
        CHECK(Rastan_EvaluateCollision(&body,&g_rastanDisabledSecondaryCollision,&in,&a)==0u);
        CHECK(!a.fireProjectileConsumed);
        in.targetType=2u;
        CHECK(Rastan_EvaluateCollision(&body,&g_rastanDisabledSecondaryCollision,&in,&a)==0x8106u);
        CHECK(a.fireProjectileConsumed && a.fireProjectileIndex==1u && !a.setTargetTimer &&
              in.targetTimer==0xFFFFu && a.spawnTargetHitSpark &&
              a.targetHitSparkX==100u && a.targetHitSparkY==100u);
        CHECK(Rastan_DcbRead(low).xtra4==0x28u && Rastan_DcbRead(high).xtra4==0u);
        /* Snapshot deliberately retains the same entry for a later same-frame query. */
        CHECK(Rastan_EvaluateCollision(&body,&g_rastanDisabledSecondaryCollision,&in,&a)==0x8106u);
        CHECK(a.fireProjectileIndex==1u && Rastan_DcbRead(high).xtra4==0u);
        Rastan_DcbRuntimeReset();
    }
    /* D18: native BIT #0100 / BNE, AND #00FF / BNE for every raw word. */
    for(uint32_t w=0u;w<65536u;++w)
        CHECK(!!Rastan_WeaponPickupAcceptsCollision((uint16_t)w)==
            ((w&0x0100u)==0u && (w&0x00FFu)!=0u));
    /* All three actual weapon owners: a projectile consumes its hit and
     * requests a spark, but no collection side effects. A subsequent melee
     * hit still performs the normal collection transaction. */
    for(unsigned family=0u;family<3u;++family) {
        static const uint16_t types[]={0x0Cu,0x16u,0x0Eu};
        Rastan_DcbRuntimeReset();Rastan_DcbRuntimeInitPlayerBase();
        RastanDcbIndex pickup=Rastan_DcbAlloc(types[family],100,100);
        RastanDcbIndex fire=Rastan_DcbAlloc(0x10u,100,100);
        CHECK(pickup!=RASTAN_DCB_INVALID_INDEX && fire!=RASTAN_DCB_INVALID_INDEX);
        RastanDcbView v=Rastan_DcbRead(pickup);v.timer=0xFFFFu;Rastan_DcbWrite(pickup,&v);
        /* Horizontal mode0 at Y=100 lies exactly on pickup top=100
         * and fails top<projectile.bottom. Use the actual downward mode4
         * to exercise an admitted hit, not a boundary miss. */
        v=Rastan_DcbRead(fire);v.xtra2=4u;Rastan_DcbWrite(fire,&v);
        RastanFireSwordSnapshotState snap;
        CHECK(Rastan_FireSwordSnapshotBuild(&snap)==RASTAN_FIRE_SNAPSHOT_OK);
        CHECK(snap.entryCount==1u && snap.entry[0].dcb==fire);
        PickupGateCapture f={0};
        f.input.playerX=200u;f.input.playerY=200u;
        f.input.meleeRect=(RastanRect16){0x8000u,0x8000u,0u,0u};
        f.input.fireSwordSnapshotState=&snap;
        RastanWeaponPickupSchedulerContext c={0};
        c.prepareCollisionInput=pickup_gate_input;c.collisionInputUser=&f;
        c.consumeCollisionResult=pickup_gate_result;c.collisionResultUser=&f;
        c.setWeaponSelector=pickup_gate_weapon;c.weaponSelectorUser=&f;
        c.setSpecialWeaponDuration=pickup_gate_duration;c.durationUser=&f;
        c.awardScore=pickup_gate_score;c.scoreUser=&f;
        c.persistentOr45F1=pickup_gate_persistent;c.persistentUser=&f;
        c.setFireSwordPackedState=pickup_gate_packed;c.fireSwordPackedStateUser=&f;
        const uint16_t population=Rastan_DcbRawCounter6C();
        CHECK(Rastan_WeaponPickupScheduledStep(pickup,&c)==RAST_WEAPON_PICKUP_SCHEDULED_UPDATED);
        v=Rastan_DcbRead(pickup);
        CHECK(v.type==types[family] && v.step1==2u && v.timer==0xFFFFu &&
              v.x==100 && v.y==100 && Rastan_DcbRawCounter6C()==population);
        CHECK(f.queries==1u && f.word==0x8106u && f.actions.fireProjectileConsumed &&
              f.actions.fireProjectileDcb==fire && f.actions.spawnTargetHitSpark &&
              Rastan_DcbRead(fire).xtra4==0x28u && snap.entryCount==1u);
        CHECK(f.weaponCalls==0u && f.durationCalls==0u && f.scoreCalls==0u &&
              f.persistentCalls==0u && f.packedCalls==0u);
        f.input.fireSwordSnapshotState=NULL;
        f.input.meleeRect=(RastanRect16){90u,110u,90u,110u};
        f.input.meleeDamage=3u;
        CHECK(Rastan_WeaponPickupScheduledStep(pickup,&c)==RAST_WEAPON_PICKUP_SCHEDULED_COLLECTED);
        CHECK(f.queries==2u && f.word==0x8003u && f.weaponCalls==1u &&
              f.weapon==family+1u && f.durationCalls==1u && f.scoreCalls==1u &&
              f.reward==family+2u && f.persistentCalls==(family==2u?0u:4u) &&
              f.packedCalls==(family==2u?1u:0u));
        CHECK(Rastan_DcbRead(pickup).type==0xFFFFu && Rastan_DcbRawCounter6C()==population-1u);
        Rastan_DcbRuntimeReset();
    }
    /* T.13e: original channel-specific use count and saturating life subtraction. */
    {
        static const uint16_t rawUses[]={0u,1u,2u,9u,0x8000u,0xFFFFu};
        static const uint16_t damages[]={0u,1u,3u,4u,8u,12u,48u,0xFFFFu};
        static const uint16_t lives[]={0u,1u,4u,8u,48u,0xFFFFu};
        for(unsigned mode=0u;mode<3u;++mode)for(unsigned ch=0u;ch<2u;++ch)
        for(unsigned u=0u;u<sizeof(rawUses)/sizeof(rawUses[0]);++u)
        for(unsigned d=0u;d<sizeof(damages)/sizeof(damages[0]);++d) {
            const bool protects=(int16_t)rawUses[u]>=0 &&
                (ch==RAST_DAMAGE_CHANNEL_0C?mode!=1u:mode!=0u);
            const bool expires=protects && rawUses[u]==1u;
            const uint16_t expectedUses=expires?0xFFFFu:
                (uint16_t)(rawUses[u]-(protects?1u:0u));
            const uint16_t damage=protects?(uint16_t)(damages[d]>>1u):damages[d];
            RastanDefenseResult def=Rastan_ApplyDefense(
                (RastanDefenseMode)mode,(int16_t)rawUses[u],
                (RastanIncomingDamageChannel)ch,damages[d]);
            CHECK(def.damage==damage && (uint16_t)def.usesRemaining==expectedUses &&
                  def.protectedHit==(uint16_t)protects && def.expired==(uint16_t)expires);
            for(unsigned i=0u;i<sizeof(lives)/sizeof(lives[0]);++i)
                CHECK(Rastan_ApplyPlayerDamage(lives[i],damage)==
                    (lives[i]>damage?(uint16_t)(lives[i]-damage):0u));
        }
        static const uint32_t scores[]={0u,999u,1000u,2999u,3000u,5999u,6000u,9999u,10000u,65535u,65536u};
        static const uint16_t uses[]={5u,5u,6u,6u,7u,7u,8u,8u,9u,9u,9u};
        for(unsigned i=0u;i<sizeof(scores)/sizeof(scores[0]);++i) {
            CHECK(Rastan_DefenseUsesForScore(scores[i])==uses[i]);
            CHECK(Rastan_TimedItemDurationForScore(scores[i])==(uint16_t)(150u+75u*(uses[i]-5u)));
        }
    }
    /* T.13a characterization of the documented resident $3FC1 ordering.
     * Actual attack geometry and green warrior evaluator, not invented hitboxes.
     * A sword-only overlap must not hurt Rastan; simultaneous body and sword
     * overlap may return both requests. This is not a fresh binary proof. */
    for(unsigned down=0u;down<2u;++down)for(unsigned face=0u;face<2u;++face) {
        RastanPlayerAttackGeometryPlan attack;
        RastanCollisionInput in={0};
        RastanDcbView enemy={0};
        RastanGroundWarriorCollisionOutcome out;
        const uint16_t action=(uint16_t)(down?0x0Cu:0u);
        CHECK(down?Rastan_PlayerPlanDownAttackGeometry(
            (RastanPlayerWeapon)0,2u,0u,(uint8_t)face,100u,100u,&attack):
            Rastan_PlayerPlanNormalAttackGeometry(
            (RastanPlayerWeapon)0,action,6u,(uint8_t)face,100u,100u,&attack));
        CHECK(attack.meleeEnabled && attack.damage==(down?6u:3u));
        in.playerAction1=action;in.playerX=100u;in.playerY=100u;
        in.meleeRect=(RastanRect16){attack.left,attack.right,attack.top,attack.bottom};
        in.meleeDamage=attack.damage;in.meleeSparkX=attack.sparkX;in.meleeSparkY=attack.sparkY;
        enemy.type=2u;enemy.timer=0xFFFFu;
        enemy.x=(int16_t)(down?100:(face?118:82));
        enemy.y=(int16_t)(down?140:100);
        out=Rastan_GroundWarriorEvaluateCollision(&enemy,false,0u,&in);
        CHECK(out.killed && out.resultWord==(uint16_t)(0x8000u|attack.damage));
        CHECK(!out.actions.requestChannel0EDamage && !out.actions.requestChannel0CDamage);
        CHECK(out.actions.setTargetTimer && out.actions.spawnTargetHitSpark);
        /* Move the target just into the original player body rectangle. */
        enemy.x=(int16_t)(down?100:(face?104:97));
        enemy.y=(int16_t)(down?137:100);
        out=Rastan_GroundWarriorEvaluateCollision(&enemy,false,0u,&in);
        CHECK(out.killed && out.resultWord==(uint16_t)(0xA000u|attack.damage));
        CHECK(out.actions.requestChannel0EDamage && out.actions.channel0EDamage==4u);
        CHECK(!out.actions.requestChannel0CDamage && out.actions.spawnTargetHitSpark);
        /* Re-hit rejection must not suppress the independent body overlap. */
        enemy.timer=0u;
        out=Rastan_GroundWarriorEvaluateCollision(&enemy,false,0u,&in);
        CHECK(!out.killed && out.resultWord==0x2000u);
        CHECK(out.actions.requestChannel0EDamage && !out.actions.spawnTargetHitSpark);
    }
    for(unsigned action=0x1Au;action<=0x1Cu;action+=2u)for(unsigned face=0u;face<2u;++face)for(unsigned step=0u;step<=12u;step+=2u) {
        RastanPlayerRetailRenderInput in={(uint16_t)action,2u,0u,(uint16_t)step,(uint16_t)(face*0x8000u),72u,112u};
        RastanPlayerRetailRenderResult plan=Rastan_PlayerRetailRenderPlan(&in);
        CHECK(plan.drawCount==3u && plan.draws[0].shapeWord==(uint16_t)(0x26u|in.face));
    }

    {
        RastanTerrainMemory terrain={jump_clearance_fixture,NULL};
        RastanTerrainProbeSetup old={128,128,-14,25,-4,3};
        CHECK(Rastan_TerrainPrimitive36F9WithX(&old,0,2,&terrain)==0u);
        for(unsigned high=0u;high<2u;++high)for(unsigned left=0u;left<2u;++left) {
            RastanPlayerJumpKernelInput in={(uint16_t)(high?14u:10u),0u,128u,128u,(int16_t)(left?(high?-2:-4):(high?2:4))};
            RastanPlayerJumpKernelResult out=Rastan_PlayerJumpKernel(&in,&terrain);
            CHECK(out.appliedDeltaY==(high?-15:-11));
            CHECK(out.appliedDeltaX==0 && out.posX==128u);
        }
    }
    {
        RastanShapeMaskState mask;
        Rastan_ShapeMaskStateInit(&mask);
        for(unsigned key=0u;key<16u;++key) {
            Rastan_ShapeMaskStatePrepare(&mask,(uint8_t)(key*17u));
            for(unsigned v=0u;v<256u;++v) {
                unsigned expected=((v&15u)==key?15u:0u)|((v>>4u)==key?240u:0u);
                CHECK(mask.maskTable[v]==expected);
                CHECK(mask.pixelTable[v]==(v&~expected));
            }
        }
    }
    {
        RastanPlayerMoveState player;RastanPlayerMoveInputSample input;
        DemoRngFixture rng={{31u,0xE000u},0u};uint16_t request=0u;
        memset(&player,0,sizeof(player));player.action1=8u;
        Rastan_AttractControlSample(&player,NULL,demo_rng_fixture,&rng,false,1u,&request,&input);
        CHECK(rng.calls==2u && input.paddleHorizontal==0x5Fu && input.paddleVertical==31u && input.buttonStatus==0u);
        rng.word[1]=0u;
        Rastan_AttractControlSample(&player,NULL,demo_rng_fixture,&rng,false,0x578u,&request,&input);
        CHECK(input.paddleVertical==0x30u && input.buttonStatus==0x8000u && request==1u);
        player.action1=0x1Au;request=0u;
        Rastan_AttractControlSample(&player,NULL,demo_rng_fixture,&rng,true,0x578u,&request,&input);
        CHECK(input.paddleVertical==0u && input.buttonStatus==0xC000u && request==0u);
    }
    CHECK(CeimGS_GameStartOriginal(game,read_resource,&reader,&error)==CEIMGS_GAME_RESOURCE_FAILED);
    CHECK(error.status==CEIMGS_RESOURCE_READ_FAILED);
    CHECK(strcmp(error.path,"RASTAN.SYSTEM")==0 && reader.calls==1u);
    CHECK(game->resources==NULL && CeimGS_GameVisibleE1(game)==NULL);
    CeimGS_GameShutdown(game);
    CeimGS_GameShutdown(game);
    if(argc==2) {
        reader.root=argv[1];reader.calls=0u;
        CHECK(CeimGS_GameStartOriginal(game,read_resource,&reader,&error)==CEIMGS_GAME_OK);
        CHECK(error.status==CEIMGS_RESOURCE_OK && error.path==NULL);
        CHECK(reader.calls==19u);
        /* Original phase descriptors: 2A is wide; 2B/2C share the tall
         * RND2C terrain with distinct actor overlays and shape directories. */
        for(unsigned phase=3u;phase<=5u;++phase) {
            CHECK(CeimGS_LoadPhase(game->resources,(uint8_t)phase));
            CHECK(game->resources->stage.phase==phase);
            CHECK(game->resources->stage.widthCells==(phase==3u?256u:64u));
            CHECK(game->resources->stage.heightCells==(phase==3u?16u:64u));
            CHECK(game->resources->stage.cellCount==4096u);
        }
        /* Retail 4B and 4C are differently sized authored maps; phase 11
         * also loads its filename-table extra and boss overlay. */
        for(unsigned phase=10u;phase<=11u;++phase) {
            const uint16_t width=(uint16_t)(phase==10u?80u:18u);
            const uint16_t height=(uint16_t)(phase==10u?30u:16u);
            CHECK(CeimGS_LoadPhase(game->resources,(uint8_t)phase));
            CHECK(game->resources->stage.phase==phase);
            CHECK(game->resources->stage.widthCells==width);
            CHECK(game->resources->stage.heightCells==height);
            CHECK(game->resources->stage.cellCount==(size_t)width*height);
        }
        CHECK(CeimGS_LoadPhase(game->resources,0u));

        CHECK(game->resources->stage.cellCount==4096u);
        CHECK(game->resources->residentShapeCount==153u);
        CHECK(CeimGS_RequireShape(game->resources,0x060Cu));
        /* Released Chimera selector $0600 has an all-zero facing record.
         * Its empty frame must remain executable when requested as $8600. */
        CHECK(CeimGS_RequireShape(game->resources,0x8600u));
        CHECK(CeimGS_RequireShapeGroup(game->resources,4u));
        CHECK(game->resources->shapeTables.groupBase[4]>=153u);
        CHECK(game->resources->shapeTables.leftValid[6]!=0u);
        CHECK(game->resources->shapeTables.rightValid[6]!=0u);
        printf("Retail startup: stage=%ux%u; resident shapes=%u; code span=%u bytes\n",
            game->resources->stage.widthCells,game->resources->stage.heightCells,
            game->resources->residentShapeCount,
            (unsigned)(game->resources->nextShapeCode-game->resources->shapeCode.baseAddress));
        /* Actual production frontend, original resources and generated icon
         * drawing; no gameplay session exists during this complete idle cycle. */
        {
            uint8_t scoreboard[3840];
            CeimGSMusic *titleMusic=calloc(1u,sizeof(*titleMusic));
            int16_t pcm[1024];unsigned nonzero=0u;
            CHECK(titleMusic!=NULL);CeimGS_MusicInitTitle(titleMusic,game->resources);
            CHECK(titleMusic->sampledAccepted==1u && titleMusic->session==NULL);
            for(unsigned i=0;i<64u;++i) {
                CeimGS_MusicRender(titleMusic,pcm,1024u);
                for(unsigned j=0;j<1024u;++j)if(pcm[j]!=0)++nonzero;
            }
            printf("Title bang: nonzero samples=%u chunks=%u error=%u\n",nonzero,titleMusic->sampledChunks,titleMusic->error);
            CHECK(nonzero>0u && titleMusic->sampledChunks>0u && titleMusic->error==0u);
            free(titleMusic);
            CHECK(CeimGS_AttractTick(game,4999u));CHECK(game->attract.scene==RASTAN_ATTRACT_TITLE);
            CHECK(CeimGS_AttractTick(game,1u));CHECK(game->attract.scene==RASTAN_ATTRACT_STORY);
            CHECK((unsigned)(game->attract.screen[0x60u]|((unsigned)game->attract.screen[0x61u]<<8u))==Rastan_HighScoreFirstPlaceLo(&game->highScores));
            capture_frame(game,"story");CHECK(game->session==NULL && game->play==NULL);
            CHECK(CeimGS_AttractTick(game,5000u));CHECK(game->attract.scene==RASTAN_ATTRACT_SCORES);
            capture_frame(game,"scores");
            CHECK(CeimGS_AttractTick(game,5000u));CHECK(game->attract.scene==RASTAN_ATTRACT_EQUIPMENT);
            for(unsigned i=0u;i<32u;++i) {
                uint8_t expected=game->resources->resident02[0x21CBu+i];
                if(i==4u)expected=0xF0u;
                if(i==5u)expected=0x0Fu;
                CHECK(game->visibleE1[0x9E20u+i]==expected);
            }
            capture_frame(game,"equipment");
            memcpy(scoreboard,game->visibleE1+0x2000u,sizeof(scoreboard));
            for(unsigned y=24u;y<184u;++y)for(unsigned x=16u;x<36u;++x)
                CHECK(game->attract.screen[0x2000u+y*160u+x]==0u);
            CHECK(CeimGS_AttractTick(game,4999u));CHECK(game->attract.scrollPixels==0u);
            for(unsigned i=0;i<360u;++i) {
                CHECK(CeimGS_AttractTick(game,34u));
                CHECK(memcmp(scoreboard,game->visibleE1+0x2000u,sizeof(scoreboard))==0);
                CHECK(memcmp(scoreboard,game->attract.screen+0x2000u,sizeof(scoreboard))==0);
                /* Icon restore must leave no sprite pixels in the clean text
                 * page; subsequent scrolls must not turn them into trails. */
                for(unsigned y=24u;y<184u;++y)for(unsigned x=16u;x<36u;++x)
                    CHECK(game->attract.screen[0x2000u+y*160u+x]==0u);
                if(i==100u)capture_frame(game,"equipment-scroll");
                if(i==250u)capture_frame(game,"equipment-late");
            }
            CHECK(game->attract.scrollPixels==360u);
            CHECK(CeimGS_AttractTick(game,34u));CHECK(game->attract.scene==RASTAN_ATTRACT_THRONE);
            capture_frame(game,"input-menu-keyboard");
            {
                uint8_t keyboard[65536];memcpy(keyboard,game->visibleE1,sizeof(keyboard));
                CHECK(CeimGS_GameMenuKey(game,0xCAu)==CEIMGS_GAME_OK);
                CHECK(game->frontend.inputDeviceOffset==RAST_FRONTEND_INPUT_JOYSTICK);
                CHECK(game->attract.scene==RASTAN_ATTRACT_THRONE);
                CHECK(memcmp(keyboard,game->visibleE1,sizeof(keyboard))!=0);
                capture_frame(game,"input-menu-joystick");
                CHECK(CeimGS_GameMenuKey(game,0xCBu)==CEIMGS_GAME_OK);
                CHECK(memcmp(keyboard,game->visibleE1,sizeof(keyboard))==0);
                CHECK(CeimGS_AttractTick(game,4999u));CHECK(game->attract.scene==RASTAN_ATTRACT_THRONE);
                CHECK(CeimGS_AttractTick(game,1u));CHECK(game->attract.scene==RASTAN_ATTRACT_DEMO);
            }
            {
                const RastanRngReadTimeHex clock={0x1234u,0x7E10u,0x091Bu,3u};
                RastanHighScoreBlock saved=game->highScores;
                CeimGS_GameSetGameplayEnhanced(game,1u);
                CHECK(CeimGS_GameBeginDemo(game,&clock)==CEIMGS_GAME_OK);
                CHECK(game->play->gameplayMode==CEIMGS_GAMEPLAY_ORIGINAL && game->gameplayEnhanced==1u);
                CHECK(game->demoActive && game->play->demoActive && game->frontend.dpC0==0x7Fu);
                CeimGS_GameSetGameplayEnhanced(game,0u);
                CeimGS_GameSetGameplayEnhanced(game,1u);
                CHECK(game->play->gameplayMode==CEIMGS_GAMEPLAY_ORIGINAL);
                for(unsigned i=0u;i<1500u && game->demoActive;++i) {
                    CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                    if(i==100u)capture_frame(game,"demo");
                }
                CHECK(!game->demoActive && game->sessionEnded && game->attract.scene==RASTAN_ATTRACT_TITLE);
                CHECK(memcmp(&saved,&game->highScores,sizeof(saved))==0 && !game->play->continueState.active);
                CHECK(CeimGS_GameBeginDemo(game,&clock)==CEIMGS_GAME_OK);
                game->play->invulnerable=1u;game->play->engine.frameCounter=0x0577u;
                CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                CHECK(!game->demoActive && game->sessionEnded && game->attract.scene==RASTAN_ATTRACT_TITLE);
                CeimGS_GameSetGameplayEnhanced(game,0u);
            }
            CHECK(memcmp(game->visibleE1+0x2000u,game->titleShadow,32768u)==0);
            CHECK(CeimGS_AttractCoin(game));CHECK(CeimGS_AttractTick(game,30000u));
            CHECK(game->attract.coinInserted && game->attract.scene==RASTAN_ATTRACT_THRONE);
            CHECK(CeimGS_AttractBegin(game));
            puts("Production attract loop, native procedural demo, timeout/death return and coin interruption passed");
        }
        {
            unsigned counts[3]={0},calls=0u;
            RastanTerrainProbeSetup setup={100,16,-15,20,-2,3};
            RastanTerrainProbeOps ops={step_bound_surface,step_bound_clearance,step_bound_clearance,&calls};
            CHECK(Rastan_ClassifyGroundA2C9(0u,&setup,&ops).a==0u);
            CHECK(calls==1u); /* no clearance probe above the top of the map */
            calls=0u;setup.anchorY=48;
            CHECK(Rastan_ClassifyGroundA2C9(0x8000u,&setup,&ops).a==0u);
            CHECK(calls==2u); /* first32px scan allowed, second would underflow */
            for(unsigned run=0u;run<3u;++run) {
                RastanRngReadTimeHex clock={0x1234u,0x7E10u,0x091Bu,3u};
                if(run==2u)clock.mmss=0x1257u;
                CeimGS_GameSetGameplayEnhanced(game,(unsigned)(run==1u));
                CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
                CHECK(game->play->gameplayMode==(run==1u?CEIMGS_GAMEPLAY_ENHANCED:CEIMGS_GAMEPLAY_ORIGINAL));
                /* A hot swap retains the same real play owner and phase.
                 * Return to Original before the deterministic encounter replay. */
                {
                    CeimGSPlay *owner=game->play;
                    const unsigned phase=game->session->newGame.phaseIndex;
                    const uint16_t frame=owner->engine.frameCounter;
                    CeimGS_GameSetGameplayEnhanced(game,1u);
                    CHECK(owner->gameplayMode==CEIMGS_GAMEPLAY_ENHANCED);
                    CeimGS_GameSetGameplayEnhanced(game,0u);
                    CHECK(game->play==owner && owner->gameplayMode==CEIMGS_GAMEPLAY_ORIGINAL);
                    CHECK(game->session->newGame.phaseIndex==phase && owner->engine.frameCounter==frame);
                }
                game->play->invulnerable=1u;
                for(unsigned frame=0u;frame<600u;++frame)
                    CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_ATTACK)==CEIMGS_GAME_OK);
                counts[run]=game->play->encountersSpawned;
                CHECK(Rastan_DcbRawCounter6C()==live_dcb_count());
            }
            CHECK(counts[0]==counts[1] && counts[0]>0u);
            printf("Level1A same-seed replay encounters=%u/%u; alternate clock=%u (600 updates)\n",counts[0],counts[1],counts[2]);
        }
        {
            const RastanRngReadTimeHex clock={0x1234u,0x7E10u,0x091Bu,3u};
            size_t row; unsigned nonzeroHud=0u;
            CHECK(CeimGS_GameMenuKey(game,0xB1u)==CEIMGS_GAME_SESSION_NOT_CONNECTED);
            CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
            {
                uint16_t frame=game->play->engine.frameCounter;
                CHECK(game->play->engine.dpB4==1u && game->play->engine.dpB8==640u);
                CHECK(CeimGS_GameBeginReady(game));capture_frame(game,"ready");
                CHECK(game->play->engine.dpB4==0u && game->play->engine.dpB8==640u);
                CHECK(memcmp(game->visibleE1+0x2000u,game->session->bankE1+0x2000u,24u*160u)==0);
                CHECK(memcmp(game->visibleE1+0x9300u,game->session->bankE1+0x9300u,16u*160u)==0);
                CHECK(game->readyMsRemaining==CEIMGS_READY_MS);
                CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_ATTACK)==CEIMGS_GAME_OK);
                CHECK(game->readyMsRemaining==1500u);
                CeimGS_GameAdvanceReady(game,400u);
                CHECK(game->readyMsRemaining==1100u);
                game->paused=1u;
                CeimGS_GameAdvanceReady(game,5000u);
                CHECK(game->readyMsRemaining==1100u);
                game->paused=0u;
                CeimGS_GameAdvanceReady(game,1099u);
                CHECK(game->readyMsRemaining==1u && game->play->engine.frameCounter==frame);
                CeimGS_GameAdvanceReady(game,1u);
                CHECK(game->play->engine.frameCounter==frame && game->readyMsRemaining==0u);
                CHECK(game->play->engine.dpB4==0u && game->play->engine.dpB8==640u);
                CHECK(memcmp(game->visibleE1,game->session->bankE1,sizeof(game->visibleE1))==0);
            }
            CHECK(game->frontend.nextPc==RAST_FRONTEND_SESSION_PC);
            CHECK(game->session!=NULL && game->session->hudReady);
            CHECK(game->session->memoryErrors==0u);
            CHECK(game->session->newGame.playerHealth==48u);
            CHECK(game->session->newGame.reserveLives==2u && game->session->newGame.credits==6u);
            CHECK(game->session->newGame.phaseAuxState==0u);
            CHECK(game->session->rng.word[0]!=1u);
            /* Audit authored first-stage activation coordinates independently
             * of the dynamic FLG encounter constructors ($3CF2/$3DE7). */
            for(unsigned i=0u;i<35u;++i) {
                const RastanFixedActivationRecordDef *r=&g_rastanFixedActivationRecords[i];
                CHECK(game->play->terrain.readWord24(0x03E17Cu+r->recordOffset,game->play)==r->triggerX);
                CHECK(game->play->terrain.readWord24(0x03E2E1u+r->recordOffset,game->play)==r->triggerY);
                CHECK(game->play->terrain.readWord24(0x03E5ABu+r->recordOffset,game->play)==r->callback);
                CHECK(game->play->terrain.readWord24(0x03E446u+r->recordOffset,game->play)==g_rastanFixedActivationInitialState[i]);
            }
            CHECK(game->play->invulnerable==0u);
            CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_INVULNERABILITY)==CEIMGS_GAME_OK);
            CHECK(game->play->invulnerable==1u);
            {
                const uint16_t saved=game->resources->stage.flgCells[0];
                game->resources->stage.flgCells[0]=0x0301u;
                CHECK(game->play->terrain.readWord24(0x063000u,game->play->terrain.user)==0x0301u);
                CHECK(game->play->playerTerrain.readWord24(0x063000u,game->play->playerTerrain.user)==0x0301u);
                game->resources->stage.flgCells[0]=saved;
            }
            CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_INVULNERABILITY)==CEIMGS_GAME_OK);
            CHECK(game->play->invulnerable==1u);
            CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            CHECK(game->play->invulnerable==1u);
            CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_INVULNERABILITY)==CEIMGS_GAME_OK);
            CHECK(game->play->invulnerable==0u);
            CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            game->play->attackReleaseRequired=1u;
            CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_ATTACK)==CEIMGS_GAME_OK);
            CHECK(game->play->player.action2==0u);
            CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            CHECK(game->play->attackReleaseRequired==0u);
            for(row=0u;row<200u;++row)
                CHECK(game->session->bankE1[0x9D00u+row]==((row>=24u && row<=183u)?1u:0u));
            CHECK(memcmp(game->session->bankE1+0x9E00u,game->resources->resident02+0x06A9u,32u)==0);
            for(row=0x9300u;row<0x9D00u;++row)
                if(game->session->bankE1[row]!=0u)++nonzeroHud;
            CHECK(nonzeroHud>0u);
            /* Expected pixels come from released RASTAN2 $BF16 glyph bytes,
             * independently of the C HUD renderer's embedded glyph table. */
            for(row=0u;row<5u;++row) {
                CHECK(memcmp(game->session->bankE1+0x2000u+186u*160u+137u+row*160u,
                    game->resources->resident03+0xBF16u+2u*15u+row*3u,3u)==0);
                CHECK(memcmp(game->session->bankE1+0x2000u+192u*160u+137u+row*160u,
                    game->resources->resident03+0xBF16u+1u*15u+row*3u,3u)==0);
            }
            /* The first complete native frame must now replace TITLE. */
            CHECK(memcmp(game->visibleE1+0x2000u,game->titleShadow,32768u)!=0);
            printf("Original new game: HP=48, reserves=2, credits=6; HUD bytes=%u; no invalid memory accesses\n",nonzeroHud);
            {
                unsigned frame;int jumped=0,descended=0,landed=0,attacked=0;
                unsigned movingFixedPests=0u;
                CeimGSMusic effects;
                uint16_t firstX=game->play->player.posX;
                CeimGS_MusicInit(&effects,game->session);
                effects.musicMuted=1;
                for(frame=0u;frame<300u;++frame) {
                    uint32_t keys=frame<120u?0u:RASTAN_WIN_KEY_RIGHT;
                    if(frame==80u)keys|=RASTAN_WIN_KEY_ATTACK;
                    if(frame==135u)keys|=RASTAN_WIN_KEY_ACTION;
                    CHECK(CeimGS_GameFrame(game,keys)==CEIMGS_GAME_OK);
                    if(frame==80u)
                        CHECK(effects.waveAccepted>0u && effects.lastWaveA==0x6024u);
                    if(frame==135u)
                        CHECK(effects.waveAccepted>1u && effects.lastWaveA==0x5024u);
                    if(game->play->player.action2!=0u)attacked=1;
                    if(game->play->player.action1==RASTAN_PLAYER_JUMP_UP)jumped=1;
                    if(jumped && game->play->player.action1==RASTAN_PLAYER_JUMP_DOWN)descended=1;
                    if(descended && game->play->player.action1<=RASTAN_PLAYER_WALK)landed=1;
                    /* P.01c.2: observe real first-level fixed bat activation,
                     * not a fabricated position in production. */
                    for(unsigned i=0u;i<game->play->scene.actorCount;++i) {
                        const CeimGSActorPresentationSample *sample=&game->play->scene.actors[i];
                        if(sample->type!=RAST_FLYING_PEST_TYPE ||
                           (sample->entryVariant!=0u && sample->entryVariant!=8u))continue;
                        CHECK(sample->end==sample->first+1u);
                        if(sample->x!=sample->previousX || sample->y!=sample->previousY)
                            ++movingFixedPests;
                    }
                    CHECK(game->play->restore.restoreSp==RAST_RESTORE_SENTINEL_SP);
                }
                CHECK(jumped && descended && landed && attacked);
                CHECK(game->play->pestSteps>0u && movingFixedPests>0u);
                CHECK(game->play->player.posX>firstX && game->play->camera.virtualX>8u);
                CHECK(game->play->camera.virtualY>0u && game->session->memoryErrors==0u);
                CHECK(game->session->waveSoundRequests>=2u);
                printf("Live production: movement/attack/scroll/restore passed; pests=%u frame=%u\n",
                    game->play->pestSteps,game->play->engine.frameCounter);
                puts("Retail jump ($5024) and weapon swing ($6024) requests reached the PCM effect owner");
            }
            /* Original-media combat, then a new session for the authored
             * first breakable. Inputs only: no fixture DCBs or teleports. */
            CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
            {
                unsigned frame;
                for(frame=0u;frame<300u;++frame) {
                    uint32_t keys=frame<120u?0u:RASTAN_WIN_KEY_RIGHT;
                    if(frame==0u)keys|=RASTAN_WIN_KEY_INVULNERABILITY;
                    if(frame==135u)keys|=RASTAN_WIN_KEY_ACTION;
                    if(frame%16u<8u)keys|=RASTAN_WIN_KEY_ATTACK;
                    CHECK(CeimGS_GameFrame(game,keys)==CEIMGS_GAME_OK);
                }
                CHECK(Rastan_DcbActiveCount()==live_dcb_count());
                CHECK(game->play->pestSteps>0u && game->play->enemyKills>0u);
                CHECK(game->play->invulnerable==1u);
                CHECK(game->play->playerHits==0u && game->play->player.life==48u);
                CHECK(game->play->effectsDrawn>0u && game->play->score.score>0u);
                CHECK(game->session->memoryErrors==0u);
                printf("Original pest combat with I invulnerability: kills=%u hits=%u HP=%u score=%u\n",
                    game->play->enemyKills,game->play->playerHits,
                    game->play->player.life,(unsigned)game->play->score.score);
            }
            CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
            for(unsigned family=0u;family<3u;++family) {
                /* D18: actual dispatcher preserves all three distant
                 * pickups, but still marks the projectile and allocates08. */
                static const uint16_t types[]={0x0Cu,0x16u,0x0Eu};
                CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
                RastanDcbIndex pickup=Rastan_DcbAlloc(types[family],0x0200,0x0126);
                RastanDcbIndex fireball=Rastan_DcbAlloc(0x10u,0x0200,0x0126);
                RastanDcbView projectile,pickupView;unsigned collected=game->play->weaponsCollected;
                uint16_t weapon=game->play->player.weaponSelector;
                CHECK(pickup!=RASTAN_DCB_INVALID_INDEX && fireball!=RASTAN_DCB_INVALID_INDEX);
                pickupView=Rastan_DcbRead(pickup);pickupView.timer=0xFFFFu;Rastan_DcbWrite(pickup,&pickupView);
                projectile=Rastan_DcbRead(fireball);projectile.xtra2=4u;Rastan_DcbWrite(fireball,&projectile);
                game->play->snapshot.entryCount=1u;game->play->snapshot.lastListIndex=0u;
                game->play->snapshot.entry[0].dcb=fireball;
                game->play->snapshot.entry[0].x=projectile.x;
                game->play->snapshot.entry[0].y=projectile.y;
                game->play->snapshot.entry[0].geometryMode=4u;
                const uint32_t score=game->play->score.score;
                const uint16_t population=Rastan_DcbRawCounter6C();
                game->play->offense.left=0x8000u;game->play->offense.right=0x8000u;
                game->play->fixed.dcbDispatch(pickup,types[family],0u,game->play);
                CHECK(game->play->weaponsCollected==collected &&
                      game->play->player.weaponSelector==weapon && game->play->score.score==score);
                CHECK(Rastan_DcbRead(pickup).type==types[family] &&
                      Rastan_DcbRead(pickup).step1==2u && Rastan_DcbRead(fireball).xtra4==0x28u);
                CHECK(Rastan_DcbRawCounter6C()==population+1u && game->play->error==0u);
                Rastan_DcbFree(fireball);Rastan_DcbRawCounter6CDecrement();
                Rastan_FireSwordSnapshotReset(&game->play->snapshot);
                puts("D18: distant Fire Sword hit preserves weapon pickup and shared impact");
            }
            CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
            {
                unsigned frame;
                CeimGSMusic *pickupMusic=calloc(1u,sizeof(*pickupMusic));int16_t pickupPcm[1024];
                CHECK(pickupMusic!=NULL);CeimGS_MusicInit(pickupMusic,game->session);
                for(frame=0u;frame<500u;++frame) {
                    uint32_t keys=frame<120u?0u:RASTAN_WIN_KEY_RIGHT;
                    if(frame==135u)keys|=RASTAN_WIN_KEY_ACTION;
                    if(frame%16u<8u)keys|=RASTAN_WIN_KEY_ATTACK;
                    if(game->play->player.posX>=0x194u && game->play->player.posX<0x19Cu && frame<340u)
                        keys=RASTAN_WIN_KEY_DOWN | ((frame%16u<8u)?
                            RASTAN_WIN_KEY_ATTACK:RASTAN_WIN_KEY_ACTION);
                    if(game->play->player.posX>=0x1F8u && game->play->player.posX<0x200u)
                        keys=RASTAN_WIN_KEY_UP | ((frame%16u<8u)?
                            RASTAN_WIN_KEY_ATTACK:RASTAN_WIN_KEY_ACTION);
                    CHECK(CeimGS_GameFrame(game,keys)==CEIMGS_GAME_OK);
                    CHECK(game->play->restore.restoreSp==RAST_RESTORE_SENTINEL_SP);
                    CeimGS_MusicRender(pickupMusic,pickupPcm,1024u);
                }
                printf("Pickup/rock audio: pickup=%u break=%u errors=%u\n",pickupMusic->pickupSamples,pickupMusic->breakSamples,pickupMusic->error);
                CHECK(pickupMusic->pickupSamples==1u && pickupMusic->breakSamples==1u && pickupMusic->error==0u);
                game->session->audioServices=NULL;game->session->waveSound=NULL;game->session->sampledSound=NULL;game->session->waveSoundUser=NULL;
                free(pickupMusic);
                CHECK(game->play->weaponsCollected==1u && game->play->player.weaponSelector==1u);
                CHECK(Rastan_DcbRead(0u).xtra1==1u && game->play->player.rawA8>0);
                CHECK(game->play->blockBreaks==1u && game->play->effectsDrawn>0u);
                CHECK((game->resources->stage.flgCells[0x1432u/2u]&0x8000u)==0u);
                CHECK((game->resources->resident02[0x4737u]&0xFFu)==0xFFu);
                CHECK(game->play->player.posY>0x126u && game->session->memoryErrors==0u);
                puts("Original block/weapon: destruction/FLG mutation/descent/Battle Axe collect/equip passed");
                {
                    uint16_t largestCameraDelta=0u;
                    /* Continue the real session through the first ladder.
                     * Compare original tile output after each camera movement;
                     * do not force the old premature-landing29px trajectory. */
                    for(frame=500u;frame<950u;++frame) {
                        uint32_t keys=RASTAN_WIN_KEY_RIGHT;
                        if(frame%16u<8u)keys|=RASTAN_WIN_KEY_ATTACK;
                        if(game->play->player.posX>=0x2A0u && game->play->player.posX<0x2A8u)
                            keys|=RASTAN_WIN_KEY_ACTION;
                        if(game->play->player.posX>=0x1F8u && game->play->player.posX<0x200u && frame<700u)
                            keys=RASTAN_WIN_KEY_UP | ((frame%16u<8u)?
                                RASTAN_WIN_KEY_ATTACK:RASTAN_WIN_KEY_ACTION);
                        if(game->play->player.action1==0x1Au)
                            keys=game->play->player.posY<=0x140u?
                                (RASTAN_WIN_KEY_RIGHT|RASTAN_WIN_KEY_ACTION):RASTAN_WIN_KEY_UP;
                        if(game->play->player.posX>=0x2D0u && game->play->player.posX<0x2E0u)
                            keys|=RASTAN_WIN_KEY_ACTION;
                        CHECK(CeimGS_GameFrame(game,keys)==CEIMGS_GAME_OK);
                        if(frame>=833u && frame<=837u)printf("Camera trace f%u player=%04X,%04X camera=%04X,%04X scroll=%u requestY=%d appliedY=%d\n",
                            frame,game->play->player.posX,game->play->player.posY,game->play->camera.virtualX,game->play->camera.virtualY,
                            game->play->pipeline.scrollType,(int16_t)(game->play->scene.playerY-game->play->scene.previousPlayerY),
                            (int16_t)(game->play->scene.cameraY-game->play->scene.previousY));
                        if(game->play->camera.lastPlan.deltaY>0u) {
                            unsigned mismatch=compare_camera_background(game);
                            CHECK(mismatch==0u);
                            {
                                uint8_t *present=malloc(65536u);
                                unsigned beforeFrames=game->play->engine.frameCounter;
                                CeimGSPlay *before=malloc(sizeof(*before));
                                CeimGSSession *sessionBefore=malloc(sizeof(*sessionBefore));
                                unsigned countBefore=Rastan_DcbHighWaterCount();
                                RastanDcbView *actorsBefore=calloc(countBefore,sizeof(*actorsBefore));
                                CHECK(before!=NULL && sessionBefore!=NULL && actorsBefore!=NULL);
                                memcpy(before,game->play,sizeof(*before));
                                memcpy(sessionBefore,game->session,sizeof(*sessionBefore));
                                for(unsigned slot=0u;slot<countBefore;++slot)actorsBefore[slot]=Rastan_DcbRead((RastanDcbIndex)(slot*2u));
                                CHECK(present!=NULL);
                                CHECK(CeimGS_PlayPresent(game->play,500u,present));
                                if(game->play->camera.lastPlan.deltaY>=26u)CHECK(memcmp(present,game->visibleE1,65536u)!=0);
                                CHECK(CeimGS_PlayPresent(game->play,1000u,present));
                                CHECK(game->play->engine.frameCounter==beforeFrames && game->session->memoryErrors==0u);
                                for(unsigned y=24u;y<184u;++y)CHECK(memcmp(present+0x2000u+y*160u+16u,game->visibleE1+0x2000u+y*160u+16u,128u)==0);
                                CHECK(memcmp(&before->screen,&game->play->screen,sizeof(*before)-offsetof(CeimGSPlay,screen))==0);
                                /* Extra renderings must not consume RNG, alter banked game
                                 * state, advance actor AI/collision/timers or sample input. */
                                CHECK(memcmp(sessionBefore,game->session,sizeof(*sessionBefore))==0);
                                CHECK(Rastan_DcbHighWaterCount()==countBefore);
                                for(unsigned slot=0u;slot<countBefore;++slot) {
                                    RastanDcbView current=Rastan_DcbRead((RastanDcbIndex)(slot*2u));
                                    CHECK(memcmp(&actorsBefore[slot],&current,sizeof(current))==0);
                                }
                                free(actorsBefore);free(sessionBefore);free(before);free(present);
                            }
                        }
                        if(game->play->camera.lastPlan.deltaY>largestCameraDelta)
                            largestCameraDelta=game->play->camera.lastPlan.deltaY;
                        CHECK(game->play->restore.restoreSp==RAST_RESTORE_SENTINEL_SP);
                    }
                    CHECK(game->play->player.posX>0x304u);
                    CHECK(game->session->memoryErrors==0u);
                    printf("Original ladder exit: camera delta=%u passed; X=%04X Y=%04X\n",
                        largestCameraDelta,game->play->player.posX,game->play->player.posY);
                    {
                        unsigned readySeen=0u;uint8_t readyScorePixels[24u*160u];
                        for(frame=0u;frame<1500u && game->play->respawns<2u;++frame) {
                            CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_RIGHT)==CEIMGS_GAME_OK);
                            if(game->play->respawnWait!=0u) {
                                CHECK(game->session->health.health==48u);
                                /* READY must already display the score earned
                                 * during the life, before any next-life frame. */
                                CHECK((uint16_t)(game->session->bank00[0x5Cu] |
                                    ((uint16_t)game->session->bank00[0x5Du]<<8u))==(uint16_t)game->play->score.score);
                                CHECK((uint16_t)(game->session->bank00[0x5Eu] |
                                    ((uint16_t)game->session->bank00[0x5Fu]<<8u))==(uint16_t)(game->play->score.score>>16u));
                                if(!readySeen) {
                                    CeimGSSession *expected=malloc(sizeof(*expected));
                                    RastanScoreboardIo io;
                                    CHECK(expected!=NULL);memcpy(expected,game->session,sizeof(*expected));
                                    /* Render expected digits through the original
                                     * scoreboard owner using the current earned score. */
                                    expected->bank00[0x5Cu]=(uint8_t)game->play->score.score;
                                    expected->bank00[0x5Du]=(uint8_t)(game->play->score.score>>8u);
                                    expected->bank00[0x5Eu]=(uint8_t)(game->play->score.score>>16u);
                                    expected->bank00[0x5Fu]=(uint8_t)(game->play->score.score>>24u);
                                    io.read8=CeimGS_SessionRead8;io.write8=CeimGS_SessionWrite8;io.user=expected;
                                    CHECK(Rastan_ScoreboardInitializeExecute(&io));
                                    memcpy(readyScorePixels,expected->bankE1+0x2000u,sizeof(readyScorePixels));free(expected);
                                    capture_frame(game,"death-ready-current-score");
                                }
                                CHECK(memcmp(readyScorePixels,game->visibleE1+0x2000u,sizeof(readyScorePixels))==0);
                                ++readySeen;
                            }
                        }
                        CHECK(readySeen>0u);
                    }
                    CHECK(game->play->respawns==2u && game->play->player.life==48u);
                    CHECK(game->play->attackReleaseRequired==1u);
                    CHECK(memcmp(game->session->bankE1+0x9E20u,
                        game->resources->resident02+0x216Bu,32u)==0);
                    CHECK(game->play->engine.reserveLives==0u && game->play->score.score>0u);
                    CHECK(game->play->player.posX==0x18u && game->play->camera.virtualX==8u);
                    CHECK(game->play->error==0u && game->session->memoryErrors==0u);
                    puts("Original hazard death: READY delay/checkpoint/health/reserve/score persistence passed");
                    for(frame=0u;frame<4000u && !game->play->continueState.active;++frame) {
                        uint32_t keys=RASTAN_WIN_KEY_RIGHT;
                        if(game->play->player.action1==0x1Au)
                            keys=game->play->player.posY<=0x140u?
                                (RASTAN_WIN_KEY_RIGHT|RASTAN_WIN_KEY_ACTION):RASTAN_WIN_KEY_UP;
                        if(game->play->player.posX>=0x2D0u && game->play->player.posX<0x2E0u)
                            keys|=RASTAN_WIN_KEY_ACTION;
                        CHECK(CeimGS_GameFrame(game,keys)==CEIMGS_GAME_OK);
                    }
                    CHECK(game->play->continueState.active && game->play->respawns==2u);
                    CHECK(game->play->engine.credits==6u);
                    for(unsigned pixel=0x9300u;pixel<0x9D00u;++pixel)
                        CHECK(game->session->bankE1[pixel]==0u);
                    CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_ATTACK)==CEIMGS_GAME_OK);
                    CHECK(game->play->engine.credits==5u && game->play->engine.reserveLives==2u);
                    for(frame=0u;frame<180u;++frame)
                        CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                    CHECK(game->play->respawns==3u && game->play->player.life==48u);
                    puts("Original third death: continue/attack/credit consumption/respawn passed");
                    {
                        CeimGSMusic music;int16_t pcm[1024];unsigned block,j,nonzero=0u;
                        CeimGS_MusicInit(&music,game->session);
                        for(block=0u;block<80u;++block) {
                            CeimGS_MusicRender(&music,pcm,1024u);
                            for(j=0u;j<1024u;++j)if(pcm[j]!=0)++nonzero;
                        }
                        CHECK(music.error==0u && music.commandCount>0u && nonzero>0u);
                        printf("Original music sequence: commands=%u nonzero PCM samples=%u (not listening acceptance)\n",
                            music.commandCount,nonzero);
                    }
                }
            }
            CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
            CHECK(game->play->blockBreaks==0u && game->play->enemyKills==0u);
            {
                /* Boundary fixture only: inject the retail entrance condition
                 * to exercise native phase loading without a scripted playthrough. */
                CeimGSMusic music;unsigned frame;int16_t pcm[1024];
                CeimGS_MusicInit(&music,game->session);
                CeimGS_MusicWave(RASTAN_HEALTH_WAVE_A,0xFFFFu,RASTAN_HEALTH_WAVE_Y,&music);
                CHECK(music.registers[0x5Du]==(music.docRawWaveLevels?255u:47u) && music.registers[0x5Eu]==(music.docRawWaveLevels?255u:47u));
                CeimGS_MusicWave(0x481Bu,0xFFFFu,0x7F04u,&music);
                CHECK(music.registers[0x5Au]==(music.docRawWaveLevels?255u:31u) && music.registers[0x5Bu]==(music.docRawWaveLevels?255u:31u));
                CeimGS_MusicWave(0x4412u,0xC0C0u,0u,&music);
                CHECK(music.registers[0x4Eu]==(music.docRawWaveLevels?192u:24u) && music.registers[0x4Fu]==(music.docRawWaveLevels?192u:24u));
                CeimGS_MusicWave(0x5024u,0xC0C0u,0x9000u,&music);
                CHECK(music.registers[0x4Eu]==192u && music.registers[0x4Fu]==192u);
                CeimGS_MusicSetMixMode(&music,1,1);
                CHECK(music.musicMuted);
                CeimGS_MusicWave(0x5024u,0xC0C0u,0x9000u,&music);
                CHECK(music.waveAccepted>0u); /* continue mutes music, not effects */
                CeimGS_MusicSetMixMode(&music,1,0);CHECK(!music.musicMuted);
                game->session->health.pulseState=0u;
                CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                CHECK(music.lastWaveA==RASTAN_HEALTH_WAVE_A && music.waveAccepted>0u);
                game->play->player.weaponSelector=2u;
                game->play->player.rawA8=300;
                game->play->player.posX=0x0FE8u;
                game->resources->resident02[0x9D2Bu]=0x48u;
                game->resources->resident02[0x9D2Cu]=0x71u;
                CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                CHECK(game->session->newGame.phaseIndex==1u && game->resources->stage.phase==1u);
                CHECK(game->play->player.weaponSelector==2u);
                CHECK(game->play->player.rawA8==299);
                CHECK(game->play->camera.virtualY==0x0740u && game->play->player.posX==0x18u);
                CeimGS_MusicInit(&music,game->session);
                for(frame=0u;frame<200u;++frame) {
                    { int status=CeimGS_GameFrame(game,0u);
                      if(status!=CEIMGS_GAME_OK)fprintf(stderr,"fortress fixture frame%u error%u address%x type%x\n",frame,game->play->error,game->play->errorAddress,game->play->errorType);
                      if(status!=CEIMGS_GAME_OK)fprintf(stderr,"shape next%x cap%zu group7 count%u ptr%x base%u\n",game->resources->nextShapeCode,game->resources->shapeCode.capacity,game->resources->groupCount[7],game->resources->groupPointer[7],game->resources->shapeTables.groupBase[7]);
                      CHECK(status==CEIMGS_GAME_OK);CHECK(presentation_matches(game)); }
                    CeimGS_MusicRender(&music,pcm,1024u);
                }
                CHECK(music.error==0u && music.commandCount>0u);
                /* RND1C.FLG cell34/row33 carries rope bit1000, with a wall
                 * to the right and open terrain to the left. Exercise the
                 * live movement/input owners at this authored fortress seam. */
                CeimGSPlay *savedPlay=malloc(sizeof(*savedPlay));
                RastanDcbView savedPlayerDcb=Rastan_DcbRead(0u);
                CHECK(savedPlay!=NULL);
                memcpy(savedPlay,game->play,sizeof(*savedPlay));
                game->play->player.posX=0x0228u;game->play->player.posY=0x0440u;
                game->play->player.action1=0x001Au;game->play->player.action2=0u;
                game->play->player.step1=0u;game->play->player.face=0x8000u;
                game->play->player.life=48u;game->play->player.raw44=game->play->engine.frameCounter;
                { RastanDcbView player=Rastan_DcbRead(0u);player.x=0x0228;player.y=0x0440;
                  player.action1=0x001Au;player.action2=0u;player.step1=0u;player.face=0x8000u;player.life=48u;
                  Rastan_DcbWrite(0u,&player); }
                CHECK(Rastan_PlayerRect1000Probe9C00(0x0228u,0x0440u,&game->play->terrain).resultWord==0x1000u);
                for(frame=0u;frame<8u;++frame) {
                    game->play->keys=(frame==0u?RASTAN_WIN_KEY_ACTION:0u);
                    ++game->play->player.raw44;
                    CHECK(Rastan_PlayerMoveStep(&game->play->player,&game->play->moveServices,
                        game->play->pipeline.offsetTable,game->play->pipeline.sizeTable)==RASTAN_PLAYER_MOVE_OK);
                }
                /* A jump still facing the adjoining wall re-enters the rope. */
                CHECK(game->play->player.action1==0x001Au && game->play->player.posX==0x0228u);
                game->play->player.posX=0x0228u;game->play->player.posY=0x0440u;
                game->play->player.action1=0x001Au;game->play->player.action2=0u;
                game->play->player.step1=0u;game->play->player.face=0x8000u;
                game->play->player.life=48u;game->play->player.raw44=game->play->engine.frameCounter;
                { RastanDcbView player=Rastan_DcbRead(0u);player.x=0x0228;player.y=0x0440;
                  player.action1=0x001Au;player.action2=0u;player.step1=0u;player.face=0x8000u;player.life=48u;
                  Rastan_DcbWrite(0u,&player); }
                for(frame=0u;frame<8u;++frame) {
                    game->play->keys=(frame==0u?
                        (RASTAN_WIN_KEY_LEFT|RASTAN_WIN_KEY_ACTION):0u);
                    ++game->play->player.raw44;
                    CHECK(Rastan_PlayerMoveStep(&game->play->player,&game->play->moveServices,
                        game->play->pipeline.offsetTable,game->play->pipeline.sizeTable)==RASTAN_PLAYER_MOVE_OK);
                }
                CHECK(game->play->player.action1!=0x001Au && game->play->player.posX<0x0228u);
                CHECK(Rastan_PlayerRect1000Probe9C00(game->play->player.posX,
                    game->play->player.posY,&game->play->terrain).resultWord==0u);
                memcpy(game->play,savedPlay,sizeof(*savedPlay));free(savedPlay);
                Rastan_DcbWrite(0u,&savedPlayerDcb);
                /* Operator log: phase-1 $1A barrier at player $00CA,$0686.
                 * Fixture enters that activation area, then runs its full cycle. */
                game->play->player.posX=0x00C4u;game->play->player.posY=0x0686u;
                game->play->camera.virtualX=0x00B4u;game->play->camera.virtualY=0x0656u;
                game->play->camera.oldPlayerX=0x00C4u;game->play->camera.oldPlayerY=0x0686u;
                for(frame=0u;frame<200u;++frame) {
                    { int status=CeimGS_GameFrame(game,0u);
                      if(status!=CEIMGS_GAME_OK)fprintf(stderr,"fortress fixture frame%u error%u address%x type%x\n",frame,game->play->error,game->play->errorAddress,game->play->errorType);
                      if(status!=CEIMGS_GAME_OK)fprintf(stderr,"shape next%x cap%zu group7 count%u ptr%x base%u\n",game->resources->nextShapeCode,game->resources->shapeCode.capacity,game->resources->groupCount[7],game->resources->groupPointer[7],game->resources->shapeTables.groupBase[7]);
                      CHECK(status==CEIMGS_GAME_OK);CHECK(presentation_matches(game)); }
                    CeimGS_MusicRender(&music,pcm,1024u);
                }
                CHECK(music.sampledAccepted>0u && music.sampledChunks>0u && music.error==0u);
                printf("Fortress barrier: sampled requests=%u streamed chunks=%u\n",music.sampledAccepted,music.sampledChunks);
                CHECK(game->play->encountersSpawned>0u && game->play->fighterSteps>0u);
                capture_frame(game,"fortress");
                printf("Fortress native encounters=%u fighter updates=%u\n",game->play->encountersSpawned,game->play->fighterSteps);
                /* Operator $32 wall boundary fixture; game code owns motion,
                 * collision, spawning and audio after this position injection. */
                CHECK(enter_fortress_fixture(game,&clock));
                CeimGS_MusicInit(&music,game->session);
                game->play->player.posX=0x0120u;game->play->player.posY=0x04A6u;
                game->play->camera.virtualX=0x0110u;game->play->camera.virtualY=0x0476u;
                game->play->camera.oldPlayerX=0x0120u;game->play->camera.oldPlayerY=0x04A6u;
                for(frame=0;frame<100u;++frame) {
                    CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_ATTACK)==CEIMGS_GAME_OK);
                    CeimGS_MusicRender(&music,pcm,1024u);
                }
                printf("wall updates=%u musicerr=%u respawnWait=%u HP=%u\n",game->play->wallSteps,music.error,game->play->respawnWait,game->play->player.life);
                CHECK(game->play->wallSteps>0u && music.error==0u);
                /* T.13f.6: actual production Medusa retirement and gas
                 * contact during player cooldown, using native constructors
                 * in the loaded fortress session. */
                {
                    CHECK(enter_fortress_fixture(game,&clock));
                    const int16_t px=(int16_t)game->play->player.posX,py=(int16_t)game->play->player.posY;
                    const int16_t x=(int16_t)(px+256);
                    RastanDcbIndex d=Rastan_MedusaConstruct(x,(int16_t)(py+16),px);
                    CHECK(d!=RASTAN_DCB_INVALID_INDEX);
                    RastanDcbView v=Rastan_DcbRead(d);v.action1=0u;Rastan_DcbWrite(d,&v);
                    const unsigned active=Rastan_DcbActiveCount(),rolls=game->play->randomDropRolls,
                        kills=game->play->enemyKills,waves=game->session->waveSoundRequests;
                    const uint32_t score=game->play->score.score;
                    const uint16_t pending=game->play->engine.rodPendingEnemyType;
                    Rastan_DrawQueuesReset(&game->play->queues);
                    game->play->fixed.dcbDispatch(d,0x2Cu,4u,game->play);
                    v=Rastan_DcbRead(d);
                    CHECK(v.type==6u && v.priority==3u && v.step1==0u && v.x==x && v.y==py);
                    CHECK(Rastan_DcbActiveCount()==active && game->play->randomDropRolls==rolls &&
                          game->play->enemyKills==kills && game->play->score.score==score);
                    CHECK(game->play->engine.rodPendingEnemyType==pending && game->session->waveSoundRequests==waves);
                    CHECK(game->play->error==0u);
                    d=Rastan_MedusaConstruct((int16_t)(px+14),(int16_t)(py+36),px);
                    CHECK(d!=RASTAN_DCB_INVALID_INDEX);
                    v=Rastan_DcbRead(d);
                    RastanDcbIndex gas=Rastan_MedusaSpawnGas(&v);
                    CHECK(gas!=RASTAN_DCB_INVALID_INDEX);
                    RastanDcbView p=Rastan_DcbRead(0u);
                    p.timer=12u;p.action1=0u;p.xtra1=0u;Rastan_DcbWrite(0u,&p);
                    const uint16_t life=p.life;
                    Rastan_DrawQueuesReset(&game->play->queues);
                    game->play->fixed.dcbDispatch(gas,0x3Eu,0u,game->play);
                    v=Rastan_DcbRead(gas);
                    CHECK(v.type==0x24u && v.step1==2u && v.x==px && v.y==py);
                    CHECK(Rastan_DcbRead(0u).life==life && Rastan_DcbRead(0u).timer==12u);
                    CHECK(game->play->error==0u);
                }
                /* Native constructor fixture for the less common class-6
                 * Medusa choice; this does not modify production encounter RNG. */
                {
                    RastanEncounterSpawn spawn;unsigned before;
                    CHECK(enter_fortress_fixture(game,&clock));CeimGS_MusicInit(&music,game->session);
                    before=game->play->medusaSteps;
                    memset(&spawn,0,sizeof(spawn));spawn.encounterClass=6u;spawn.randomSlot=10u;
                    spawn.choice=Rastan_EncounterChoiceForSlot(6u,10u);
                    spawn.spawnX=(uint16_t)(game->play->player.posX+48u);
                    spawn.spawnY=(uint16_t)(game->play->player.posY+16u);
                    game->play->encounterContext.dispatch(&spawn,game->play->encounterContext.user);
                    for(frame=0;frame<100u;++frame) {
                        CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_ATTACK)==CEIMGS_GAME_OK);
                        CeimGS_MusicRender(&music,pcm,1024u);
                    }
                    CHECK(game->play->medusaSteps>before && music.error==0u);
                }
                /* T.13g.4d: $397C and $39CB convert at the entry queue;
                 * the subsequent $3CB9 effect frames use priority 3. */
                for(unsigned offscreen=0u;offscreen<2u;++offscreen) {
                    CHECK(enter_fortress_fixture(game,&clock));
                    const int16_t x=(int16_t)(game->play->camera.virtualX+64u),
                        y=(int16_t)(game->play->camera.virtualY+80u);
                    RastanDcbView player=Rastan_DcbRead(0u);
                    player.x=(int16_t)(x+(offscreen?256:32));player.y=y;player.action1=0u;
                    Rastan_DcbWrite(0u,&player);
                    game->play->player.posX=(uint16_t)player.x;
                    game->play->player.posY=(uint16_t)player.y;
                    RastanDcbIndex enemy=Rastan_GreenWarriorConstruct(x,(int16_t)(y+20),player.x);
                    CHECK(enemy!=RASTAN_DCB_INVALID_INDEX);
                    RastanDcbView v=Rastan_DcbRead(enemy);
                    v.x=x;v.y=y;v.action1=8u;v.step1=0u;v.priority=2u;v.timer=0xFFFFu;
                    Rastan_DcbWrite(enemy,&v);
                    game->play->offense.left=(uint16_t)(x-4);
                    game->play->offense.right=(uint16_t)(x+4);
                    game->play->offense.top=(uint16_t)(y-8);
                    game->play->offense.bottom=(uint16_t)(y+8);
                    game->play->offense.damage=3u;
                    game->play->offense.sparkX=(uint16_t)x;
                    game->play->offense.sparkY=(uint16_t)y;
                    game->play->engine.timer45E9=0xFFFFu;
                    game->play->engine.timer45EB=5u;
                    game->play->score.extraLifeProgress=0u;
                    const uint32_t score=game->play->score.score;
                    const unsigned kills=game->play->enemyKills,rolls=game->play->randomDropRolls,
                        waves=game->session->waveSoundRequests;
                    const uint16_t pending=game->play->engine.rodPendingEnemyType;
                    const uint16_t token=game->resources->shapeTables.groupBase[0]+0x75u;
                    const uint16_t address=(uint16_t)(0x2000u+104u*160u+80u-game->play->pipeline.scrollOffset);
                    Rastan_DrawQueuesReset(&game->play->queues);
                    const unsigned samplesBefore=game->play->pendingActorCount;
                    game->play->fixed.dcbDispatch(enemy,2u,4u,game->play);
                    v=Rastan_DcbRead(enemy);
                    CHECK(game->play->pendingActorCount==samplesBefore); /* No live death/offscreen pose. */
                    CHECK(game->play->error==0u && v.type==6u && v.priority==3u &&
                          v.step1==0u && v.x==x && v.y==y);
                    CHECK(game->play->queues.countBytes[2]==2u &&
                          game->play->queues.countBytes[3]==0u);
                    CHECK(game->play->queues.entry[2][0].compiledShapeToken==token &&
                          game->play->queues.entry[2][0].screenAddress==address);
                    CHECK(game->play->score.score==score+(offscreen?0u:3u) &&
                          game->play->enemyKills==kills+(offscreen?0u:1u) &&
                          game->play->randomDropRolls==rolls+(offscreen?0u:1u) &&
                          game->session->waveSoundRequests==waves+(offscreen?0u:1u));
                    CHECK(game->play->engine.rodPendingEnemyType==(offscreen?pending:2u));
                    const uint16_t population=Rastan_DcbRawCounter6C();
                    for(unsigned step=0u;step<7u;++step) {
                        Rastan_DrawQueuesReset(&game->play->queues);
                        game->play->fixed.dcbDispatch(enemy,6u,6u,game->play);
                        v=Rastan_DcbRead(enemy);
                        CHECK(v.type==6u && v.step1==2u*(step+1u) &&
                              game->play->queues.countBytes[2]==0u &&
                              game->play->queues.countBytes[3]==2u &&
                              game->play->queues.entry[3][0].compiledShapeToken==token+step &&
                              game->play->queues.entry[3][0].screenAddress==address &&
                              Rastan_DcbRawCounter6C()==population);
                    }
                    Rastan_DrawQueuesReset(&game->play->queues);
                    game->play->fixed.dcbDispatch(enemy,6u,6u,game->play);
                    CHECK(Rastan_DcbRead(enemy).type==0xFFFFu &&
                          Rastan_DcbRawCounter6C()==population-1u &&
                          game->play->queues.countBytes[3]==0u && game->play->error==0u);
                }
                /* Combat fixture: a one-health native fighter in sword reach
                 * verifies reward/death publication and any resulting drop. */
                {
                    RastanDcbIndex target;RastanDcbView v;uint32_t score;
                    CHECK(enter_fortress_fixture(game,&clock));CeimGS_MusicInit(&music,game->session);
                    game->play->encounterState.dp68=4u;
                    for(frame=0;frame<40u;++frame)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                    target=Rastan_DcbbConstruct((int16_t)(game->play->player.posX+10u),
                        (int16_t)(game->play->player.posY+25u),(int16_t)game->play->player.posX,0u);
                    CHECK(target!=RASTAN_DCB_INVALID_INDEX);
                    v=Rastan_DcbRead(target);
                    {
                        RastanDcbView fixture=v;RastanDcbbSchedulerContext c;BodyCapture capture;
                        memset(&c,0,sizeof(c));memset(&capture,0,sizeof(capture));
                        fixture.action1=0u;fixture.action2=2u;fixture.step2=0u;fixture.face=0x8000u;
                        Rastan_DcbWrite(target,&fixture);c.terrainMemory=&game->play->terrain;
                        c.submitBodyShape=capture_body;c.bodyUser=&capture;
                        CHECK(Rastan_DcbbScheduledStep(target,&c)==RAST_DCBB_SCHEDULED_UPDATED);
                        CHECK(capture.count==3u && capture.shape[0]==0x0700u && capture.shape[1]==0x0706u && capture.shape[2]==0x070Cu);
                        CHECK(capture.x[2]==fixture.x+1 && capture.y[2]==fixture.y-15);
                    }
                    v.life=1u;Rastan_DcbWrite(target,&v);score=game->play->score.score;
                    for(frame=0;frame<80u && game->play->enemyKills==0u;++frame) {
                        CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_ATTACK)==CEIMGS_GAME_OK);
                        CeimGS_MusicRender(&music,pcm,1024u);
                    }
                    CHECK(game->play->score.score>=score+4u && Rastan_DcbRead(target).type==6u);
                    for(frame=0;frame<80u;++frame) {
                        CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_ATTACK)==CEIMGS_GAME_OK);
                        CeimGS_MusicRender(&music,pcm,1024u);
                    }
                    CHECK(music.error==0u);
                }
                /* Every authored random-drop selector in fresh native state:
                 * no generated drops or positions are injected in production. */
                for(unsigned selector=0u;selector<64u;selector+=2u) {
                    RastanDcbIndex item;RastanDcbView v;uint32_t score;
                    CHECK(enter_fortress_fixture(game,&clock));CeimGS_MusicInit(&music,game->session);
                    game->play->encounterState.dp68=4u;
                    for(frame=0;frame<40u;++frame)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                    score=game->play->score.score;
                    item=Rastan_DcbAlloc(0x5Cu,(int16_t)game->play->player.posX,(int16_t)game->play->player.posY);
                    CHECK(item!=RASTAN_DCB_INVALID_INDEX);v=Rastan_DcbRead(item);v.priority=1u;v.step1=0x78u;v.action1=(uint16_t)selector;Rastan_DcbWrite(item,&v);
                    CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                    if((int16_t)Rastan_DcbRead(item).type>=0)fprintf(stderr,"uncollected drop selector%x\n",selector);
                    CHECK((int16_t)Rastan_DcbRead(item).type<0 && game->play->score.score>score);
                    CeimGS_MusicRender(&music,pcm,1024u);
                    CHECK(music.waveAccepted>0u && music.error==0u);
                }
                /* T.13g.4: native poison uses live slot-zero LIFE, ignores
                 * the contact timer/defense, and publishes before death audio. */
                for(unsigned trial=0u;trial<4u;++trial) {
                    CHECK(enter_fortress_fixture(game,&clock));
                    for(frame=0;frame<40u;++frame)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                    const uint16_t damage=trial>=2u?8u:4u;
                    const uint16_t selector=trial>=2u?56u:52u;
                    const uint16_t life=(trial&1u)?damage:(uint16_t)(damage+1u);
                    RastanDcbView player=Rastan_DcbRead(0u);
                    player.life=life;player.action1=0u;player.step1=3u;player.timer=9u;
                    Rastan_DcbWrite(0u,&player);
                    /* Deliberately stale host mirror: item must read the live DCB. */
                    game->play->player.life=48u;
                    game->play->engine.timer45E9=0xFFFFu;
                    CeimGS_SessionWrite8(0x0245E3u,5u,game->session);
                    CeimGS_SessionWrite8(0x0245E4u,0u,game->session);
                    CeimGS_SessionWrite8(0x0245E5u,2u,game->session);
                    CeimGS_SessionWrite8(0x0245E6u,0u,game->session);
                    DamageWaveCapture capture={0};capture.session=game->session;
                    game->session->sampledSound=capture_damage_sampled;
                    game->session->waveSound=capture_damage_wave;
                    game->session->waveSoundUser=&capture;
                    RastanDcbIndex item=Rastan_DcbAlloc(0x5Cu,player.x,player.y);
                    CHECK(item!=RASTAN_DCB_INVALID_INDEX);
                    RastanDcbView v=Rastan_DcbRead(item);v.priority=1u;v.step1=0x78u;v.action1=selector;Rastan_DcbWrite(item,&v);
                    const uint32_t score=game->play->score.score;
                    game->play->score.extraLifeProgress=0u;
                    const uint16_t population=Rastan_DcbRawCounter6C();
                    Rastan_DrawQueuesReset(&game->play->queues);
                    game->play->fixed.dcbDispatch(item,0x5Cu,2u,game->play);
                    player=Rastan_DcbRead(0u);
                    CHECK(player.life==life-damage && player.timer==9u && capture.calls==0u);
                    CHECK(game->play->player.life==player.life && game->session->health.health==player.life);
                    CHECK(CeimGS_SessionRead8(0x0245E3u,game->session)==5u);
                    CHECK(capture.deaths==(trial&1u));
                    if(trial&1u)CHECK(capture.deathLife==0u && capture.deathAction==0x18u &&
                        capture.deathStep==0u && capture.deathTimer==9u);
                    else CHECK(player.action1==0u && player.step1==3u);
                    CHECK(game->play->score.score==score+(trial>=2u?200u:100u));
                    CHECK((int16_t)Rastan_DcbRead(item).type<0 && Rastan_DcbRawCounter6C()==population-1u);
                    CHECK(game->play->error==0u);
                    game->session->waveSound=NULL;game->session->sampledSound=NULL;game->session->waveSoundUser=NULL;
                }
                /* Real pickup score callback -> $34E1 notice. The actor source
                 * survives callback retirement, HUD changes immediately, and
                 * $453F uses draw-before-motion with no arbitrary lifetime. */
                {
                    RastanDcbIndex item,notice=RASTAN_DCB_INVALID_INDEX;
                    RastanDcbView v;uint8_t hudBefore[65536];uint16_t lives,pop,y;
                    CHECK(enter_fortress_fixture(game,&clock));
                    for(frame=0;frame<40u;++frame)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                    game->play->score.extraLifeProgress=749u;
                    lives=(uint16_t)game->play->score.reserveLives;
                    memcpy(hudBefore,game->session->bankE1,sizeof(hudBefore));
                    item=Rastan_DcbAlloc(0x5Cu,(int16_t)game->play->player.posX,(int16_t)game->play->player.posY);
                    CHECK(item!=RASTAN_DCB_INVALID_INDEX);
                    v=Rastan_DcbRead(item);v.priority=1u;v.step1=0x78u;v.action1=0u;Rastan_DcbWrite(item,&v);
                    game->play->fixed.dcbDispatch(item,0x5Cu,0u,game->play);
                    for(unsigned slot=1u;slot<Rastan_DcbHighWaterCount();++slot)
                        if(Rastan_DcbRead((RastanDcbIndex)(slot*2u)).type==0x82u)notice=(RastanDcbIndex)(slot*2u);
                    CHECK(notice!=RASTAN_DCB_INVALID_INDEX);
                    CHECK(game->play->score.reserveLives==lives+1u && game->play->engine.reserveLives==lives+1u);
                    CHECK(game->session->newGame.reserveLives==lives+1u);
                    CHECK(CeimGS_SessionRead8(0x022A37u,game->session)==lives+1u);
                    CHECK(memcmp(hudBefore,game->session->bankE1,sizeof(hudBefore))!=0);
                    v=Rastan_DcbRead(notice);CHECK(v.x==(int16_t)game->play->player.posX && v.step1==0u);
                    y=(uint16_t)v.y;pop=Rastan_DcbRawCounter6C();
                    for(unsigned tick=1u;tick<=4u;++tick) {
                        game->play->fixed.dcbDispatch(notice,0x82u,0u,game->play);
                        v=Rastan_DcbRead(notice);
                        CHECK(v.step1==tick*0x40u && (uint16_t)v.y==(uint16_t)(y-(tick==4u?1u:0u)));
                    }
                    CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                    capture_frame(game,"extra-life-two-row");
                    pop=Rastan_DcbRawCounter6C();v=Rastan_DcbRead(notice);
                    v.y=0;v.step1=0xC0u;Rastan_DcbWrite(notice,&v);
                    game->play->fixed.dcbDispatch(notice,0x82u,0u,game->play);
                    CHECK((int16_t)Rastan_DcbRead(notice).type<0 && Rastan_DcbRawCounter6C()==pop-1u);
                    CHECK(game->play->error==0u);
                    puts("Extra life: production score pickup, immediate reserves HUD, resident two-row shape, retail rising motion/free passed");
                }
                CHECK(enter_fortress_fixture(game,&clock));
                game->play->player.weaponSelector=2u;game->play->player.rawA8=173;
                game->play->player.posX=0x031Fu;
                game->resources->resident02[0x9D2Bu]=0x24u;game->resources->resident02[0x9D2Cu]=0x7Fu;
                { int st=CeimGS_GameFrame(game,0u);fprintf(stderr,"transition status%d error%u address%x type%x phase%u\n",st,game->play->error,game->play->errorAddress,game->play->errorType,game->session->newGame.phaseIndex);CHECK(st==CEIMGS_GAME_OK); }
                CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                CHECK(game->session->newGame.phaseIndex==2u && game->resources->stage.phase==2u);
                CHECK(game->play->player.weaponSelector==2u && game->play->player.rawA8==171);
                /* Controlled states in the real arena; GameFrame still owns
                 * scheduling, terrain probes, movement and draw publication. */
                {
                    RastanDcbIndex boss=RASTAN_DCB_INVALID_INDEX;
                    RastanDcbView saved,v,after;
                    RastanTerrainPrimitiveOpsContext terrain;
                    RastanTerrainProbeOps ops;
                    unsigned edges=0u;
                    for(unsigned slot=1u;slot<Rastan_DcbHighWaterCount();++slot)
                        if(Rastan_DcbRead((RastanDcbIndex)(slot*2u)).type==0x54u)boss=(RastanDcbIndex)(slot*2u);
                    CHECK(boss!=RASTAN_DCB_INVALID_INDEX);saved=Rastan_DcbRead(boss);
                    terrain.memory=game->play->terrain;ops=Rastan_TerrainPrimitiveProbeOps(&terrain);
                    /* $EE42-$EE5C changes Y and facing, never X. */
                    v=saved;v.action1=GRATON_LEAP_UP;v.step1=0u;Rastan_DcbWrite(boss,&v);
                    CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);after=Rastan_DcbRead(boss);
                    CHECK(after.x==v.x && after.y==v.y-15 && after.step1==1u);
                    /* $EE02 CLC / SBC #$20 subtracts 33, not 32. */
                    v=saved;Rastan_GratonApplyFallGround(&v,true,32);
                    CHECK(v.y==(int16_t)((((uint16_t)(saved.y+36))&0xFFE0u)-33));
                    /* Find actual RND1C edges, in both directions. $A343 uses
                     * negative selector -> +16; class 4 falls through to reversal. */
                    for(int direction=-1;direction<=1;direction+=2) {
                        bool found=false;
                        for(int y=0x80;y<0x180 && !found;++y)for(int x=24;x<216 && !found;++x) {
                            RastanTerrainProbeSetup probe;
                            RastanTerrain368CResult initial,forward,back;
                            v=saved;v.x=(int16_t)x;v.y=(int16_t)y;v.xtra1=(uint16_t)(direction*2);
                            v.action1=GRATON_PURSUE;v.action2=0u;v.step1=0u;
                            probe=Rastan_GratonBuildTerrainProbe(&v);
                            initial=ops.surface368C(&probe,0,0,ops.user);
                            forward=ops.surface368C(&probe,(int16_t)(direction*16),0,ops.user);
                            back=ops.surface368C(&probe,(int16_t)(-direction*16),0,ops.user);
                            if(initial.carrySet || !forward.carrySet || back.carrySet)continue;
                            CHECK(Rastan_ClassifyGroundA2C9(Rastan_GroundSelectorFromXtra1(v.xtra1),&probe,&ops).a==4u);
                            Rastan_DcbWrite(boss,&v);
                            CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);after=Rastan_DcbRead(boss);
                            CHECK(after.x==v.x && after.y==v.y);
                            ++edges;found=true;
                        }
                        CHECK(found);
                    }
                    CHECK(edges==2u);Rastan_DcbWrite(boss,&saved);
                    puts("Retail arena: both forward ledge probes, vertical leap and carry-correct landing verified");
                }
                {
                    CeimGSMusic bossMusic;int16_t pcm[1024];
                    int minBossX=32767,maxBossX=-32768,minBossY=32767,maxBossY=-32768;
                    CeimGS_MusicInit(&bossMusic,game->session);
                    for(unsigned frame=0;frame<250u;++frame) {
                        int status=CeimGS_GameFrame(game,0u);
                        if(status!=CEIMGS_GAME_OK)fprintf(stderr,"boss frame%u error%u address%x type%x\n",frame,game->play->error,game->play->errorAddress,game->play->errorType);
                        CHECK(status==CEIMGS_GAME_OK);
                        CeimGS_MusicRender(&bossMusic,pcm,1024u);
                        for(unsigned slot=1u;slot<Rastan_DcbHighWaterCount();++slot) {
                            RastanDcbView v=Rastan_DcbRead((RastanDcbIndex)(slot*2u));
                            if(v.type!=0x54u)continue;
                            if(v.x<minBossX)minBossX=v.x;
                            if(v.x>maxBossX)maxBossX=v.x;
                            if(v.y<minBossY)minBossY=v.y;
                            if(v.y>maxBossY)maxBossY=v.y;
                        }
                        if(frame==120u)capture_frame(game,"boss");
                    }
                    CHECK(game->play->bossSteps>100u && bossMusic.error==0u);
                    printf("Boss 250-frame production trace: X=%d..%d Y=%d..%d (controlled entry, no playthrough claim)\n",
                        minBossX,maxBossX,minBossY,maxBossY);
                    {
                        unsigned before=game->play->respawns;
                        RastanDcbView v=Rastan_DcbRead(0u);
                        v.life=0u;v.action1=0x18u;v.step1=0u;Rastan_DcbWrite(0u,&v);
                        game->play->player.life=0u;game->play->player.action1=0x18u;game->play->player.step1=0u;
                        for(unsigned frame=0;frame<500u && game->play->respawns==before;++frame)
                            CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                        CHECK(game->play->respawns==before+1u && game->session->newGame.phaseIndex==2u);
                        CHECK(game->play->player.life==48u && game->play->gratonKnives.countdown==-1);
                        CeimGS_MusicInit(&bossMusic,game->session);
                        puts("Boss-room death/respawn reinstalls original boss and knife state");
                    }
                    CHECK(game->play->attackReleaseRequired==1u);
                    CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                    CHECK(game->play->attackReleaseRequired==0u);
                    {
                        RastanDcbIndex boss=RASTAN_DCB_INVALID_INDEX,delay=RASTAN_DCB_INVALID_INDEX;
                        uint32_t beforeScore=game->play->score.score;
                        uint16_t beforeLives=(uint16_t)game->play->score.reserveLives;
                        game->play->score.extraLifeProgress=749u;
                        for(unsigned slot=1u;slot<Rastan_DcbHighWaterCount();++slot)
                            if(Rastan_DcbRead((RastanDcbIndex)(slot*2u)).type==0x54u)boss=(RastanDcbIndex)(slot*2u);
                        CHECK(boss!=RASTAN_DCB_INVALID_INDEX);
                        /* Controlled one-hit boss fixture; actual GameFrame owns combat/rewards. */
                        {
                            RastanDcbView v=Rastan_DcbRead(boss);
                            v.x=(int16_t)(game->play->player.posX-10u);v.y=(int16_t)game->play->player.posY;
                            v.life=1u;v.timer=0xFFFFu;v.action1=0u;v.action2=0u;v.step2=0u;Rastan_DcbWrite(boss,&v);
                        }
                        for(unsigned frame=0;frame<40u && delay==RASTAN_DCB_INVALID_INDEX;++frame) {
                            CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_ATTACK)==CEIMGS_GAME_OK);
                            for(unsigned slot=1u;slot<Rastan_DcbHighWaterCount();++slot)
                                if(Rastan_DcbRead((RastanDcbIndex)(slot*2u)).type==0x56u)delay=(RastanDcbIndex)(slot*2u);
                        }
                        CHECK(delay!=RASTAN_DCB_INVALID_INDEX && game->play->score.score>beforeScore);
                        CHECK(game->play->score.reserveLives==beforeLives+1u && game->session->newGame.reserveLives==beforeLives+1u);
                        { unsigned notices=0u;
                          for(unsigned slot=1u;slot<Rastan_DcbHighWaterCount();++slot)
                            if(Rastan_DcbRead((RastanDcbIndex)(slot*2u)).type==0x82u)++notices;
                          CHECK(notices==1u); }
                        for(unsigned frame=0;frame<61u && !game->play->roundIntroPending;++frame)
                            CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                        CHECK(game->play->roundIntroPending && game->play->error==0u);
                        CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                        CHECK(game->play->roundIntroActive && game->resources->stage.phase==3u);
                        CHECK(memcmp(game->visibleE1+0x2000u,game->resources->roundIntro,160u*40u)==0);
                        CHECK(memcmp(game->visibleE1+0x9E00u,game->resources->resident02+0x2415u,32u)==0);
                        capture_frame(game,"round2-story");
                        {
                            uint32_t before=game->play->engine.frameCounter;
                            for(unsigned i=0u;i<200u;++i)CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_ATTACK)==CEIMGS_GAME_OK);
                            CHECK(game->play->engine.frameCounter==before && game->play->roundIntroActive);
                        }
                        CeimGS_MusicInit(&music,game->session);
                        {
                            unsigned chunks=0u,nonzero=0u;
                            while(music.sequence.state74>=0 && chunks++<2000u) {
                                CeimGS_MusicRender(&music,pcm,1024u);
                                for(unsigned j=0;j<1024u;++j)if(pcm[j]!=0)++nonzero;
                            }
                            CHECK(music.error==0u && music.sequence.state74<0 && nonzero>0u);
                            printf("Original round2 narrative music completes after %u PCM chunks\n",chunks);
                        }
                        game->play->roundIntroAudioDone=1; /* Same completion publication as Windows. */
                        for(unsigned i=0u;i<59u;++i)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                        CHECK(!game->play->roundIntroActive && game->session->newGame.phaseIndex==3u);
                        CHECK(game->play->player.posX==0x18u && game->play->camera.mapWidthBytes==game->resources->stage.widthBytes);
                        CHECK(memcmp(game->visibleE1+0x9E20u,game->resources->resident02+0x21CBu,32u)==0);
                        capture_frame(game,"round2-start");
                        CeimGS_MusicInit(&music,game->session);
                        game->play->invulnerable=1u;
                        for(unsigned i=0u;i<600u;++i)CHECK(CeimGS_GameFrame(game,i%16u<8u?RASTAN_WIN_KEY_ATTACK:0u)==CEIMGS_GAME_OK);
                        capture_frame(game,"round2-encounters");
                        {
                            RastanEncounterSpawn spawn;
                            memset(&spawn,0,sizeof(spawn));spawn.choice=Rastan_EncounterChoiceForSlot(8u,12u);
                            spawn.spawnX=(uint16_t)(game->play->player.posX+40u);
                            spawn.spawnY=(uint16_t)(game->play->player.posY+28u);
                            game->play->encounterContext.dispatch(&spawn,game->play->encounterContext.user);
                            for(unsigned i=0u;i<20u;++i)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                            capture_frame(game,"round2-goat");
                            for(unsigned i=0u;i<200u;++i) {
                                uint32_t keys=RASTAN_WIN_KEY_RIGHT|RASTAN_WIN_KEY_ATTACK;
                                if(i%40u<12u)keys|=RASTAN_WIN_KEY_ACTION;
                                CHECK(CeimGS_GameFrame(game,keys)==CEIMGS_GAME_OK);
                            }
                            capture_frame(game,"round2-opening-travel");
                        /* Reproduce operator error6 position. Coordinates are the
                         * observed report, not new production placement data. */
                        game->play->player.posX=0x02A8u;game->play->player.posY=0x0126u;
                        /* Injection must also publish previous player position;
                         * a teleport is not a legitimate scroll displacement. */
                        game->play->camera.oldPlayerX=0x02A8u;game->play->camera.oldPlayerY=0x0126u;
                        for(unsigned i=0u;i<20u;++i) {
                            int status=CeimGS_GameFrame(game,0u);
                            if(status!=CEIMGS_GAME_OK)fprintf(stderr,"water fixture: error%u addr%x type%x memory%u\n",game->play->error,game->play->errorAddress,game->play->errorType,game->session->memoryErrors);
                            CHECK(status==CEIMGS_GAME_OK);
                        }
                        CHECK(game->play->error==0u);
                        {
                            unsigned water=0u;
                            for(unsigned i=1u;i<Rastan_DcbHighWaterCount();++i)
                                if(Rastan_DcbRead((RastanDcbIndex)(i*2u)).type==0x42u)++water;
                            CHECK(water>0u);
                        }
                        capture_frame(game,"round2-water");
                            printf("Round2 assisted opening travel: player %04X,%04X, fixed callbacks %u\n",
                                game->play->player.posX,game->play->player.posY,game->play->lastFixedCallback);
                        }
                        {
                            unsigned before=game->play->respawns;
                            RastanDcbView v=Rastan_DcbRead(0u);
                            v.life=0u;v.action1=0x18u;v.step1=0u;Rastan_DcbWrite(0u,&v);
                            game->play->player.life=0u;game->play->player.action1=0x18u;game->play->player.step1=0u;
                            game->session->health.pulseState=0u;
                            CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                            CHECK(game->session->heartbeatSuppressed);
                            for(unsigned i=0u;i<499u && game->play->respawns==before;++i)
                                CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                            CHECK(game->play->respawns==before+1u && game->session->newGame.phaseIndex==3u);
                            CHECK(game->play->player.life==48u && game->resources->stage.phase==3u &&
                                  !game->session->heartbeatSuppressed);
                        }
                        puts("Boss kill -> native delay -> narrative -> original round2 checkpoint, live encounters/travel and respawn verified");
                    }

                }
                puts("Original phase-2 transition/boss/music controlled fixture passed");
                puts("Original heartbeat and fortress-entry boundary fixture passed; full fortress traversal remains open");
                game->session->waveSound=NULL;game->session->sampledSound=NULL;game->session->audioServices=NULL;game->session->waveSoundUser=NULL;
                CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
                CHECK(game->resources->stage.phase==0u && game->session->newGame.phaseIndex==0u);

                for(unsigned frame=0;frame<600u;++frame) {
                    CHECK(CeimGS_GameFrame(game,frame%16u<8u?RASTAN_WIN_KEY_ATTACK:0u)==CEIMGS_GAME_OK);
                }
                CHECK(game->play->encountersSpawned>0u && game->play->outdoorSteps>0u);
                {
                    unsigned palette=game->resources->resident02[0x1E25u]|((unsigned)game->resources->resident02[0x1E26u]<<8u);
                    CHECK(palette==0x216Bu);
                    CHECK(memcmp(game->visibleE1+0x9E20u,game->resources->resident02+palette,32u)==0);
                    for(unsigned row=24u;row<184u;++row)CHECK((game->visibleE1[0x9D00u+row]&15u)==1u);
                }
                capture_frame(game,"outdoor");
                printf("Outdoor natural encounters=%u actor updates=%u\n",game->play->encountersSpawned,game->play->outdoorSteps);
                for(unsigned choice=0;choice<16u;choice+=4u) {
                    RastanEncounterSpawn spawn;
                    CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
                    memset(&spawn,0,sizeof(spawn));spawn.choice=Rastan_EncounterChoiceForSlot(4u,(uint16_t)choice);
                    spawn.spawnX=(uint16_t)(game->play->player.posX+48u);spawn.spawnY=(uint16_t)(game->play->player.posY+20u);
                    game->play->encounterContext.dispatch(&spawn,game->play);
                    for(unsigned frame=0;frame<120u;++frame)CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_ATTACK)==CEIMGS_GAME_OK);
                    CHECK(game->play->outdoorSteps>0u);
                }
                puts("Four outdoor constructor/scheduler/render families exercised in production fixtures");
                /* P.01b.1: test-only constructor in the real production
                 * level; actual GameFrame owns dispatch/capture/drain.
                 * The current upper and lower body share one translation. */
                for(unsigned enhanced=0u;enhanced<2u;++enhanced) {
                    CeimGS_GameSetGameplayEnhanced(game,enhanced);
                    CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
                    CeimGSPlay *p=game->play;
                    p->invulnerable=1u;
                    const int16_t x=(int16_t)(p->camera.virtualX+64u),
                        y=(int16_t)(p->camera.virtualY+80u);
                    RastanDcbIndex enemy=Rastan_GreenWarriorConstruct(x,(int16_t)(y+20),x);
                    CHECK(enemy!=RASTAN_DCB_INVALID_INDEX);
                    RastanDcbView v=Rastan_DcbRead(enemy);
                    v.action1=RAST_GROUND_WARRIOR_LEAP_RISE;v.step1=0u;
                    v.xtra1=2u;v.face=0x8000u;
                    Rastan_DcbWrite(enemy,&v);
                    uint16_t lastX=(uint16_t)x,lastY=(uint16_t)y;
                    for(unsigned tick=0u;tick<2u;++tick) {
                        CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                        v=Rastan_DcbRead(enemy);
                        CHECK(v.type==RAST_GREEN_WARRIOR_TYPE);
                        CeimGSActorPresentationSample *sample=NULL;
                        for(unsigned i=0u;i<p->scene.actorCount;++i)
                            if(p->scene.actors[i].dcb==enemy)sample=&p->scene.actors[i];
                        CHECK(sample!=NULL && sample->type==RAST_GREEN_WARRIOR_TYPE);
                        CHECK(sample->x==(uint16_t)v.x && sample->y==(uint16_t)v.y &&
                              sample->entryX==lastX && sample->entryY==lastY &&
                              sample->timer==v.timer && sample->entryAction==RAST_GROUND_WARRIOR_LEAP_RISE);
                        CHECK(sample->queue==2u && sample->end==sample->first+2u &&
                              sample->end<=p->scene.queues.countBytes[2]/2u);
                        CHECK(p->scene.queues.entry[2][sample->first].screenAddress==
                              p->scene.queues.entry[2][sample->first+1u].screenAddress);
                        CHECK(sample->previousX==(tick==0u?sample->x:lastX) &&
                              sample->previousY==(tick==0u?sample->y:lastY));
                        CHECK(presentation_matches(game));
                        if(tick==1u) {
                            uint8_t *smooth=malloc(65536u),*current=malloc(65536u);
                            CHECK(smooth!=NULL && current!=NULL);
                            /* Isolate the target's contribution without changing
                             * camera, animation, other actors or gameplay. */
                            CHECK(CeimGS_PlayPresent(p,500u,smooth));
                            sample->previousX=sample->x;sample->previousY=sample->y;
                            CHECK(CeimGS_PlayPresent(p,500u,current));
                            sample->previousX=lastX;sample->previousY=lastY;
                            CHECK(memcmp(smooth,current,65536u)!=0);
                            RastanDcbView after=Rastan_DcbRead(enemy);
                            CHECK(memcmp(&after,&v,sizeof(v))==0);
                            free(smooth);free(current);
                        }
                        lastX=sample->x;lastY=sample->y;
                    }
                }
                CeimGS_GameSetGameplayEnhanced(game,0u);
                /* T.13f.1: compare all authored warrior records to resident02,
                 * and exercise both real offscreen conversion owners. */
                for(unsigned family=0u;family<2u;++family) {
                    CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
                    const uint8_t *raw=game->resources->resident02;
                    const RastanCollisionBodyRecord *body=family?
                        &g_rastanSwordWarriorBodyTemplate:&g_rastanGreenWarriorBodyTemplate;
                    const uint16_t words[]={body->originX,body->originY,(uint16_t)body->bodyLeft,
                        (uint16_t)body->bodyRight,(uint16_t)body->bodyTop,(uint16_t)body->bodyBottom,
                        body->channel0CDamage,body->channel0EDamage};
                    const unsigned addr=family?0xA8F1u:0xA393u;
                    for(unsigned i=0u;i<8u;++i)
                        CHECK(words[i]==(uint16_t)(raw[addr+2u*i]|((uint16_t)raw[addr+2u*i+1u]<<8u)));
                    for(unsigned face=0u;face<2u;++face)for(unsigned frame=0u;frame<10u;++frame) {
                        const RastanCollisionSecondaryRecord *q=&g_rastanGroundWarriorAttackHitbox[face][frame];
                        const int16_t w[]={q->left,q->right,q->top,q->bottom,q->impactX,q->impactY};
                        const unsigned offset=0xA0E3u+face*0x78u+frame*12u;
                        for(unsigned i=0u;i<6u;++i)
                            CHECK((uint16_t)w[i]==(uint16_t)(raw[offset+2u*i]|((uint16_t)raw[offset+2u*i+1u]<<8u)));
                    }
                    const int16_t x=(int16_t)(game->play->player.posX+256u);
                    const int16_t y=(int16_t)game->play->player.posY;
                    RastanDcbIndex d=family?
                        Rastan_SwordWarriorConstruct(x,(int16_t)(y+24), (int16_t)game->play->player.posX):
                        Rastan_GreenWarriorConstruct(x,(int16_t)(y+20), (int16_t)game->play->player.posX);
                    CHECK(d!=RASTAN_DCB_INVALID_INDEX);
                    RastanDcbView v=Rastan_DcbRead(d);
                    v.action1=family?0u:4u;v.step1=0u;Rastan_DcbWrite(d,&v);
                    const unsigned active=Rastan_DcbActiveCount(),kills=game->play->enemyKills,
                        rolls=game->play->randomDropRolls;
                    const uint32_t score=game->play->score.score;
                    const uint16_t pending=game->play->engine.rodPendingEnemyType;
                    const unsigned waves=game->session->waveSoundRequests;
                    Rastan_DrawQueuesReset(&game->play->queues);
                    game->play->fixed.dcbDispatch(d,family?0x1Eu:2u,4u,game->play);
                    v=Rastan_DcbRead(d);
                    CHECK(v.type==6u && v.priority==3u && v.step1==0u && v.x==x && v.y==y);
                    CHECK(Rastan_DcbActiveCount()==active && game->play->enemyKills==kills &&
                          game->play->randomDropRolls==rolls && game->play->score.score==score);
                    CHECK(game->play->engine.rodPendingEnemyType==pending && game->session->waveSoundRequests==waves);
                    for(unsigned i=0u;i<32u && Rastan_DcbRead(d).type==6u;++i) {
                        Rastan_DrawQueuesReset(&game->play->queues);
                        game->play->fixed.dcbDispatch(d,6u,6u,game->play);
                    }
                    CHECK(Rastan_DcbRead(d).type==0xFFFFu && Rastan_DcbActiveCount()==active-1u);
                    CHECK(game->play->error==0u);
                }
                /* T.13f.4: original Fish, rock and all directional burst
                 * descriptors, using real runtime record builders. */
                {
                    const uint8_t *raw=game->resources->resident02;
                    RastanCollisionBodyRecord fish=Rastan_FishBuildCollisionBody(NULL);
                    const uint16_t words[]={fish.originX,fish.originY,(uint16_t)fish.bodyLeft,
                        (uint16_t)fish.bodyRight,(uint16_t)fish.bodyTop,(uint16_t)fish.bodyBottom,
                        fish.channel0CDamage,fish.channel0EDamage};
                    for(unsigned i=0u;i<8u;++i)
                        CHECK(words[i]==(uint16_t)(raw[0x7698u+2u*i]|
                            ((uint16_t)raw[0x7699u+2u*i]<<8u)));
                    const RastanRockCollisionBox *r=&g_rastanRockCollisionBox;
                    const uint16_t rockWords[]={(uint16_t)r->left,(uint16_t)r->right,
                        (uint16_t)r->top,(uint16_t)r->bottom,r->raw0C,r->raw0E};
                    for(unsigned i=0u;i<6u;++i)
                        CHECK(rockWords[i]==(uint16_t)(raw[0x6537u+2u*i]|
                            ((uint16_t)raw[0x6538u+2u*i]<<8u)));
                    for(unsigned face=0u;face<2u;++face)for(unsigned phase=0u;phase<7u;++phase) {
                        RastanDcbView v={0};v.type=0x68u;v.action1=2u;
                        v.face=face?0x8000u:0u;v.step1=(uint16_t)(phase*2u);
                        RastanFlameBurstPhase p=Rastan_FlameBurstAdvance(&v);
                        unsigned k=2u*(face*7u+phase);
                        CHECK(p.active && p.phase==phase);
                        CHECK((uint16_t)p.x0==(uint16_t)(raw[0x7DA3u+k]|((uint16_t)raw[0x7DA4u+k]<<8u)));
                        CHECK((uint16_t)p.x1==(uint16_t)(raw[0x7DBFu+k]|((uint16_t)raw[0x7DC0u+k]<<8u)));
                        CHECK(p.y0==-4 && p.y1==9 && p.damage0C==0u && p.damage0E==8u);
                    }
                }
                /* T.13f.3: compare every original flying body and
                 * secondary record against the production tables. */
                {
                    const uint8_t *raw=game->resources->resident02;
                    RastanCollisionBodyRecord body=Rastan_PursuitFlyerBuildCollisionBody(NULL);
                    const RastanCollisionBodyRecord *records[]={&body,&body,&g_rastanPestBodyTemplate};
                    const unsigned addr[]={0xBD69u,0xC257u,0xC5DDu};
                    for(unsigned k=0u;k<3u;++k) {
                        const RastanCollisionBodyRecord *b=records[k];
                        const uint16_t w[]={b->originX,b->originY,(uint16_t)b->bodyLeft,
                            (uint16_t)b->bodyRight,(uint16_t)b->bodyTop,(uint16_t)b->bodyBottom,
                            b->channel0CDamage,b->channel0EDamage};
                        for(unsigned i=0u;i<8u;++i)
                            CHECK(w[i]==(uint16_t)(raw[addr[k]+2u*i]|
                                ((uint16_t)raw[addr[k]+2u*i+1u]<<8u)));
                    }
                    for(unsigned family=0u;family<2u;++family)
                    for(unsigned face=0u;face<2u;++face)for(unsigned phase=0u;phase<7u;++phase) {
                        const RastanCollisionSecondaryRecord *q=&g_rastanPursuitFlyerAttackHitbox[face][phase];
                        const int16_t w[]={q->left,q->right,q->top,q->bottom,q->impactX,q->impactY};
                        const unsigned offset=(family?0xBF22u:0xB9ECu)+84u*face+12u*phase;
                        for(unsigned i=0u;i<6u;++i)
                            CHECK((uint16_t)w[i]==(uint16_t)(raw[offset+2u*i]|
                                ((uint16_t)raw[offset+2u*i+1u]<<8u)));
                    }
                }
                /* E.01b: real pursuit dispatch, both directions, all four wing
                 * lists. Reuse an identical native pose for each comparison. */
                for(unsigned face=0u;face<2u;++face) {
                    static const unsigned wingLocals[4][3]={{9u,8u,0u},{10u,11u,12u},{13u,14u,15u},{16u,17u,0u}};
                    CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
                    CeimGSPlay *p=game->play;
                    const int16_t x=(int16_t)(p->camera.virtualX+64u);
                    const int16_t y=(int16_t)(p->camera.virtualY+80u);
                    RastanDcbView player=Rastan_DcbRead(0u);
                    player.x=(int16_t)(x+200);player.y=y;player.action1=0x18u;
                    Rastan_DcbWrite(0u,&player);
                    RastanDcbIndex d=Rastan_PursuitFlyerConstruct(RAST_PURSUIT_FLYER_WINGED_MAN,x,y,player.x);
                    CHECK(d!=RASTAN_DCB_INVALID_INDEX);
                    RastanDcbView start=Rastan_DcbRead(d),original;
                    start.action1=0u;start.action2=0u;start.xtra2=0u;
                    start.face=face?0x8000u:0u;start.xtra1=face?2u:0xFFFEu;
                    const unsigned base=game->resources->shapeTables.groupBase[16u]|start.face;
                    CeimGS_GameSetGameplayEnhanced(game,0u);
                    Rastan_DcbWrite(d,&start);Rastan_DrawQueuesReset(&p->queues);
                    const unsigned samplesBefore=p->pendingActorCount;
                    p->fixed.dcbDispatch(d,0x4Eu,4u,p);
                    original=Rastan_DcbRead(d);
                    /* P.01a: production compositor owns exactly its native
                     * multipart queue range and the actual post-motion pose. */
                    CHECK(p->pendingActorCount==samplesBefore+1u);
                    const CeimGSActorPresentationSample *sample=&p->pendingActors[samplesBefore];
                    CHECK(sample->dcb==d && sample->type==0x4Eu &&
                          sample->x==(uint16_t)original.x && sample->y==(uint16_t)original.y &&
                          sample->timer==original.timer && sample->frame==p->engine.frameCounter);
                    CHECK(sample->queue==2u && sample->first==0u && sample->end==5u);
                    CHECK(p->error==0u && original.type==0x4Eu && p->queues.countBytes[2]==10u);
                    CHECK(p->queues.entry[2][0].compiledShapeToken==base+1u);
                    CHECK(p->queues.entry[2][1].compiledShapeToken==base);
                    CHECK(p->queues.entry[2][2].compiledShapeToken==base+9u);
                    CHECK(p->queues.entry[2][3].compiledShapeToken==base+8u);
                    CHECK(p->queues.entry[2][4].compiledShapeToken==base+7u);
                    for(unsigned pose=0u;pose<4u;++pose) {
                        /* Choose the clock phase accounting for the slot offset. */
                        static const unsigned phases[]={0u,2u,3u,4u};
                        p->engine.frameCounter=(uint16_t)((phases[pose]+8u-((unsigned)d/2u)%8u)%8u);
                        CeimGS_GameSetGameplayEnhanced(game,1u);
                        Rastan_DcbWrite(d,&start);Rastan_DrawQueuesReset(&p->queues);
                        p->fixed.dcbDispatch(d,0x4Eu,4u,p);
                        RastanDcbView after=Rastan_DcbRead(d);
                        const unsigned count=(pose==1u || pose==2u)?3u:2u;
                        CHECK(p->error==0u && p->queues.countBytes[2]==2u*(3u+count));
                        CHECK(after.x==original.x && after.y==original.y && after.life==original.life &&
                              after.action1==original.action1 && after.action2==original.action2 &&
                              after.step1==original.step1 && after.step2==original.step2 &&
                              after.xtra1==original.xtra1 && after.xtra2==original.xtra2 &&
                              after.face==original.face);
                        CHECK(p->queues.entry[2][0].compiledShapeToken==base+1u &&
                              p->queues.entry[2][1].compiledShapeToken==base);
                        for(unsigned part=0u;part<count;++part)
                            CHECK(p->queues.entry[2][2u+part].compiledShapeToken==base+wingLocals[pose][part]);
                        CHECK(p->queues.entry[2][2u+count].compiledShapeToken==base+7u);
                    }
                    CeimGS_GameSetGameplayEnhanced(game,0u);
                    Rastan_DcbWrite(d,&start);Rastan_DrawQueuesReset(&p->queues);
                    p->fixed.dcbDispatch(d,0x4Eu,4u,p);
                    CHECK(p->error==0u && p->queues.countBytes[2]==10u &&
                          p->queues.entry[2][2].compiledShapeToken==base+9u);
                }
                /* E.04d: Harpie uses its own $C0B8/$C0C0/$C0C8 lists,
                 * with the same optional flap phase as Winged Man.
                 * Compare actual queue tokens against the private resident
                 * lists; this does not assert visual artwork alignment. */
                for(unsigned facing=0u;facing<2u;++facing) {
                    CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
                    CeimGSPlay *p=game->play;
                    const uint8_t *raw=game->resources->resident02;
                    const int16_t x=(int16_t)(p->camera.virtualX+64u),
                        y=(int16_t)(p->camera.virtualY+80u);
                    RastanDcbView player=Rastan_DcbRead(0u);
                    player.x=(int16_t)(x+200);player.y=y;player.action1=0x18u;
                    Rastan_DcbWrite(0u,&player);
                    const RastanDcbIndex d=Rastan_PursuitFlyerConstruct(RAST_PURSUIT_FLYER_BAT,x,y,player.x);
                    CHECK(d!=RASTAN_DCB_INVALID_INDEX);
                    RastanDcbView start=Rastan_DcbRead(d);
                    start.action1=0u;start.action2=0u;start.xtra2=0u;
                    start.face=facing?0x8000u:0u;start.xtra1=facing?2u:0xFFFEu;
                    const unsigned second=facing?0xC0C8u:0xC0C0u;
                    const unsigned idle=(unsigned)raw[second]|((unsigned)raw[second+1u]<<8u);
                    unsigned distinct=0u;
                    for(unsigned mode=0u;mode<2u;++mode) {
                        CeimGS_GameSetGameplayEnhanced(game,mode);
                        for(unsigned pose=0u;pose<4u;++pose) {
                            static const unsigned phases[]={0u,2u,3u,4u};
                            p->engine.frameCounter=(uint16_t)((phases[pose]+8u-((unsigned)d/2u)%8u)%8u);
                            Rastan_DcbWrite(d,&start);Rastan_DrawQueuesReset(&p->queues);
                            p->pendingActorCount=0u;
                            p->fixed.dcbDispatch(d,RAST_BAT_TYPE,4u,p);
                            CHECK(p->error==0u);
                            const RastanDcbView after=Rastan_DcbRead(d);
                            CHECK(after.type==RAST_BAT_TYPE && after.life==start.life &&
                                  after.x==(int16_t)(start.x+2*(int16_t)start.xtra1) &&
                                  after.action2==0u && after.step1==1u && after.xtra2==1u);
                            const unsigned wingAddress=second+(mode?pose*2u:0u);
                            const unsigned wingList=(unsigned)raw[wingAddress]|
                                ((unsigned)raw[wingAddress+1u]<<8u);
                            if(mode && wingList!=idle)++distinct;
                            const unsigned tables[]={0xC0B8u,wingAddress};
                            unsigned entry=0u;
                            for(unsigned layer=0u;layer<2u;++layer) {
                                unsigned list=(unsigned)raw[tables[layer]]|
                                    ((unsigned)raw[tables[layer]+1u]<<8u);
                                unsigned n=0u;
                                for(;n<32u;++n,list+=6u) {
                                    CHECK(list+5u<65536u);
                                    const uint16_t shape=(uint16_t)(raw[list+4u]|
                                        ((uint16_t)raw[list+5u]<<8u));
                                    if((int16_t)shape<0)break;
                                    const unsigned token=(game->resources->shapeTables.groupBase[shape>>8]+
                                        (shape&255u))|start.face;
                                    CHECK(entry<p->queues.countBytes[2]/2u);
                                    CHECK(p->queues.entry[2][entry++].compiledShapeToken==token);
                                }
                                CHECK(n<32u);
                            }
                            CHECK(entry==p->queues.countBytes[2]/2u);
                        }
                    }
                    CHECK(distinct>0u);
                    CeimGS_GameSetGameplayEnhanced(game,0u);
                }
                /* P.01c.2: large bat uses the real production scheduler
                 * and capture/replay path for consecutive live frames. */
                for(unsigned facing=0u;facing<2u;++facing) {
                    CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
                    CeimGSPlay *p=game->play;
                    p->invulnerable=1u;
                    const int16_t x=(int16_t)(p->camera.virtualX+64u),
                        y=(int16_t)(p->camera.virtualY+64u);
                    RastanDcbIndex bat=Rastan_PursuitFlyerConstruct(RAST_PURSUIT_FLYER_BAT,x,y,
                        (int16_t)(x+(facing?64:-64)));
                    CHECK(bat!=RASTAN_DCB_INVALID_INDEX);
                    uint16_t lastX=(uint16_t)x,lastY=(uint16_t)y;
                    for(unsigned tick=0u;tick<2u;++tick) {
                        CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                        const RastanDcbView v=Rastan_DcbRead(bat);
                        CHECK(v.type==RAST_BAT_TYPE);
                        const CeimGSActorPresentationSample *sample=NULL;
                        for(unsigned i=0u;i<p->scene.actorCount;++i)
                            if(p->scene.actors[i].dcb==bat)sample=&p->scene.actors[i];
                        CHECK(sample!=NULL && sample->type==RAST_BAT_TYPE);
                        CHECK(sample->entryX==lastX && sample->entryY==lastY &&
                              sample->x==(uint16_t)v.x && sample->y==(uint16_t)v.y &&
                              sample->queue==2u && sample->end>sample->first &&
                              sample->end<=p->scene.queues.countBytes[2]/2u);
                        CHECK(sample->previousX==(tick==0u?sample->x:lastX) &&
                              sample->previousY==(tick==0u?sample->y:lastY));
                        CHECK(presentation_matches(game));
                        lastX=sample->x;lastY=sample->y;
                    }
                }
                /* E.01c.2: native versus active enhanced retreat, using
                 * identical live player and controller state. */
                {
                    CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
                    CeimGSPlay *p=game->play;
                    int16_t x=(int16_t)(p->camera.virtualX+60u),y=(int16_t)(p->camera.virtualY+80u);
                    RastanDcbView player=Rastan_DcbRead(0u);
                    player.x=(int16_t)(x+64);player.y=(int16_t)(y+60);
                    player.life=48u;player.action1=0u;Rastan_DcbWrite(0u,&player);
                    RastanDcbIndex d=Rastan_PursuitFlyerConstruct(RAST_PURSUIT_FLYER_WINGED_MAN,x,y,player.x);
                    CHECK(d!=RASTAN_DCB_INVALID_INDEX);
                    RastanDcbView start=Rastan_DcbRead(d);
                    p->engine.frameCounter=100u;
                    RastanRngState rngBefore=p->session->rng;
                    CeimGS_GameSetGameplayEnhanced(game,0u);
                    Rastan_DrawQueuesReset(&p->queues);p->fixed.dcbDispatch(d,0x4Eu,4u,p);
                    RastanDcbView native=Rastan_DcbRead(d);
                    RastanRngState rngAfter=p->session->rng;
                    CHECK(p->error==0u && native.x==x+2 && native.y==y);
                    p->session->rng=rngBefore;
                    Rastan_DcbWrite(d,&start);Rastan_DrawQueuesReset(&p->queues);
                    CeimGS_GameSetGameplayEnhanced(game,1u);
                    CeimGSWingedManActor *actor=&p->wingedActors[d/2u];
                    actor->valid=1u;actor->frame=99u;actor->timer=(uint16_t)(start.timer+1u);
                    actor->tactic=CEIMGS_WING_OPPORTUNIST;actor->retreat=16u;
                    p->fixed.dcbDispatch(d,0x4Eu,4u,p);
                    RastanDcbView enhanced=Rastan_DcbRead(d);
                    CHECK(p->error==0u && enhanced.x==x-2 && enhanced.y==y-1 && enhanced.life==native.life);
                    CHECK(memcmp(&p->session->rng,&rngAfter,sizeof(rngAfter))==0);
                    CHECK(Rastan_DcbRead(0u).x==player.x && Rastan_DcbRead(0u).y==player.y);
                    CeimGS_GameSetGameplayEnhanced(game,0u);
                    CHECK(p->gameplayMode==CEIMGS_GAMEPLAY_ORIGINAL && p->enhancedRulesUsed==1u);
                }
                /* E.01c.3: two real Winged Man dispatches in the same
                 * gameplay frame must allocate different personalities. */
                {
                    CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
                    CeimGSPlay *p=game->play;
                    const int16_t x=(int16_t)(p->camera.virtualX+60u);
                    const int16_t y=(int16_t)(p->camera.virtualY+80u);
                    RastanDcbView player=Rastan_DcbRead(0u);
                    player.x=(int16_t)(x+64);player.y=y;player.action1=0x18u;
                    Rastan_DcbWrite(0u,&player);
                    RastanDcbIndex a=Rastan_PursuitFlyerConstruct(RAST_PURSUIT_FLYER_WINGED_MAN,x,y,player.x);
                    RastanDcbIndex b=Rastan_PursuitFlyerConstruct(RAST_PURSUIT_FLYER_WINGED_MAN,(int16_t)(x+8),y,player.x);
                    CHECK(a!=RASTAN_DCB_INVALID_INDEX && b!=RASTAN_DCB_INVALID_INDEX);
                    CeimGS_GameSetGameplayEnhanced(game,1u);
                    Rastan_DrawQueuesReset(&p->queues);p->fixed.dcbDispatch(b,0x4Eu,4u,p);
                    Rastan_DrawQueuesReset(&p->queues);p->fixed.dcbDispatch(a,0x4Eu,4u,p);
                    CHECK(p->error==0u && p->wingedActors[a/2u].valid && p->wingedActors[b/2u].valid);
                    CHECK(p->wingedActors[a/2u].tactic!=p->wingedActors[b/2u].tactic);
                    CeimGS_GameSetGameplayEnhanced(game,0u);
                }
                /* T.13f.5: actual overlay-fighter dispatch retirement.
                 * Ledge-start frame zero has a pre-motion body/window check
                 * for all three families; no dependency on fake ground. */
                for(unsigned family=0u;family<3u;++family) {
                    static const uint16_t types[]={0x2Au,0x4Cu,0x62u};
                    CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
                    const int16_t px=(int16_t)game->play->player.posX;
                    const int16_t x=(int16_t)(px+256),y=(int16_t)game->play->player.posY;
                    RastanDcbIndex d=family==0u?
                        Rastan_DcbbConstruct(x,(int16_t)(y+25),px,0u):
                        family==1u?Rastan_GoatConstruct(x,(int16_t)(y+28),px):
                        Rastan_SkeletonConstruct(x,(int16_t)(y+26),px);
                    CHECK(d!=RASTAN_DCB_INVALID_INDEX);
                    RastanDcbView v=Rastan_DcbRead(d);
                    v.action1=8u;v.step1=0u;Rastan_DcbWrite(d,&v);
                    const unsigned active=Rastan_DcbActiveCount(),kills=game->play->enemyKills,
                        rolls=game->play->randomDropRolls,waves=game->session->waveSoundRequests;
                    const uint32_t score=game->play->score.score;
                    const uint16_t pending=game->play->engine.rodPendingEnemyType;
                    Rastan_DrawQueuesReset(&game->play->queues);
                    game->play->fixed.dcbDispatch(d,types[family],4u,game->play);
                    v=Rastan_DcbRead(d);
                    CHECK(v.type==6u && v.priority==3u && v.step1==0u && v.x==x && v.y==y);
                    CHECK(Rastan_DcbActiveCount()==active && game->play->enemyKills==kills &&
                          game->play->randomDropRolls==rolls && game->play->score.score==score);
                    CHECK(game->play->engine.rodPendingEnemyType==pending && game->session->waveSoundRequests==waves);
                    for(unsigned i=0u;i<32u && Rastan_DcbRead(d).type==6u;++i) {
                        Rastan_DrawQueuesReset(&game->play->queues);
                        game->play->fixed.dcbDispatch(d,6u,6u,game->play);
                    }
                    CHECK(Rastan_DcbRead(d).type==0xFFFFu && Rastan_DcbActiveCount()==active-1u);
                    CHECK(game->play->error==0u);
                }
                /* T.13f.2: original records and same-slot retirement in
                 * Snake/Chimera production routes. */
                {
                    const uint8_t *raw=game->resources->resident02;
                    const RastanCollisionBodyRecord *records[]={
                        &g_rastanBugBodyTemplate,&g_rastanBugProjectileBodyTemplate,
                        &g_rastanChimeraBodyTemplate,&g_rastanChimeraFireballBodyTemplate};
                    const unsigned addr[]={0xB80Fu,0xB81Fu,0xB049u,0xB037u};
                    for(unsigned k=0u;k<4u;++k) {
                        const RastanCollisionBodyRecord *b=records[k];
                        const uint16_t words[]={b->originX,b->originY,(uint16_t)b->bodyLeft,
                            (uint16_t)b->bodyRight,(uint16_t)b->bodyTop,(uint16_t)b->bodyBottom,
                            b->channel0CDamage,b->channel0EDamage};
                        for(unsigned i=0u;i<8u;++i)
                            CHECK(words[i]==(uint16_t)(raw[addr[k]+2u*i]|
                                ((uint16_t)raw[addr[k]+2u*i+1u]<<8u)));
                    }
                }
                for(unsigned family=0u;family<2u;++family) {
                    CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
                    const int16_t px=(int16_t)game->play->player.posX;
                    const int16_t x=(int16_t)(px+256),y=(int16_t)game->play->player.posY;
                    RastanDcbIndex d=family?
                        Rastan_ChimeraConstruct(x,(int16_t)(y+20),px):
                        Rastan_SnakeConstruct(x,y,px);
                    CHECK(d!=RASTAN_DCB_INVALID_INDEX);
                    RastanDcbView v=Rastan_DcbRead(d);
                    v.action1=0u;Rastan_DcbWrite(d,&v);
                    const unsigned active=Rastan_DcbActiveCount(),kills=game->play->enemyKills,
                        rolls=game->play->randomDropRolls,waves=game->session->waveSoundRequests;
                    const uint32_t score=game->play->score.score;
                    const uint16_t pending=game->play->engine.rodPendingEnemyType;
                    Rastan_DrawQueuesReset(&game->play->queues);
                    game->play->fixed.dcbDispatch(d,family?0x26u:0x40u,4u,game->play);
                    v=Rastan_DcbRead(d);
                    CHECK(v.type==6u && v.priority==3u && v.step1==0u && v.x==x && v.y==y);
                    CHECK(Rastan_DcbActiveCount()==active && game->play->enemyKills==kills &&
                          game->play->randomDropRolls==rolls && game->play->score.score==score);
                    CHECK(game->play->engine.rodPendingEnemyType==pending && game->session->waveSoundRequests==waves);
                    for(unsigned i=0u;i<32u && Rastan_DcbRead(d).type==6u;++i) {
                        Rastan_DrawQueuesReset(&game->play->queues);
                        game->play->fixed.dcbDispatch(d,6u,6u,game->play);
                    }
                    CHECK(Rastan_DcbRead(d).type==0xFFFFu && Rastan_DcbActiveCount()==active-1u);
                    CHECK(game->play->error==0u);
                }
                CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
                {
                    /* T.12g actual production encounter dispatch uses the
                     * table's B059 entry, and B650 retires through $39CB. */
                    RastanEncounterSpawn spawn={0};
                    RastanDcbIndex d=RASTAN_DCB_INVALID_INDEX;
                    RastanDcbView v;
                    CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
                    spawn.choice=Rastan_EncounterChoiceForSlot(4u,12u);
                    spawn.spawnX=(uint16_t)(game->play->player.posX+128u);
                    spawn.spawnY=(uint16_t)(((game->play->player.posY+27u)&0xFFE0u)-1u);
                    CHECK(spawn.choice.shippingTarget==0xB059u);
                    game->play->encounterContext.dispatch(&spawn,game->play);
                    for(unsigned slot=1u;slot<Rastan_DcbHighWaterCount();++slot)
                        if(Rastan_DcbRead((RastanDcbIndex)(slot*2u)).type==0x20u)d=(RastanDcbIndex)(slot*2u);
                    CHECK(d!=RASTAN_DCB_INVALID_INDEX);
                    v=Rastan_DcbRead(d);
                    CHECK((uint16_t)v.x==spawn.spawnX && (uint16_t)v.y==(uint16_t)(spawn.spawnY-20u));
                    {
                        unsigned active=Rastan_DcbActiveCount(),kills=game->play->enemyKills,
                            rolls=game->play->randomDropRolls;
                        uint32_t score=game->play->score.score;
                        /* Attack/draw state reaches B600 directly; use a
                         * controlled far player X to isolate retirement. */
                        v.action1=0u;Rastan_DcbWrite(d,&v);
                        game->play->player.posX=(uint16_t)(v.x+256);
                        Rastan_DrawQueuesReset(&game->play->queues);
                        game->play->fixed.dcbDispatch(d,0x20u,4u,game->play);
                        v=Rastan_DcbRead(d);
                        CHECK(v.type==6u && v.priority==3u && v.step1==0u);
                        CHECK(Rastan_DcbActiveCount()==active && game->play->enemyKills==kills &&
                              game->play->randomDropRolls==rolls && game->play->score.score==score);
                        for(unsigned i=0u;i<32u && Rastan_DcbRead(d).type==6u;++i) {
                            Rastan_DrawQueuesReset(&game->play->queues);
                            game->play->fixed.dcbDispatch(d,6u,6u,game->play);
                        }
                        CHECK(Rastan_DcbRead(d).type==0xFFFFu && Rastan_DcbActiveCount()==active-1u);
                        CHECK(game->play->error==0u);
                    }
                    CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
                }
                {
                    RastanManyArmedBugSchedulerContext c;RastanDcbView v;
                    RastanDcbIndex d=Rastan_ManyArmedBugConstruct((int16_t)game->play->player.posX,(int16_t)game->play->player.posY,(int16_t)game->play->player.posX);
                    CHECK(d!=RASTAN_DCB_INVALID_INDEX);
                    memset(&c,0,sizeof(c));c.playerX=(int16_t)game->play->player.posX;c.playerY=(int16_t)game->play->player.posY;
                    v=Rastan_DcbRead(d);v.action1=0u;v.action2=2u;v.step2=1u;v.xtra2=0u;Rastan_DcbWrite(d,&v);
                    CHECK(Rastan_ManyArmedBugScheduledStep(d,&c)==RAST_BUG_STEP_UPDATED);
                    CHECK(c.bodyShape==0x031Du && Rastan_DcbRead(d).step2==2u);
                    v=Rastan_DcbRead(d);v.step2=14u;Rastan_DcbWrite(d,&v);
                    CHECK(Rastan_ManyArmedBugScheduledStep(d,&c)==RAST_BUG_STEP_UPDATED);
                    v=Rastan_DcbRead(d);
                    CHECK(c.bodyShape==0x031Bu && v.action2==4u && v.xtra2==12u);
                }



            }

        }
        {
            const RastanRngReadTimeHex clock={0x1234u,0x7E10u,0x091Bu,3u};
            RastanDcbView player;RastanHighScoreEntryView entry;
            CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
            game->play->engine.reserveLives=0u;game->play->score.score=0u;
            game->play->player.life=0u;game->play->player.action1=0x18u;game->play->player.step1=0u;
            player=Rastan_DcbRead(0u);player.life=0u;player.action1=0x18u;player.step1=0u;Rastan_DcbWrite(0u,&player);
            for(unsigned i=0;i<300u && !game->play->continueState.active;++i)
                CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            CHECK(game->play->continueState.active && !game->sessionEnded);
            for(unsigned i=0;i<700u && !game->sessionEnded;++i)
                CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            CHECK(game->sessionEnded && game->play->error==0u && game->session->memoryErrors==0u);
            CHECK(game->attract.scene==RASTAN_ATTRACT_GAME_OVER);capture_frame(game,"game-over");
            {
                CeimGSMusic *ending=calloc(1u,sizeof(*ending));int16_t pcm[1024];unsigned nonzero=0;
                CHECK(ending!=NULL);CeimGS_MusicInitFrontend(ending,game->resources,0x1100u);
                CHECK(CeimGS_AttractTick(game,30000u));CHECK(game->attract.scene==RASTAN_ATTRACT_GAME_OVER);
                for(unsigned i=0;i<512u;++i) {
                    CeimGS_MusicRender(ending,pcm,1024u);
                    for(unsigned j=0;j<1024u;++j)if(pcm[j])++nonzero;
                }
                CHECK(ending->sampledAccepted==1u && ending->error==0u && nonzero>0u);
                for(unsigned i=0u;i<RASTAN_SFX_SLOT_COUNT;++i)CHECK((int16_t)ending->sfx.slotWord0[i]<0);
                free(ending);CeimGS_AttractGameOverAudioDone(game,1);
            }
            CHECK(CeimGS_AttractTick(game,999u));CHECK(game->attract.scene==RASTAN_ATTRACT_GAME_OVER);
            CHECK(CeimGS_AttractTick(game,1u));CHECK(game->attract.scene==RASTAN_ATTRACT_TITLE);
            CHECK(CeimGS_AttractTick(game,5000u));CHECK(game->attract.scene==RASTAN_ATTRACT_STORY);
            CHECK(CeimGS_GameMenuKey(game,0xB1u)==CEIMGS_GAME_SESSION_NOT_CONNECTED);
            CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
            CHECK(!game->sessionEnded && game->play->player.life==48u);
            CHECK(CeimGS_GameBeginReady(game));
            for(unsigned i=0;i<90u;++i)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            /* 80 units qualifies in rank five: verifies rank -> byte-offset
             * conversion and actual name edit/commit before frontend return. */
            game->play->score.score=80u;game->play->gameOverPending=1u;
            CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            CeimGS_AttractGameOverAudioDone(game,0);
            CHECK(CeimGS_AttractTick(game,4999u));CHECK(game->attract.scene==RASTAN_ATTRACT_GAME_OVER);
            CHECK(CeimGS_AttractTick(game,1u));
            CHECK(game->attract.scene==RASTAN_ATTRACT_NAME_ENTRY && game->attract.editor.rankIndex==4u);
            CHECK(CeimGS_AttractKey(game,0xDAu));CHECK(CeimGS_AttractKey(game,0x88u));
            CHECK(CeimGS_AttractKey(game,0xC1u));capture_frame(game,"name-entry");
            CHECK(CeimGS_AttractKey(game,0x8Du));CHECK(game->attract.scene==RASTAN_ATTRACT_TITLE);
            CHECK(Rastan_HighScoreReadEntry(&game->highScores,4u,&entry));
            CHECK(entry.score==80u && entry.nameLength==1u && entry.name[0]==0xC1u);
            CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
            game->play->score.score=100u;game->play->gameOverPending=1u;
            CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            CeimGS_AttractGameOverAudioDone(game,0);CHECK(CeimGS_AttractTick(game,5000u));
            CHECK(game->attract.scene==RASTAN_ATTRACT_NAME_ENTRY);
            CHECK(CeimGS_AttractTick(game,0u));CHECK(game->attract.editor.inactivityCounter==0u);
            CHECK(CeimGS_AttractTick(game,1000u));CHECK(game->attract.editor.inactivityCounter==360u);
            CHECK(CeimGS_AttractKey(game,0xC2u));CHECK(game->attract.editor.inactivityCounter==0u);
            CHECK(CeimGS_AttractTick(game,29999u));CHECK(game->attract.scene==RASTAN_ATTRACT_NAME_ENTRY);
            CHECK(CeimGS_AttractTick(game,1u));CHECK(game->attract.scene==RASTAN_ATTRACT_TITLE);
            /* Shared board: mixed mode enters the same ranking and the
             * original editor commits a persistent Enhanced suffix. */
            {
                RastanHighScoreBlock saved=game->highScores;
                CeimGS_GameSetGameplayEnhanced(game,1u);
                CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
                CeimGS_GameSetGameplayEnhanced(game,0u);
                CHECK(game->play->enhancedRulesUsed==1u);
                game->play->score.score=10000u;game->play->gameOverPending=1u;
                CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                CeimGS_AttractGameOverAudioDone(game,0);
                CHECK(CeimGS_AttractTick(game,5000u));
                CHECK(game->attract.scene==RASTAN_ATTRACT_NAME_ENTRY);
                CHECK(CeimGS_AttractKey(game,0xC1u));CHECK(CeimGS_AttractKey(game,0x8Du));
                CHECK(game->attract.scene==RASTAN_ATTRACT_TITLE);
                RastanHighScoreEntryView marked;
                CHECK(Rastan_HighScoreReadEntry(&game->highScores,0u,&marked));
                CHECK(marked.score==10000u && marked.nameLength==2u &&
                      marked.name[0]==0xC1u && marked.name[1]==CEIMGS_HIGHSCORE_ENHANCED_MARK);
                game->highScores=saved;
            }
            CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
            CHECK(game->play->enhancedRulesUsed==0u);
            CHECK(game->play->engine.dpB6==0x00E0u && game->play->engine.dpB8==0x0280u);
            game->play->invulnerable=1u;
            for(unsigned i=0u;i<700u && game->play->stallWaves==0u;++i)
                CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            CHECK(game->play->stallWaves==1u && game->play->engine.frameCounter==0x0280u);
            CHECK(game->play->pestResult.spawnAttempts==10u && game->play->pestResult.spawned==10u);
            CHECK(game->play->engine.dpB8==0x0140u && game->play->engine.dpB6==0x0070u && game->play->engine.dpBA==1u);
            capture_frame(game,"stall-bats");
            {
                unsigned captured=0u;
                CeimGSScene *scene=&game->play->scene;
                for(unsigned i=0u;i<scene->actorCount;++i) {
                    const CeimGSActorPresentationSample *sample=&scene->actors[i];
                    if(sample->type!=RAST_FLYING_PEST_TYPE ||
                       (sample->entryVariant!=0x18u && sample->entryVariant!=0x1Au))continue;
                    RastanDcbView v=Rastan_DcbRead(sample->dcb);
                    CHECK(v.type==RAST_FLYING_PEST_TYPE && v.xtra3==0x18u);
                    CHECK(sample->entryVariant==0x1Au && sample->previousX==sample->x &&
                          sample->previousY==sample->y && sample->x==(uint16_t)v.x &&
                          sample->y==(uint16_t)v.y && sample->end==sample->first+1u);
                    CHECK(sample->queue<RAST_DRAW_QUEUE_COUNT &&
                          sample->end<=scene->queues.countBytes[sample->queue]/2u);
                    ++captured;
                }
                CHECK(captured>0u && captured<=10u);
                CHECK(presentation_matches(game));
                unsigned before=game->play->stallWaves;
                game->play->engine.dpB4=0x013Fu;
                game->play->engine.dpBC=(uint16_t)(game->play->player.posX-0x70u);
                CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                CHECK(game->play->stallWaves==before && game->play->engine.dpB4==0u);
                game->play->engine.dpB4=0x013Fu;
                CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                CHECK(game->play->stallWaves==before+1u && game->play->pestResult.removedExisting>0u);
                unsigned replacements=0u;
                for(unsigned i=0u;i<scene->actorCount;++i) {
                    const CeimGSActorPresentationSample *sample=&scene->actors[i];
                    if(sample->type!=RAST_FLYING_PEST_TYPE ||
                       (sample->entryVariant!=0x18u && sample->entryVariant!=0x1Au))continue;
                    CHECK(sample->entryVariant==0x1Au && sample->previousX==sample->x &&
                          sample->previousY==sample->y);
                    ++replacements;
                }
                CHECK(replacements>0u && replacements<=10u);
                CHECK(presentation_matches(game));
            }
            {
                unsigned mostMoving=0u;
                for(unsigned tick=0u;tick<30u;++tick) {
                    CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                    CeimGSScene *scene=&game->play->scene;
                    unsigned moving=0u;
                    for(unsigned i=0u;i<scene->actorCount;++i) {
                        const CeimGSActorPresentationSample *sample=&scene->actors[i];
                        if(sample->type!=RAST_FLYING_PEST_TYPE ||
                       (sample->entryVariant!=0x18u && sample->entryVariant!=0x1Au))continue;
                        RastanDcbView v=Rastan_DcbRead(sample->dcb);
                        CHECK(v.type==RAST_FLYING_PEST_TYPE && v.xtra3==0x18u &&
                              sample->end==sample->first+1u);
                        if(sample->x!=sample->previousX || sample->y!=sample->previousY)++moving;
                    }
                    if(moving>mostMoving)mostMoving=moving;
                    if(moving>0u)CHECK(presentation_matches(game));
                }
                CHECK(mostMoving>=2u);
                printf("P.01c.1 timed swarm: up to %u simultaneous linked moving bats\n",mostMoving);
            }
            capture_frame(game,"stall-bats-active");
            puts("Production stall wave: first trigger at640 updates, ten bats, original escalation, progress reset and replacement verified");
            puts("Native name-entry timeout: 60Hz presentation clock, 30 seconds after last key, independent of gameplay");
            CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
            {
                RastanDcbView saved=Rastan_DcbRead(0u);
                for(unsigned face=0u;face<2u;++face)for(unsigned step=0u;step<3u;++step) {
                    RastanDcbView v=saved;RastanDrawQueues queues;RastanPlayerSlot0Context context=game->play->slot0;
                    RastanPlayerSlot0Result rendered;unsigned heads=0u;
                    v.action1=6u;v.action2=0u;v.step2=(uint16_t)(step*0x1000u);v.face=(uint16_t)(face*0x8000u);
                    Rastan_DcbWrite(0u,&v);Rastan_DrawQueuesReset(&queues);context.queues=&queues;
                    rendered=Rastan_PlayerSlot0ScheduledStep(0u,0u,&context);
                    CHECK(rendered.status==RAST_PLAYER_SLOT0_EXECUTED);
                    for(unsigned q=0u;q<RAST_DRAW_QUEUE_COUNT;++q)
                        for(unsigned e=0u;e<queues.countBytes[q]/2u;++e)
                            if(queues.entry[q][e].compiledShapeToken==(uint16_t)(0x0Eu|v.face))++heads;
                    CHECK(heads==1u);
                }
                Rastan_DcbWrite(0u,&saved);
            }
            game->play->player.life=17u;game->play->invulnerable=1u;
            game->play->player.ringState45E7=5000;
            game->play->engine.timer45E9=4000u;game->play->engine.timer45EB=3000u;
            game->resources->resident02[0x45E3u]=7u;game->resources->resident02[0x45E4u]=0u;
            game->resources->resident02[0x45E5u]=0u;game->resources->resident02[0x45E6u]=0u;
            game->play->player.posX=0x0FE8u;game->resources->resident02[0x9D2Bu]=0x48u;game->resources->resident02[0x9D2Cu]=0x71u;
            CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            CHECK(game->session->newGame.phaseIndex==1u && game->play->player.life==17u);
            game->play->player.posX=0x031Fu;game->resources->resident02[0x9D2Bu]=0x24u;game->resources->resident02[0x9D2Cu]=0x7Fu;
            CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            CHECK(game->session->newGame.phaseIndex==2u && game->play->player.life==17u);
            CHECK(CeimGS_PlaySkipSublevel(game->play));
            CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            CHECK(game->play->roundIntroActive);
            game->play->roundIntroAudioDone=1u;
            for(unsigned i=0u;i<59u;++i)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            CHECK(game->session->newGame.phaseIndex==3u && game->play->player.life==17u);
            /* Further sublevel skips are checked after round2/3 coverage below. */
            CHECK(game->play->player.ringState45E7>4900 && game->play->engine.timer45E9>3900u && game->play->engine.timer45EB>2900u);
            CHECK(game->resources->resident02[0x45E3u]==7u);
            {
                RastanDcbIndex fish=Rastan_FishConstruct((int16_t)(game->play->player.posX+32u),(int16_t)(game->play->player.posY+16u),128u,0u);
                CHECK(fish!=RASTAN_DCB_INVALID_INDEX);
                for(unsigned i=0u;i<160u;++i)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                CHECK(game->play->error==0u && game->session->memoryErrors==0u);
            }
            /* Exact position from operator error7, first static-rope region.
             * Publish prior coordinates with this test-only entrance injection. */
            game->play->player.posX=0x09EAu;game->play->player.posY=0x0106u;
            game->play->camera.oldPlayerX=0x09EAu;game->play->camera.oldPlayerY=0x0106u;
            game->play->camera.virtualX=0x09A2u;game->play->camera.virtualY=0x00D6u;
            game->play->scene.valid=0u;
            {
                RastanInitialViewportCall call=Rastan_BuildRespawnViewportCall(3u,0x09A2u,0x00D6u);
                RastanUpdateHRequest req={0};RastanUpdateHResult out;
                req.stackAddress=call.stackAddress;req.worldX=call.x;req.worldY=call.y;
                req.lineCount=160u;req.mapWidthBytes=game->resources->stage.widthBytes;
                CHECK(Rastan_UpdateHExecute(&req,game->play->camera.updateHReadWord,game->play->camera.updateHWriteWord,game->play,&out));
            }
            for(unsigned i=0u;i<180u;++i) {
                CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                CHECK(presentation_matches(game));
            }
            CHECK(game->play->fishSteps>0u);
            capture_frame(game,"round2-static-rope");
            {
                RastanDcbIndex rock=Rastan_FloatingRockConstruct((int16_t)(game->play->player.posX+24u),0x0126,0x0100u,0x0200u,0x0E08u);
                RastanDcbIndex boulder=Rastan_OscillatingBoulderConstruct((int16_t)(game->play->player.posX+48u),0x0126,0x0100u,0x0200u,0x0E09u);
                CHECK(rock!=RASTAN_DCB_INVALID_INDEX && boulder!=RASTAN_DCB_INVALID_INDEX);
                {
                    RastanDcbView v=Rastan_DcbRead(rock);
                    v.x=(int16_t)(game->play->player.posX-8u);v.y=(int16_t)(game->play->player.posY+33u);
                    v.action1=2u;v.step1=0x0200u;Rastan_DcbWrite(rock,&v);
                    game->play->player.rawA0=0;game->play->player.rawA4=0;
                    game->play->fixed.dcbDispatch(rock,0x44u,0u,game->play);
                    CHECK(game->play->player.rawA0==1 && game->play->player.rawA4<0);
                    CHECK((uint16_t)game->play->player.rawA6==game->play->player.posY+25u);
                }
                for(unsigned i=0u;i<60u;++i)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                CHECK(Rastan_DcbRead(rock).type==0x44u && Rastan_DcbRead(boulder).type==0x46u);
                capture_frame(game,"round2-moving-rocks");
            }
            /* Controlled exit injection: thresholds/control words are from
             * released $76C1/$7F89. Subsequent rebuilding/rendering is production. */
            game->play->player.posX=0x0FE8u;
            CHECK(Rastan_FixedCallbackExecute(0x76AEu,&game->play->fixed).status==RAST_FIXED_CALLBACK_EXEC_OK);
            CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            CHECK(game->session->newGame.phaseIndex==4u && game->resources->stage.phase==4u);
            CHECK(compare_camera_background(game)==0u);
            CHECK(game->play->camera.virtualX==0x0008u && game->play->camera.virtualY==0x0740u);
            CHECK(memcmp(game->visibleE1+0x9E20u,game->resources->resident02+0x21EBu,32u)==0);
            capture_frame(game,"round2-fortress-start");
            {
                for(unsigned i=0u;i<120u;++i)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                CHECK(game->play->hooks.encounterState==&game->play->encounterState);
                CHECK(game->play->encounterFrame.mapHeightRows==64u);
            }
            /* Original2B callback constructs both spears and the authored
             * mechanism group; this fixture does not change production data. */
            CHECK(Rastan_FixedCallbackExecute(0x4F3Au,&game->play->fixed).status==RAST_FIXED_CALLBACK_EXEC_OK);
            for(unsigned i=0u;i<120u;++i)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            /* Authored cleanup before the next mechanism/weapon group. */
            CHECK(Rastan_FixedCallbackExecute(0x502Bu,&game->play->fixed).status==RAST_FIXED_CALLBACK_EXEC_OK);
            CHECK(Rastan_FixedCallbackExecute(0x507Eu,&game->play->fixed).status==RAST_FIXED_CALLBACK_EXEC_OK);
            {
                unsigned axes=0u;
                for(unsigned slot=1u;slot<Rastan_DcbHighWaterCount();++slot)
                    if(Rastan_DcbRead((RastanDcbIndex)(slot*2u)).type==0x0Cu)++axes;
                CHECK(axes>0u);
                for(unsigned frame=0u;frame<120u;++frame)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            }
            game->play->player.posX=0x031Fu;
            CHECK(Rastan_FixedCallbackExecute(0x78FBu,&game->play->fixed).status==RAST_FIXED_CALLBACK_EXEC_OK);
            CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            CHECK(game->session->newGame.phaseIndex==5u && game->resources->stage.phase==5u);
            CHECK(compare_camera_background(game)==0u);
            CHECK(game->play->camera.virtualX==0x0008u && game->play->camera.virtualY==0u);
            CHECK(memcmp(game->visibleE1+0x9E20u,game->resources->resident02+0x220Bu,32u)==0);
            capture_frame(game,"round2-boss-terrain-start");
            {
                CeimGSMusic *sound=calloc(1u,sizeof(*sound));int16_t pcm[1024];unsigned audible=0u;
                CHECK(sound!=NULL);CeimGS_MusicInit(sound,game->session);
                for(unsigned chunk=0u;chunk<100u;++chunk) {
                    CeimGS_MusicRender(sound,pcm,1024u);
                    for(unsigned sample=0u;sample<1024u;++sample)if(pcm[sample])++audible;
                }
                CHECK(sound->error==0u && audible>0u);
                game->session->waveSound=NULL;game->session->sampledSound=NULL;
                game->session->audioServices=NULL;game->session->waveSoundUser=NULL;free(sound);
            }
            for(unsigned i=0u;i<120u;++i)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            {
                RastanDcbIndex boss=RASTAN_DCB_INVALID_INDEX,delay=RASTAN_DCB_INVALID_INDEX;
                unsigned before=game->play->bossSteps;int16_t firstX=0,firstY=0;int moved=0,orbs=0,accessory=0;
                for(unsigned slot=1u;slot<Rastan_DcbHighWaterCount();++slot)
                    if(Rastan_DcbRead((RastanDcbIndex)(slot*2u)).type==SLAY_DCB_TYPE)boss=(RastanDcbIndex)(slot*2u);
                CHECK(boss!=RASTAN_DCB_INVALID_INDEX);
                firstX=Rastan_DcbRead(boss).x;firstY=Rastan_DcbRead(boss).y;
                for(unsigned frame=0u;frame<600u;++frame) {
                    CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                    RastanDcbView v=Rastan_DcbRead(boss);
                    CHECK(memcmp(game->visibleE1+0x9E20u,game->resources->resident02+0x220Bu,32u)==0);
                    CHECK(memcmp(game->session->bank01+0x9E20u,game->resources->resident02+0x220Bu,32u)==0);
                    for(unsigned line=24u;line<184u;++line)CHECK((game->visibleE1[0x9D00u+line]&15u)==1u);
                    if(v.x!=firstX || v.y!=firstY)moved=1;
                    for(unsigned q=0u;q<RAST_DRAW_QUEUE_COUNT;++q)
                        for(unsigned e=0u;e<game->play->scene.queues.countBytes[q]/2u;++e)
                            if((game->play->scene.queues.entry[q][e].compiledShapeToken&0x7FFFu)==(uint16_t)(game->resources->shapeTables.groupBase[10u]+11u))accessory=1;
                    for(unsigned ch=0u;ch<4u;++ch)for(unsigned i=0u;i<3u;++i)
                        if(game->play->slayOrbs.orb[ch][i].active)orbs=1;
                }
                CHECK(moved && orbs && accessory && game->play->bossSteps>=before+600u);
                capture_frame(game,"round2-slay-active");
                {
                    RastanDcbView saved=Rastan_DcbRead(boss),player=Rastan_DcbRead(0u),pose=saved;
                    RastanSlaySwoopTarget target=game->play->slayTarget;
                    RastanSlayOrbSystem orbs=game->play->slayOrbs;
                    Rastan_SlayInitOrbs(&game->play->slayOrbs);
                    /* DCB2 F047/F06F read live slot0, despite F017/F020's
                     * retained earlier capture. Controlled production dispatch. */
                    pose.x=100;pose.y=300;pose.action1=SLAY_SWOOP;pose.action2=0u;pose.step1=0u;
                    Rastan_DcbWrite(boss,&pose);
                    RastanDcbView live=player;live.x=110;live.y=332;Rastan_DcbWrite(0u,&live);
                    game->play->slayTarget.x=240;game->play->slayTarget.y=440;
                    Rastan_DrawQueuesReset(&game->play->queues);
                    game->play->fixed.dcbDispatch(boss,SLAY_DCB_TYPE,0u,game->play);
                    pose=Rastan_DcbRead(boss);
                    CHECK(pose.x==104 && pose.y==304 && pose.action1==SLAY_FALL_LAND);
                    pose.y=0x0181;Rastan_SlayApplyFallGround(&pose,true,26);
                    /* EE85 CLC/SBC001A consumes borrow: subtract27. */
                    CHECK(pose.y==0x0165);
                    {
                        SlayRetryFixture retry={0u};RastanSlaySchedulerContext c;
                        RastanSlayOrbSystem empty;RastanSlaySwoopTarget targetState={0,0};
                        Rastan_SlayInitOrbs(&empty);memset(&c,0,sizeof(c));
                        c.orbs=&empty;c.swoopTarget=&targetState;c.rng=slay_retry_rng;c.rngUser=&retry;
                        c.ground=slay_retry_ground;c.collision=slay_retry_collision;c.draw=slay_retry_draw;
                        pose.x=10;pose.action1=SLAY_GROUND_ATTACK_BASE;pose.action2=2u;
                        pose.step2=4u;pose.xtra4=0u;pose.xtra1=(uint16_t)(int16_t)-2;
                        Rastan_DcbWrite(boss,&pose);
                        CHECK(Rastan_SlayScheduledStep(boss,0u,&c).status==RAST_SLAY_SCHEDULED_UPDATED);
                        CHECK(retry.calls==33u && Rastan_DcbRead(boss).xtra1==2u);
                    }
                    Rastan_DcbWrite(boss,&saved);Rastan_DcbWrite(0u,&player);
                    game->play->slayTarget=target;game->play->slayOrbs=orbs;
                }
                {
                    /* Zero selector is an authored accessory list ($F241),
                     * not a missing layer. Test the real application dispatch. */
                    RastanDcbView pose=Rastan_DcbRead(boss);unsigned layers=0u;
                    pose.x=(int16_t)(game->play->player.posX+30u);pose.y=(int16_t)game->play->player.posY;
                    pose.action1=SLAY_PURSUE;pose.action2=0u;pose.step1=0u;pose.xtra1=2u;
                    Rastan_DcbWrite(boss,&pose);Rastan_DrawQueuesReset(&game->play->queues);
                    game->play->fixed.dcbDispatch(boss,SLAY_DCB_TYPE,0u,game->play);
                    for(unsigned q=0u;q<RAST_DRAW_QUEUE_COUNT;++q)
                        for(unsigned e=0u;e<game->play->queues.countBytes[q]/2u;++e)
                            if((game->play->queues.entry[q][e].compiledShapeToken&0x7FFFu)==(uint16_t)(game->resources->shapeTables.groupBase[10u]+11u))++layers;
                    CHECK(layers==1u && game->play->error==0u);
                }
                {
                    unsigned respawns=game->play->respawns;
                    RastanDcbView player=Rastan_DcbRead(0u);
                    player.life=0u;player.action1=0x18u;player.step1=0u;Rastan_DcbWrite(0u,&player);
                    game->play->player.life=0u;game->play->player.action1=0x18u;game->play->player.step1=0u;
                    for(unsigned frame=0u;frame<500u && game->play->respawns==respawns;++frame)
                        CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                    CHECK(game->play->respawns==respawns+1u && game->session->newGame.phaseIndex==5u);
                    boss=RASTAN_DCB_INVALID_INDEX;
                    for(unsigned slot=1u;slot<Rastan_DcbHighWaterCount();++slot)
                        if(Rastan_DcbRead((RastanDcbIndex)(slot*2u)).type==SLAY_DCB_TYPE)boss=(RastanDcbIndex)(slot*2u);
                    CHECK(boss!=RASTAN_DCB_INVALID_INDEX && Rastan_DcbRead(boss).life==30u);
                    CHECK(game->play->player.life==48u);
                    for(unsigned ch=0u;ch<4u;++ch)CHECK(game->play->slayOrbs.timer[ch]==-1);
                    CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                }
                {
                    uint16_t weapon=game->play->player.weaponSelector;int16_t duration=game->play->player.rawA8;
                    for(unsigned w=0u;w<=1u;++w) {
                        game->play->player.weaponSelector=(uint16_t)w;game->play->player.rawA8=1000;
                        RastanDcbView live=Rastan_DcbRead(0u);live.xtra1=(uint16_t)w;Rastan_DcbWrite(0u,&live);
                        for(unsigned frame=0u;frame<80u;++frame) {
                            CHECK(CeimGS_GameFrame(game,(frame%20u<12u)?RASTAN_WIN_KEY_ATTACK:0u)==CEIMGS_GAME_OK);
                            CHECK(memcmp(game->visibleE1+0x9E20u,game->resources->resident02+0x220Bu,32u)==0);
                            CHECK(memcmp(game->session->bank01+0x9E20u,game->resources->resident02+0x220Bu,32u)==0);
                            for(unsigned line=24u;line<184u;++line)CHECK((game->visibleE1[0x9D00u+line]&15u)==1u);
                        }
                        capture_frame(game,w?"round2-axe-palette":"round2-sword-palette");
                    }
                    game->play->player.weaponSelector=weapon;game->play->player.rawA8=duration;
                    RastanDcbView live=Rastan_DcbRead(0u);live.xtra1=weapon;Rastan_DcbWrite(0u,&live);
                }
                /* Controlled one-hit pose; production collision owns the kill. */
                RastanDcbView v=Rastan_DcbRead(boss);
                v.x=(int16_t)(game->play->player.posX+10u);v.y=(int16_t)game->play->player.posY;
                v.life=1u;v.timer=0xFFFFu;v.action1=SLAY_GROUND_ATTACK_BASE;v.action2=0u;v.step2=0u;
                Rastan_DcbWrite(boss,&v);
                uint32_t score=game->play->score.score;
                for(unsigned frame=0u;frame<40u && delay==RASTAN_DCB_INVALID_INDEX;++frame) {
                    CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_RIGHT|RASTAN_WIN_KEY_ATTACK)==CEIMGS_GAME_OK);
                    for(unsigned slot=1u;slot<Rastan_DcbHighWaterCount();++slot)
                        if(Rastan_DcbRead((RastanDcbIndex)(slot*2u)).type==0x56u)delay=(RastanDcbIndex)(slot*2u);
                }
                if(delay==RASTAN_DCB_INVALID_INDEX)fprintf(stderr,"Slay kill fixture player%04x,%04x a%02x/%02x boss%04x,%04x life%u a%02x/%02x face%04x release%u\n",game->play->player.posX,game->play->player.posY,game->play->player.action1,game->play->player.action2,(uint16_t)Rastan_DcbRead(boss).x,(uint16_t)Rastan_DcbRead(boss).y,Rastan_DcbRead(boss).life,Rastan_DcbRead(boss).action1,Rastan_DcbRead(boss).action2,game->play->player.face,game->play->attackReleaseRequired);
                CHECK(delay!=RASTAN_DCB_INVALID_INDEX && game->play->score.score>score);
                for(unsigned frame=0u;frame<61u && !game->play->roundIntroPending;++frame)
                    CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                CHECK(game->play->roundIntroPending && game->session->newGame.phaseIndex==6u);
                CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                CHECK(game->play->roundIntroActive && game->resources->stage.phase==6u);
                capture_frame(game,"round3-story");
                game->play->roundIntroAudioDone=1u;
                for(unsigned frame=0u;frame<59u;++frame)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                CHECK(!game->play->roundIntroActive && game->session->newGame.phaseIndex==6u);
                CHECK(game->play->player.posX==0x18u);
                capture_frame(game,"round3-entry");
            }
            puts("Round2 Slay production motion/orbs/combat -> native delay -> round3 narrative/checkpoint passed");
            /* Retail loader $2391..$240A updates only the current rows in
             * persistent E1 memory. User crash: valid 3A probe at E1:A406. */
            CHECK(game->play->terrain.readWord24(0xE1A406u,game->play)==
                  (uint16_t)(game->session->bankE1[0xA406u]|((uint16_t)game->session->bankE1[0xA407u]<<8u)));
            CHECK(game->play->error==0u);
            {
                uint8_t lo=game->session->bankE1[0xA406u],hi=game->session->bankE1[0xA407u];
                game->session->bankE1[0xA406u]=0xA5u;game->session->bankE1[0xA407u]=0x5Au;
                CHECK(game->play->terrain.readWord24(0xE1A406u,game->play)==0x5AA5u);
                game->session->bankE1[0xA406u]=lo;game->session->bankE1[0xA407u]=hi;
                for(size_t i=0u;i<game->resources->stage.rowWordCount;++i)
                    CHECK((uint16_t)(game->session->bankE1[0xA000u+i*2u]|((uint16_t)game->session->bankE1[0xA001u+i*2u]<<8u))==game->resources->stage.rowLookup[i]);
            }
            {
                RastanEncounterSpawn spawn;RastanDcbIndex goat=RASTAN_DCB_INVALID_INDEX;
                uint16_t before=Rastan_DcbRawCounter6C();memset(&spawn,0,sizeof(spawn));
                spawn.choice=Rastan_EncounterChoiceForSlot(10u,13u);
                CHECK(spawn.choice.kind==RAST_ENCOUNTER_GOAT_MAN);
                spawn.spawnX=(uint16_t)(game->play->player.posX+300u);spawn.spawnY=(uint16_t)(game->play->player.posY+28u);
                game->play->encounterContext.dispatch(&spawn,game->play);
                for(unsigned slot=1u;slot<Rastan_DcbHighWaterCount();++slot)
                    if(Rastan_DcbRead((RastanDcbIndex)(slot*2u)).type==0x4Cu)goat=(RastanDcbIndex)(slot*2u);
                CHECK(goat!=RASTAN_DCB_INVALID_INDEX);
                RastanDcbView v=Rastan_DcbRead(goat);v.action1=4u;v.step1=0u;Rastan_DcbWrite(goat,&v);
                game->play->fixed.dcbDispatch(goat,0x4Cu,0u,game->play);
                CHECK((int16_t)Rastan_DcbRead(goat).type<0 && Rastan_DcbRawCounter6C()==before);
                CHECK(game->play->error==0u);
            }
            for(unsigned i=73u;i<118u;++i) {
                const RastanFixedActivationRecordDef *r=&g_rastanFixedActivationRecords[i];
                CHECK(game->play->terrain.readWord24(0x03E17Cu+r->recordOffset,game->play)==r->triggerX);
                CHECK(game->play->terrain.readWord24(0x03E2E1u+r->recordOffset,game->play)==r->triggerY);
                CHECK(game->play->terrain.readWord24(0x03E5ABu+r->recordOffset,game->play)==r->callback);
            }
            {
                unsigned frame=game->play->engine.frameCounter;uint16_t cameraX=game->play->camera.virtualX;RastanRngState rng=game->session->rng;
                uint8_t *overlay=malloc(65536u);CHECK(overlay!=NULL);memcpy(overlay,game->visibleE1,65536u);
                game->paused=1u;
                for(unsigned i=0u;i<100u;++i)CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_RIGHT|RASTAN_WIN_KEY_ACTION)==CEIMGS_GAME_OK);
                CHECK(game->play->engine.frameCounter==frame && memcmp(&rng,&game->session->rng,sizeof(rng))==0);
                CHECK(memcmp(overlay,game->visibleE1,65536u)==0);
                CHECK(Rastan_PauseOverlay(overlay,65536u,game->resources->artE0+0x7D00u,2430u));
                CHECK(memcmp(overlay,game->visibleE1,65536u)!=0);free(overlay);game->paused=0u;
            }
            {
                RastanEncounterSpawn spawn;memset(&spawn,0,sizeof(spawn));
                spawn.choice=Rastan_EncounterChoiceForSlot(11u,13u);
                CHECK(spawn.choice.kind==RAST_ENCOUNTER_SKELETON);
                spawn.spawnX=(uint16_t)(game->play->player.posX+48u);spawn.spawnY=(uint16_t)(game->play->player.posY+27u);
                game->play->encounterContext.dispatch(&spawn,game->play->encounterContext.user);
                for(unsigned i=0u;i<240u;++i)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                capture_frame(game,"round3-skeleton");
                CHECK(Rastan_FixedCallbackExecute(0x5232u,&game->play->fixed).status==RAST_FIXED_CALLBACK_EXEC_OK);
                CHECK(Rastan_FixedCallbackExecute(0x54D1u,&game->play->fixed).status==RAST_FIXED_CALLBACK_EXEC_OK);
                for(unsigned i=0u;i<120u;++i)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                game->play->player.posX=0x0FE8u;
                CHECK(Rastan_FixedCallbackExecute(0x7BE9u,&game->play->fixed).status==RAST_FIXED_CALLBACK_EXEC_OK);
                CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                CHECK(game->session->newGame.phaseIndex==7u && game->resources->stage.phase==7u);
                CHECK(compare_camera_background(game)==0u);capture_frame(game,"round3-fortress-start");
                for(unsigned i=0u;i<240u;++i)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                game->play->player.posX=0x021Fu;
                CHECK(Rastan_FixedCallbackExecute(0x7FEEu,&game->play->fixed).status==RAST_FIXED_CALLBACK_EXEC_OK);
                CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                CHECK(game->session->newGame.phaseIndex==8u && game->resources->stage.phase==8u);
                for(unsigned i=0u;i<600u;++i)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                capture_frame(game,"round3-boss-active");
                RastanDcbIndex boss=RASTAN_DCB_INVALID_INDEX,delay=RASTAN_DCB_INVALID_INDEX;
                for(unsigned slot=1u;slot<Rastan_DcbHighWaterCount();++slot)
                    if(Rastan_DcbRead((RastanDcbIndex)(slot*2u)).type==RAST_DCB_SYMPLEGADES)boss=(RastanDcbIndex)(slot*2u);
                CHECK(boss!=RASTAN_DCB_INVALID_INDEX);
                {
                    /* F0A4 reads player ACT1 at absolute2C29, not boss ACT1,X. */
                    RastanDcbView savedBoss=Rastan_DcbRead(boss),savedPlayer=Rastan_DcbRead(0u);
                    RastanDcbView b=savedBoss,p=savedPlayer;
                    b.x=(int16_t)(p.x+16);b.y=p.y;b.action1=RAST_SYM_ROAM;b.xtra2=60u;b.timer=0xFFFFu;
                    p.action1=0x0Au;Rastan_DcbWrite(0u,&p);Rastan_DcbWrite(boss,&b);
                    game->play->fixed.dcbDispatch(boss,RAST_DCB_SYMPLEGADES,0u,game->play);
                    CHECK(Rastan_DcbRead(boss).action1==RAST_SYM_ROAM);
                    Rastan_DcbWrite(0u,&savedPlayer);Rastan_DcbWrite(boss,&savedBoss);
                }
                {
                    /* Released ED94: test real dispatch/draw queues with controlled
                     * pose, DP44 parity and player proximity. No gameplay input change. */
                    RastanDcbView saved=Rastan_DcbRead(boss),player=Rastan_DcbRead(0u);
                    unsigned frame=game->play->engine.frameCounter;uint16_t cameraX=game->play->camera.virtualX;
                    for(unsigned side=0u;side<2u;++side)for(unsigned near=0u;near<2u;++near) {
                        RastanDcbView b=saved,live=player;
                        game->play->camera.virtualX=side?108u:48u;
                        b.x=side?160:100;b.y=(int16_t)game->play->player.posY;
                        b.action1=RAST_SYM_TELEPORT;b.xtra3=34u;b.xtra2=8u;b.step1=0u;
                        live.x=(int16_t)(b.x+(near?16:32));Rastan_DcbWrite(0u,&live);
                        int16_t start=b.x;Rastan_DcbWrite(boss,&b);
                        for(unsigned tick=0u;tick<34u;++tick) {
                            game->play->engine.frameCounter=tick;
                            Rastan_DrawQueuesReset(&game->play->queues);
                            game->play->fixed.dcbDispatch(boss,RAST_DCB_SYMPLEGADES,0u,game->play);CHECK(!game->play->error);
                            b=Rastan_DcbRead(boss);
                            unsigned draws=0u;for(unsigned q=0u;q<4u;++q)draws+=game->play->queues.countBytes[q]/2u;
                            CHECK(b.xtra3==33u-tick && b.xtra2>=7u);
                            if(draws!=((tick<33u && !(tick&1u))?4u:0u))fprintf(stderr,"teleport tick%u draws%u x%d y%d cam%u,%u\n",tick,draws,b.x,b.y,game->play->camera.virtualX,game->play->camera.virtualY);
                            CHECK(draws==((tick<33u && !(tick&1u))?4u:0u));
                            CHECK(b.x==(tick==33u && near?(int16_t)(start+(side?-96:96)):start));
                            CHECK(b.action1==(tick==33u?RAST_SYM_ROAM:RAST_SYM_TELEPORT));
                        }
                    }
                    game->play->engine.frameCounter=(uint16_t)frame;game->play->camera.virtualX=cameraX;
                    Rastan_DcbWrite(boss,&saved);Rastan_DcbWrite(0u,&player);
                }
                {
                    RastanDcbView v=Rastan_DcbRead(boss);RastanSymBoltState bolts;memset(&bolts,0,sizeof(bolts));
                    v.x=100;v.y=300;v.face=0u;v.action1=RAST_SYM_ROAM;v.xtra2=6u;
                    CHECK(Rastan_SymplegadesTickCycle(&v,&bolts)==RAST_SYM_CYCLE_NONE);
                    CHECK(v.xtra2==5u && v.action1==RAST_SYM_ROAM);
                    CHECK(Rastan_SymplegadesTickCycle(&v,&bolts)==RAST_SYM_CYCLE_CAST_STARTED);
                    int16_t x=bolts.bolt[0].x;v.face=0x8000u;
                    Rastan_SymplegadesAdvanceBolts(&v,&bolts);
                    CHECK(bolts.bolt[0].x==x-6); /* retained EFD9 velocity patch */
                    v.y=0x0181;Rastan_SymplegadesApplyFallGround(&v,true,39);
                    CHECK(v.y==0x0178); /* ED74 CLC/SBC0027 subtracts40 */
                }
                {
                    unsigned respawns=game->play->respawns;
                    RastanDcbView v=Rastan_DcbRead(0u);v.life=0u;v.action1=0x18u;v.step1=0u;Rastan_DcbWrite(0u,&v);
                    game->play->player.life=0u;game->play->player.action1=0x18u;game->play->player.step1=0u;
                    for(unsigned i=0u;i<500u && game->play->respawns==respawns;++i)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                    CHECK(game->play->respawns==respawns+1u && game->session->newGame.phaseIndex==8u);
                    boss=RASTAN_DCB_INVALID_INDEX;
                    for(unsigned slot=1u;slot<Rastan_DcbHighWaterCount();++slot)
                        if(Rastan_DcbRead((RastanDcbIndex)(slot*2u)).type==RAST_DCB_SYMPLEGADES)boss=(RastanDcbIndex)(slot*2u);
                    CHECK(boss!=RASTAN_DCB_INVALID_INDEX && Rastan_DcbRead(boss).life==30u);
                    CHECK(game->play->player.life==48u && !game->play->symBolts.bolt[0].active);
                    CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                }
                {
                    RastanDcbView saved=Rastan_DcbRead(boss);
                    for(unsigned action=0u;action<=0x20u;action+=2u)for(unsigned distance=31u;distance<=32u;++distance) {
                        RastanDcbView v=saved;v.action1=RAST_SYM_ROAM;
                        CHECK(Rastan_SymplegadesTryBeginTeleport(&v,(int16_t)(v.x+distance),action)==(action<7u && distance<32u));
                    }
                    CHECK(memcmp(game->visibleE1+0x9E20u,game->resources->resident02+0x226Bu,32u)==0);
                    CHECK(game->resources->resident02[0x1E5Bu]==0x6Bu && game->resources->resident02[0x1E5Cu]==0x22u);
                    for(unsigned i=0u;i<80u;++i) {
                        CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_ATTACK|RASTAN_WIN_KEY_ACTION)==CEIMGS_GAME_OK);
                        if(game->play->player.action1>=8u && game->play->player.action1<=0x10u && game->play->offense.damage &&
                           game->play->offense.left<game->play->offense.right && game->play->offense.top<game->play->offense.bottom)break;
                    }
                    CHECK(game->play->player.action1>=8u && game->play->player.action1<=0x10u && game->play->offense.damage);
                    /* Full native30HP target; controlled overlapping pose is
                     * test-only. Input, jumping melee publication and damage
                     * are real production owners, with no one-hit life override. */
                    RastanDcbView v=Rastan_DcbRead(boss);CHECK(v.life==30u);
                    v.x=(int16_t)(game->play->offense.left+3u);v.y=(int16_t)(game->play->offense.top+15u);
                    v.action1=RAST_SYM_ROAM;v.xtra2=60u;Rastan_DcbWrite(boss,&v);
                    game->play->fixed.dcbDispatch(boss,RAST_DCB_SYMPLEGADES,0u,game->play);
                    CHECK(Rastan_DcbRead(boss).life<30u && Rastan_DcbRead(boss).life>0u);
                    CHECK(Rastan_DcbRead(boss).action1==RAST_SYM_ROAM);
                    int sparkAtWeaponTip=0;
                    for(unsigned slot=1u;slot<Rastan_DcbHighWaterCount();++slot) {
                        RastanDcbView effect=Rastan_DcbRead((RastanDcbIndex)(slot*2u));
                        if(effect.type==0x08u && effect.x==(int16_t)game->play->offense.sparkX &&
                           effect.y==(int16_t)game->play->offense.sparkY)sparkAtWeaponTip=1;
                    }
                    CHECK(sparkAtWeaponTip);
                    capture_frame(game,"round3-jump-sword");
                    printf("Third boss actual jumping melee:30 ->%u HP, action%u passed\n",Rastan_DcbRead(boss).life,Rastan_DcbRead(boss).action1);
                }
                for(unsigned i=0u;i<30u;++i) {
                    CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_ATTACK)==CEIMGS_GAME_OK);
                    if(game->play->offense.damage && game->play->offense.left<game->play->offense.right &&
                       game->play->offense.top<game->play->offense.bottom)break;
                }
                CHECK(game->play->offense.damage && game->play->offense.left<game->play->offense.right);
                /* Use the real slot0 melee publication; only target pose/life
                 * are controlled. ROAM still performs its native teleport test. */
                RastanDcbView v=Rastan_DcbRead(boss);
                v.x=(int16_t)(game->play->offense.left+3u);v.y=(int16_t)(game->play->offense.top+15u);
                v.life=1u;v.timer=0xFFFFu;v.action1=RAST_SYM_ROAM;v.xtra1=2u;v.xtra2=60u;Rastan_DcbWrite(boss,&v);
                Rastan_DrawQueuesReset(&game->play->queues);
                game->play->fixed.dcbDispatch(boss,RAST_DCB_SYMPLEGADES,0u,game->play);
                for(unsigned slot=1u;slot<Rastan_DcbHighWaterCount();++slot)
                    if(Rastan_DcbRead((RastanDcbIndex)(slot*2u)).type==0x56u)delay=(RastanDcbIndex)(slot*2u);
                CHECK(delay!=RASTAN_DCB_INVALID_INDEX);
                for(unsigned i=0u;i<61u && !game->play->roundIntroPending;++i)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                CHECK(game->play->roundIntroPending && game->session->newGame.phaseIndex==9u);
                CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                CHECK(game->play->roundIntroActive);capture_frame(game,"round4-story");
                game->play->roundIntroAudioDone=1u;
                for(unsigned i=0u;i<59u;++i)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                CHECK(game->session->newGame.phaseIndex==9u && !game->play->roundIntroActive);
                for(unsigned i=0u;i<200u;++i)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                capture_frame(game,"round4-entry");
                {
                    /* First authored4A trigger579F constructs type64 at C0/120,
                     * shape1511, speed5 and wait25. Controlled camera/player
                     * relocation is test-only; production owns motion/drawing. */
                    CHECK(Rastan_FixedCallbackExecute(0x579Fu,&game->play->fixed).status==RAST_FIXED_CALLBACK_EXEC_OK);
                    game->play->player.posX=0xA0u;game->play->player.posY=0x126u;
                    game->play->camera.oldPlayerX=0xA0u;game->play->camera.oldPlayerY=0x126u;
                    game->play->camera.virtualX=0x58u;game->play->camera.virtualY=0xD6u;
                    game->play->scene.valid=0u;
                    {
                        RastanInitialViewportCall call=Rastan_BuildRespawnViewportCall(9u,0x58u,0xD6u);
                        RastanUpdateHRequest req={0};RastanUpdateHResult out;
                        req.stackAddress=call.stackAddress;req.worldX=call.x;req.worldY=call.y;
                        req.lineCount=160u;req.mapWidthBytes=game->resources->stage.widthBytes;
                        CHECK(Rastan_UpdateHExecute(&req,game->play->camera.updateHReadWord,game->play->camera.updateHWriteWord,game->play,&out));
                    }
                    unsigned moving=0u;
                    for(unsigned tick=0u;tick<120u;++tick) {
                        CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                        CHECK(presentation_matches(game));
                        for(unsigned c=0u;c<game->play->scene.columnCount;++c) {
                            const CeimGSColumnSample *sample=&game->play->scene.columns[c];
                            if(sample->shape==0x1511u && sample->extension!=sample->previousExtension) {
                                uint8_t *half=malloc(65536u),*end=malloc(65536u);
                                CeimGSScene *scene=&game->play->scene;
                                uint16_t oldX=scene->previousX,oldY=scene->previousY;
                                uint16_t oldPX=scene->previousPlayerX,oldPY=scene->previousPlayerY;
                                CeimGSPlay *before=malloc(sizeof(*before));CeimGSSession *sessionBefore=malloc(sizeof(*sessionBefore));
                                RastanDcbView actorsBefore[60];unsigned count=Rastan_DcbHighWaterCount();
                                CHECK(half && end && before && sessionBefore);
                                /* Isolate actor interpolation from camera/player motion. */
                                scene->previousX=scene->cameraX;scene->previousY=scene->cameraY;
                                scene->previousPlayerX=scene->playerX;scene->previousPlayerY=scene->playerY;
                                memcpy(before,game->play,sizeof(*before));memcpy(sessionBefore,game->session,sizeof(*sessionBefore));
                                for(unsigned slot=0u;slot<count;++slot)actorsBefore[slot]=Rastan_DcbRead((RastanDcbIndex)(slot*2u));
                                CHECK(CeimGS_PlayPresent(game->play,500u,half));
                                CHECK(CeimGS_PlayPresent(game->play,1000u,end));
                                CHECK(memcmp(&before->screen,&game->play->screen,sizeof(*before)-offsetof(CeimGSPlay,screen))==0);
                                CHECK(memcmp(sessionBefore,game->session,sizeof(*sessionBefore))==0);
                                CHECK(count==Rastan_DcbHighWaterCount());
                                for(unsigned slot=0u;slot<count;++slot) { RastanDcbView v=Rastan_DcbRead((RastanDcbIndex)(slot*2u));CHECK(memcmp(&v,&actorsBefore[slot],sizeof(v))==0); }
                                if(memcmp(half,end,65536u)!=0)++moving;
                                scene->previousX=oldX;scene->previousY=oldY;scene->previousPlayerX=oldPX;scene->previousPlayerY=oldPY;
                                free(before);free(sessionBefore);free(half);free(end);
                            }
                        }
                    }
                    CHECK(moving>0u);capture_frame(game,"round4-column-motion");
                    printf("4A authored type64 presentation: %u moving samples, gameplay endpoint equality passed\n",moving);
                }

                {
                    CeimGSMusic *sound=calloc(1u,sizeof(*sound));int16_t pcm[1024];CHECK(sound!=NULL);
                    CeimGS_MusicInit(sound,game->session);CeimGS_MusicSampled(0x0540u,0xFFFFu,0xFE05u,sound);
                    CHECK(sound->sampledAccepted>0u);
                    for(unsigned i=0u;i<100u;++i)CeimGS_MusicRender(sound,pcm,1024u);
                    CHECK(sound->error==0u && game->session->memoryErrors==0u);
                    game->session->waveSound=NULL;game->session->sampledSound=NULL;game->session->audioServices=NULL;game->session->waveSoundUser=NULL;free(sound);
                }
                {
                    unsigned records=0u;
                    for(unsigned i=g_rastanSectionRecordStart[9u];i<g_rastanSectionRecordStart[10u];++i) {
                        const RastanFixedActivationRecordDef *r=&g_rastanFixedActivationRecords[i];
                        const uint8_t *b=game->resources->resident03;unsigned o=r->recordOffset;
                        CHECK(r->triggerX==(uint16_t)(b[0xE17Cu+o]|((uint16_t)b[0xE17Du+o]<<8u)));
                        CHECK(r->triggerY==(uint16_t)(b[0xE2E1u+o]|((uint16_t)b[0xE2E2u+o]<<8u)));
                        CHECK(r->callback==(uint16_t)(b[0xE5ABu+o]|((uint16_t)b[0xE5ACu+o]<<8u)));
                        ++records;
                    }
                    CHECK(records==36u);
                    CHECK(game->play->hooks.encounterState==&game->play->encounterState);
                    unsigned classes[12]={0};
                    for(unsigned i=0u;i<game->resources->stage.cellCount;++i) {
                        unsigned cls=game->resources->stage.flgCells[i]&63u;CHECK(cls<12u);++classes[cls];
                        if(cls)for(unsigned random=0u;random<16u;++random)
                            CHECK(Rastan_EncounterChoiceForSlot((uint16_t)cls,(uint16_t)random).kind!=RAST_ENCOUNTER_UNKNOWN);
                    }
                    CHECK(classes[3u]==33u && classes[8u]==71u && classes[11u]==102u);
                    unsigned encounters=game->play->encountersSpawned;
                    for(unsigned tick=0u;tick<600u;++tick)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                    printf("4A:36 retail placement records exact; encounter classes3/8/11 bound; new natural encounters%u\n",game->play->encountersSpawned-encounters);
                    CHECK(Rastan_FixedCallbackExecute(0x8066u,&game->play->fixed).status==RAST_FIXED_CALLBACK_EXEC_OK);
                    CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                }
                CHECK(CeimGS_PlaySkipSublevel(game->play));
                CHECK(game->session->newGame.phaseIndex==10u && !game->play->roundIntroPending);
                unsigned entryFlame=0u,entryRock=0u;
                for(unsigned slot=1u;slot<Rastan_DcbHighWaterCount();++slot) {
                    RastanDcbView v=Rastan_DcbRead((RastanDcbIndex)(slot*2u));
                    if(v.type==0x1Cu && v.x==0x110 && v.y==0x38F && v.action1==4u)++entryFlame;
                    if(v.type==0x46u && v.x==0x120 && v.y==0x3A0 && v.action1==6u && v.step1==0x1B00u)++entryRock;
                }
                CHECK(entryFlame==1u && entryRock==1u);
                for(unsigned i=0u;i<120u;++i)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);

                CHECK(CeimGS_PlaySkipSublevel(game->play));
                CHECK(game->session->newGame.phaseIndex==11u && !game->play->roundIntroPending);
                CHECK(!CeimGS_PlaySkipSublevel(game->play));
            }
            CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
            game->play->player.life=17u;game->play->invulnerable=1u;
            game->play->encounterState.encounterCooldown=71u;
            game->play->encounterState.dp68=4u;
            CHECK(CeimGS_PlaySkipSublevel(game->play));
            CHECK(game->session->newGame.phaseIndex==1u && !game->play->roundIntroPending && game->play->player.life==17u);
            CHECK(game->play->encounterState.encounterCooldown==0u && game->play->encounterState.dp68==0u);
            CHECK(CeimGS_PlaySkipSublevel(game->play));
            CHECK(game->session->newGame.phaseIndex==2u && !game->play->roundIntroPending);
            CHECK(CeimGS_PlaySkipSublevel(game->play));
            CHECK(game->session->newGame.phaseIndex==3u && game->play->roundIntroPending);
            puts("Level3 originals, fourth-round 4B/4C resource loading and Tab progression; pause freeze verified");

            /* T.12e: actual authored 4A/4B constructors and production
             * DCB dispatch, with controlled overlapping test poses. */
            for(unsigned phase=9u;phase<=10u;++phase) {
                RastanDcbIndex spike=RASTAN_DCB_INVALID_INDEX;
                RastanDcbView original;
                CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
                CHECK(CeimGS_LoadPhase(game->resources,phase));
                CeimGS_PlayDestroy(game->play);
                game->session->newGame.phaseIndex=(uint16_t)phase;
                game->play=CeimGS_PlayEnter(game->session);CHECK(game->play!=NULL);
                CHECK(Rastan_FixedCallbackExecute(phase==9u?0x579Fu:0x5C5Au,
                    &game->play->fixed).status==RAST_FIXED_CALLBACK_EXEC_OK);
                for(unsigned slot=1u;slot<Rastan_DcbHighWaterCount();++slot) {
                    RastanDcbIndex d=(RastanDcbIndex)(slot*2u);
                    RastanDcbView v=Rastan_DcbRead(d);
                    if(v.type==0x64u && v.x==(phase==9u?0xC0:0x1A0) &&
                       v.y==(phase==9u?0x120:0x380))spike=d;
                }
                CHECK(spike!=RASTAN_DCB_INVALID_INDEX);
                original=Rastan_DcbRead(spike);
                CHECK(original.xtra1==5u && original.xtra2==25u);
                game->play->camera.virtualX=(uint16_t)(original.x-64);
                game->play->camera.virtualY=(uint16_t)(original.y-80);
                CeimGS_SessionWrite8(0x0245E3u,0xFFu,game->session);
                CeimGS_SessionWrite8(0x0245E4u,0xFFu,game->session);
                for(unsigned trial=0u;trial<5u;++trial) {
                    RastanDcbView v=original,player=Rastan_DcbRead(0u);
                    unsigned previous=game->play->playerHits;
                    /* 0 rise, 1 retract, 2 hold, 3 cooldown, 4 invulnerability. */
                    unsigned expected=trial==0u?0u:trial==1u?36u:48u;
                    v.action1=trial==1u?2u:trial==2u?4u:0u;
                    v.xtra3=32u;v.step1=10u;
                    player.x=(int16_t)(v.x+2);player.y=(int16_t)(v.y-16);
                    player.action1=0u;player.step1=0u;player.life=48u;
                    player.timer=trial==3u?5u:0xFFFFu;
                    Rastan_DcbWrite(0u,&player);Rastan_DcbWrite(spike,&v);
                    game->play->player.posX=(uint16_t)player.x;
                    game->play->player.posY=(uint16_t)player.y;
                    game->play->player.action1=0u;game->play->player.step1=0u;
                    game->play->player.life=48u;game->session->health.health=48u;
                    game->play->invulnerable=(uint8_t)(trial==4u);
                    memset(&game->play->offense,0,sizeof(game->play->offense));
                    game->play->pendingColumnCount=0u;
                    Rastan_DrawQueuesReset(&game->play->queues);
                    game->play->fixed.dcbDispatch(spike,0x64u,6u,game->play);
                    CHECK(game->play->error==0u && game->session->memoryErrors==0u);
                    player=Rastan_DcbRead(0u);
                    CHECK(player.life==expected && game->play->player.life==expected &&
                          game->session->health.health==expected);
                    CHECK(game->play->playerHits==previous+(trial<2u?1u:0u));
                    CHECK(player.action1==(trial==0u?0x18u:0u));
                }
                /* T.13d.2: exercise original $7BC2 target-timer writeback
                 * through actual authored spike production dispatch.
                 * Isolate offense with a controlled rectangle; no natural
                 * gameplay or damage-admission claim is implied. */
                for(unsigned trial=0u;trial<2u;++trial) {
                    RastanDcbView v=original,player=Rastan_DcbRead(0u);
                    v.action1=0u;v.xtra3=32u;v.step1=10u;
                    v.timer=trial?0u:0xFFFFu;
                    player.x=(int16_t)(v.x+40);player.y=(int16_t)(v.y-16);
                    player.action1=0u;player.life=48u;player.timer=0xFFFFu;
                    Rastan_DcbWrite(0u,&player);Rastan_DcbWrite(spike,&v);
                    game->play->player.posX=(uint16_t)player.x;
                    game->play->player.posY=(uint16_t)player.y;
                    game->play->player.action1=0u;game->play->player.life=48u;
                    game->session->health.health=48u;
                    game->play->invulnerable=0u;
                    game->play->offense.left=(uint16_t)(v.x-1);
                    game->play->offense.right=(uint16_t)(v.x+4);
                    game->play->offense.top=(uint16_t)(v.y-8);
                    game->play->offense.bottom=(uint16_t)(v.y-1);
                    game->play->offense.damage=3u;
                    game->play->offense.sparkX=(uint16_t)v.x;
                    game->play->offense.sparkY=(uint16_t)(v.y-8);
                    game->play->pendingColumnCount=0u;
                    Rastan_DrawQueuesReset(&game->play->queues);
                    const uint16_t population=Rastan_DcbRawCounter6C();
                    game->play->fixed.dcbDispatch(spike,0x64u,6u,game->play);
                    CHECK(game->play->error==0u && Rastan_DcbRead(spike).timer==(trial?0u:3u));
                    CHECK(Rastan_DcbRead(0u).life==48u);
                    CHECK(Rastan_DcbRawCounter6C()==population+(trial?0u:1u));
                }
                /* T.13e: original +0E armor transaction precedes its wave.
                 * The real spike owner supplies damage 48 on extension. */
                {
                    DamageWaveCapture capture={0};capture.session=game->session;
                    game->session->waveSound=capture_damage_wave;
                    game->session->sampledSound=capture_damage_sampled;
                    game->session->waveSoundUser=&capture;
                    for(unsigned mode=0u;mode<3u;++mode) {
                        RastanDcbView v=original,player=Rastan_DcbRead(0u);
                        const uint16_t remaining=mode==0u?1u:0xFFFFu;
                        v.action1=0u;v.xtra3=32u;v.step1=10u;
                        player.x=(int16_t)(v.x+2);player.y=(int16_t)(v.y-16);
                        player.action1=0u;player.step1=0u;player.life=48u;player.timer=0xFFFFu;
                        Rastan_DcbWrite(0u,&player);Rastan_DcbWrite(spike,&v);
                        game->play->player.posX=(uint16_t)player.x;
                        game->play->player.posY=(uint16_t)player.y;
                        game->play->player.action1=0u;game->play->player.step1=0u;
                        game->play->player.life=48u;game->session->health.health=48u;
                        game->play->invulnerable=0u;
                        memset(&game->play->offense,0,sizeof(game->play->offense));
                        CeimGS_SessionWrite8(0x0245E3u,1u,game->session);
                        CeimGS_SessionWrite8(0x0245E4u,0u,game->session);
                        CeimGS_SessionWrite8(0x0245E5u,(uint8_t)mode,game->session);
                        CeimGS_SessionWrite8(0x0245E6u,0u,game->session);
                        game->play->pendingColumnCount=0u;
                        Rastan_DrawQueuesReset(&game->play->queues);
                        capture.calls=0u;capture.deaths=0u;
                        game->play->fixed.dcbDispatch(spike,0x64u,6u,game->play);
                        CHECK(game->play->error==0u && game->session->memoryErrors==0u);
                        player=Rastan_DcbRead(0u);
                        CHECK(player.life==(mode==0u?0u:24u) && player.timer==15u);
                        CHECK(capture.calls==1u && capture.usesAtWave==remaining && capture.timerAtWave==0xFFFFu);
                        CHECK(capture.deaths==(mode==0u?1u:0u));
                        if(mode==0u)CHECK(capture.deathLife==0u && capture.deathAction==0x18u &&
                            capture.deathStep==0u && capture.deathTimer==15u);
                        CHECK(CeimGS_SessionRead8(0x0245E3u,game->session)==(uint8_t)remaining &&
                              CeimGS_SessionRead8(0x0245E4u,game->session)==(uint8_t)(remaining>>8u));
                    }
                    game->session->waveSound=NULL;game->session->sampledSound=NULL;game->session->waveSoundUser=NULL;
                }
            }
            puts("4A/4B authored upward columns: damage, defense, cooldown, target timer and wave order verified");
            CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
            {
                /* Real green warrior attack phase4, with player in the
                 * secondary rectangle but outside primary body. */
                DamageWaveCapture capture={0};capture.session=game->session;
                const RastanDcbView initialPlayer=Rastan_DcbRead(0u);
                RastanDcbIndex enemy=Rastan_DcbAlloc(2u,(int16_t)(initialPlayer.x+16),initialPlayer.y);
                CHECK(enemy!=RASTAN_DCB_INVALID_INDEX);
                const RastanDcbView initialEnemy=Rastan_DcbRead(enemy);
                game->session->waveSound=capture_damage_wave;
                game->session->sampledSound=capture_damage_sampled;
                game->session->waveSoundUser=&capture;
                for(unsigned trial=0u;trial<5u;++trial) {
                    RastanDcbView player=initialPlayer,v=initialEnemy;
                    const unsigned mode=trial==3u?0u:(trial==4u?1u:trial);
                    const bool protectedHit=trial<3u && mode!=1u;
                    const uint16_t remaining=protectedHit?0xFFFFu:1u;
                    const uint16_t health=trial==4u?0u:(trial==3u?48u:(protectedHit?44u:40u));
                    player.action1=0u;player.step1=0u;player.life=trial==4u?8u:48u;
                    player.timer=trial==3u?5u:0xFFFFu;
                    v.action1=0u;v.action2=1u;v.step2=4u;v.face=0u;v.timer=0xFFFFu;
                    Rastan_DcbWrite(0u,&player);Rastan_DcbWrite(enemy,&v);
                    game->play->player.posX=(uint16_t)player.x;
                    game->play->player.posY=(uint16_t)player.y;
                    game->play->player.action1=0u;game->play->player.step1=0u;
                    game->play->player.life=player.life;game->session->health.health=player.life;
                    game->play->invulnerable=0u;
                    memset(&game->play->offense,0,sizeof(game->play->offense));
                    game->play->offense.left=0x8000u;game->play->offense.right=0x8000u;
                    CeimGS_SessionWrite8(0x0245E3u,1u,game->session);
                    CeimGS_SessionWrite8(0x0245E4u,0u,game->session);
                    CeimGS_SessionWrite8(0x0245E5u,(uint8_t)mode,game->session);
                    CeimGS_SessionWrite8(0x0245E6u,0u,game->session);
                    Rastan_DrawQueuesReset(&game->play->queues);
                    const uint16_t population=Rastan_DcbRawCounter6C();
                    capture.calls=0u;capture.deaths=0u;
                    game->play->fixed.dcbDispatch(enemy,2u,6u,game->play);
                    player=Rastan_DcbRead(0u);
                    CHECK(game->play->error==0u && player.life==health &&
                          player.timer==(trial==3u?5u:15u));
                    CHECK(capture.calls==1u && capture.usesAtWave==1u &&
                        capture.timerAtWave==(trial==3u?5u:0xFFFFu));
                    CHECK(capture.deaths==(trial==4u?1u:0u));
                    if(trial==4u)CHECK(capture.deathLife==0u && capture.deathAction==0x18u &&
                        capture.deathStep==0u && capture.deathTimer==15u);
                    CHECK(CeimGS_SessionRead8(0x0245E3u,game->session)==(uint8_t)remaining &&
                          CeimGS_SessionRead8(0x0245E4u,game->session)==(uint8_t)(remaining>>8u));
                    CHECK(Rastan_DcbRawCounter6C()==population+1u);
                }
                game->session->waveSound=NULL;game->session->sampledSound=NULL;game->session->waveSoundUser=NULL;
            }
            CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
            {
                CeimGSMusic *sound=calloc(1u,sizeof(*sound));int16_t pcm[1024];
                CHECK(sound!=NULL);CeimGS_MusicInit(sound,game->session);
                CeimGS_MusicSampled(0x11ECu,0xFFFFu,0x8003u,sound);
                for(unsigned i=0u;i<100u && (int16_t)sound->sfx.slotWord0[3]>=0;++i)CeimGS_MusicRender(sound,pcm,1024u);
                CHECK(sound->error==0u && (int16_t)sound->sfx.slotWord0[3]<0 && sound->retiredPrefetches>0u);
                game->session->waveSound=NULL;game->session->sampledSound=NULL;game->session->audioServices=NULL;free(sound);
            }
            game->play->invulnerable=1u;
            for(unsigned i=0u;i<100u;++i)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            for(unsigned i=0u;i<8u;++i)CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_DOWN)==CEIMGS_GAME_OK);
            CHECK(game->play->player.action1==6u);capture_frame(game,"crouch-head");
            CHECK(CeimGS_GameMenuKey(game,0xCAu)==CEIMGS_GAME_OK);
            CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
            CHECK(game->frontend.inputDeviceOffset==RAST_FRONTEND_INPUT_JOYSTICK);
            CHECK(CeimGS_GameMenuKey(game,0xCBu)==CEIMGS_GAME_OK);
            CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
            {
                RastanPlayerMoveInputSample sample;unsigned presses=0u;
                game->play->keys=RASTAN_WIN_KEY_ACTION;
                memset(&game->play->inputLatch,0,sizeof(game->play->inputLatch));
                for(unsigned i=0u;i<20u;++i) {
                    game->play->moveServices.sampleInput(&sample,game->play);
                    if(sample.buttonStatus&0x4000u)++presses;
                }
                CHECK(presses==1u);
                game->play->keys=0u;game->play->moveServices.sampleInput(&sample,game->play);
                CHECK((sample.buttonStatus&0x4000u)==0u);
                game->play->keys=RASTAN_WIN_KEY_ACTION;game->play->moveServices.sampleInput(&sample,game->play);
                CHECK((sample.buttonStatus&0x4000u)!=0u);
            }
            for(unsigned attached=0u;attached<2u;++attached) {
                JumpSoundCapture sounds={0u};
                RastanTerrainMemory fixture={raft_hop_fixture,NULL};
                CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
                const RastanTerrainMemory *saved=game->play->moveServices.terrain;
                game->session->waveSound=count_jump_sound;game->session->waveSoundUser=&sounds;
                game->play->player.posX=0x48u;game->play->player.posY=112u;
                game->play->camera.oldPlayerX=0x48u;game->play->camera.oldPlayerY=112u;
                game->play->player.action1=(uint16_t)(attached?0x1Cu:8u);
                game->play->player.face=0x8000u;game->play->moveServices.terrain=&fixture;
                for(unsigned held=0u;held<12u;++held)
                    CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_ACTION)==CEIMGS_GAME_OK);
                CHECK(sounds.starts==1u);
                CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_ACTION)==CEIMGS_GAME_OK);
                CHECK(sounds.starts==2u);
                game->play->moveServices.terrain=saved;
                game->session->waveSound=NULL;game->session->waveSoundUser=NULL;
            }
            CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
            {
                RastanTerrainMemory fixture={landing_origin_fixture,NULL};
                const RastanTerrainMemory *saved=game->play->moveServices.terrain;
                game->play->player.posX=0x48u;game->play->player.posY=128u;
                game->play->camera.oldPlayerX=0x48u;game->play->camera.oldPlayerY=128u;
                game->play->player.action1=0x0Cu;game->play->player.step1=0u;
                game->play->moveServices.terrain=&fixture;
                CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                game->play->moveServices.terrain=saved;
                CHECK(game->play->player.action1==0x0Cu && game->play->player.posY==129u);
            }
            CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
            for(unsigned face=0u;face<2u;++face) {
                game->play->player.posX=0x0048u;game->play->player.posY=0x0070u;
                game->play->player.action1=0x1Cu;game->play->player.action2=0u;
                game->play->player.step1=0u;game->play->player.face=(uint16_t)(face*0x8000u);
                game->play->camera.oldPlayerX=0x0048u;game->play->camera.oldPlayerY=0x0070u;
                game->play->scene.valid=0u;
                CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                capture_frame(game,face?"swing-right":"swing-left");
                CHECK(presentation_matches(game));
                CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_ATTACK)==CEIMGS_GAME_OK);
                capture_frame(game,face?"swing-attack-right":"swing-attack-left");
                CHECK(presentation_matches(game));
            }
            /* Test-only entry at the user-reported 3A crash area. All later
             * spawning, AI, terrain, stall waves and rendering are production. */
            CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
            CeimGS_PlayDestroy(game->play);game->play=NULL;
            CHECK(CeimGS_LoadPhase(game->resources,6u));game->session->newGame.phaseIndex=6u;
            game->play=CeimGS_PlayEnter(game->session);CHECK(game->play!=NULL);
            game->play->player.posX=0x04D2u;game->play->player.posY=0x0126u;
            game->play->camera.oldPlayerX=0x04D2u;game->play->camera.oldPlayerY=0x0126u;
            game->play->camera.virtualX=0x0480u;game->play->camera.virtualY=0x00E0u;
            game->play->scene.valid=0u;game->play->invulnerable=1u;
            for(unsigned frame=0u;frame<3400u;++frame) {
                int status=CeimGS_GameFrame(game,(frame%96u<48u?RASTAN_WIN_KEY_RIGHT:RASTAN_WIN_KEY_LEFT)|RASTAN_WIN_KEY_ATTACK);
                if(status!=CEIMGS_GAME_OK)fprintf(stderr,"3A area replay frame%u error%u address%06x type%02x\n",frame,game->play->error,game->play->errorAddress,game->play->errorType);
                CHECK(status==CEIMGS_GAME_OK);
            }
            CHECK(game->session->memoryErrors==0u);
            printf("3A reported-area replay3400 updates, encounters%u, player%04x,%04x passed\n",game->play->encountersSpawned,game->play->player.posX,game->play->player.posY);
            puts("Crouch head both facings/long idle; health carry; Tab round-one handoff; level-two moving rocks/contact; short SFX termination and J/K session entry passed");
            puts("Continue timeout -> original GAME OVER/sample -> frontend -> new game; qualifying score/name entry passed");
        }
        {
            const RastanRngReadTimeHex clock={0x1234u,0x7E10u,0x091Bu,3u};
            unsigned guard;
            unsigned respawns,endingBytes=0u;
            CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
            CHECK(CeimGS_LoadPhase(game->resources,11u));
            CeimGS_PlayDestroy(game->play);game->play=NULL;
            game->session->newGame.phaseIndex=11u;
            game->play=CeimGS_PlayEnter(game->session);CHECK(game->play!=NULL);
            game->play->invulnerable=1u;
            CHECK(game->play->dragon.x==0xA8 && game->play->dragon.y==0x1B0 && game->play->dragon.health==100u);
            { RastanDcbView owner=Rastan_DcbRead(game->play->dragon.masterDcb);
               CHECK(owner.type==RAST_DCB_DRAGON_MASTER && owner.x==0xA8 && owner.y==0x1C0 && owner.life==0u); }
            unsigned fireSeen=0u,fireFrames=0u;
            for(guard=0u;guard<300u;++guard) {
                CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                for(unsigned slot=1u;slot<Rastan_DcbHighWaterCount();++slot)
                    if(Rastan_DcbRead((RastanDcbIndex)(slot*2u)).type==RAST_DCB_DRAGON_FIRE) { fireSeen=1u;++fireFrames; }
            }
            CHECK(game->play->bossSteps>=300u);
            capture_frame(game,"round4-dragon");
            CHECK(fireSeen && fireFrames>0u);
            /* Fixture-only family selection; all six retail EC32 byte offsets
             * traverse the actual production fire dispatcher for nine frames. */
            RastanDragonPrivate savedDragon=game->play->dragon;
            for(unsigned family=0u;family<6u;++family) {
                game->play->dragon.trajectoryFamily=(uint16_t)(family*2u);
                game->play->dragon.fireGrowth=0u;
                RastanDcbIndex fire=Rastan_DcbAlloc(RAST_DCB_DRAGON_FIRE,savedDragon.x,savedDragon.y);
                CHECK(fire!=RASTAN_DCB_INVALID_INDEX);
                for(unsigned frame=0u;frame<9u;++frame) {
                    Rastan_DrawQueuesReset(&game->play->queues);
                    game->play->fixed.dcbDispatch(fire,RAST_DCB_DRAGON_FIRE,0u,game->play);
                    CHECK(game->play->error==0u);
                }
                CHECK((int16_t)Rastan_DcbRead(fire).type<0);
            }
            game->play->dragon=savedDragon;

            /* Controlled collision-pose fixture: real input/offense, full100HP,
             * original damage/cooldown and actual death scheduler. Reposition
             * only the target to isolate damage from controller skill. */
            unsigned hits=0u;uint16_t previous=game->play->dragon.health;
            for(guard=0u;guard<1500u && game->play->dragon.action1!=RAST_DRAGON_DEATH;++guard) {
                int status=CeimGS_GameFrame(game,RASTAN_WIN_KEY_ATTACK);
                if(status!=CEIMGS_GAME_OK)fprintf(stderr,"Dragon attack%u error%u addr%06x type%02x health%u action%u selector%u\n",guard,game->play->error,game->play->errorAddress,game->play->errorType,game->play->dragon.health,game->play->dragon.action1,game->play->dragon.renderSelector);
                CHECK(status==CEIMGS_GAME_OK);
                if(game->play->offense.damage && game->play->offense.left<game->play->offense.right) {
                    game->play->dragon.x=(int16_t)(game->play->offense.left+3u);
                    game->play->dragon.y=(int16_t)(game->play->offense.top+15u);
                    Rastan_DrawQueuesReset(&game->play->queues);
                    game->play->fixed.dcbDispatch(game->play->dragon.masterDcb,RAST_DCB_DRAGON_MASTER,0u,game->play);
                    CHECK(game->play->error==0u);
                    if(game->play->dragon.health!=previous) { ++hits;previous=game->play->dragon.health; }
                }
            }
            CHECK(game->play->dragon.action1==RAST_DRAGON_DEATH && hits>1u);
            CHECK(game->play->dragonScheduler.deathDcb!=RASTAN_DCB_INVALID_INDEX);
            for(guard=0u;guard<110u && game->session->newGame.phaseIndex!=12u;++guard)
                CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            printf("Dragon production:300 encounter frames, fire %u/%u frames, %u damage hits, real death-to-ending passed (controlled target pose)\n",fireSeen,fireFrames,hits);
            CHECK(game->session->newGame.phaseIndex==12u && game->play->roundIntroPending);
            for(unsigned address=0x2A21u;address<=0x2A24u;++address)
                CeimGS_SessionWrite8(0x020000u+address,0u,game->session);
            CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            CHECK(game->play->outro!=NULL && !game->play->roundIntroActive);
            for(unsigned address=0x2A21u;address<=0x2A24u;++address)
                CHECK(CeimGS_SessionRead8(0x020000u+address,game->session)==0xFFu);
            capture_frame(game,"outro-castle");
            {
                uint8_t *page=malloc(65536u);CHECK(page!=NULL);
                memcpy(page,game->visibleE1,65536u);
                unsigned frame=game->play->engine.frameCounter;
                for(unsigned i=0u;i<10u;++i) {
                    CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_ATTACK)==CEIMGS_GAME_OK);
                    CHECK(memcmp(page,game->visibleE1,65536u)==0);
                    CHECK(game->play->engine.frameCounter==frame);
                }
                CHECK(CeimGS_PlayPresent(game->play,500u,page));
                CHECK(memcmp(page,game->visibleE1,65536u)==0);free(page);
            }
            {
                CeimGSMusic *outroMusic=calloc(1u,sizeof(*outroMusic));int16_t pcm[1024];
                CHECK(outroMusic!=NULL);CeimGS_MusicInit(outroMusic,game->session);
                CHECK(outroMusic->error==0u && game->session->audioSequenceOverride==0x0F0F6Fu);
                unsigned sampleRemainder=0u,maxScroll=0u,stages=0u,ticks=0u;
                for(;ticks<12000u && game->play->outro!=NULL;++ticks) {
                    sampleRemainder+=CEIMGS_AUDIO_RATE*33u;
                    unsigned samples=sampleRemainder/1000u;sampleRemainder%=1000u;
                    CeimGS_MusicRender(outroMusic,pcm,samples);
                    CHECK(outroMusic->error==0u && game->session->memoryErrors==0u);
                    unsigned stage=CeimGS_OutroStage(game->play->outro);
                    unsigned scroll=CeimGS_OutroCreditScroll(game->play->outro);
                    stages|=1u<<stage;if(scroll>maxScroll)maxScroll=scroll;
                    CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                    CHECK(!game->play->roundIntroActive && !game->sessionEnded);
                    if(ticks==60u)capture_frame(game,"outro-overlook");
                    if(scroll==100u)capture_frame(game,"outro-apple-credits");
                    if(scroll==240u)capture_frame(game,"outro-arcade-credits");
                    if(stage==5u)capture_frame(game,"outro-terminal");
                }
                printf("END actual audio: %u cinematic ticks, credit scroll%u, stages%x, cursor%04x\n",ticks,maxScroll,stages,game->session->audioSequenceCursor);
                CHECK(ticks<12000u && stages==127u && maxScroll>=560u);
                CHECK(game->play->outroPlayed && game->play->roundIntroPending);
                for(unsigned address=0x2A21u;address<=0x2A24u;++address)
                    CHECK(CeimGS_SessionRead8(0x020000u+address,game->session)==0u);
                game->session->waveSound=NULL;game->session->sampledSound=NULL;
                game->session->audioServices=NULL;game->session->waveSoundUser=NULL;free(outroMusic);
            }
            CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            CHECK(game->play->roundIntroActive && game->play->roundIntroPending==0);
            capture_frame(game,"dragon-ending-story");
            {
                uint8_t *presented=malloc(65536u);CHECK(presented!=NULL);
                CHECK(CeimGS_PlayPresent(game->play,500u,presented));
                CHECK(memcmp(presented,game->visibleE1,65536u)==0);
                CHECK(memcmp(game->visibleE1+0x9E00u,game->resources->resident02+0x2415u,32u)==0);
                unsigned narrativePixels=0u;
                for(unsigned y=8u;y<16u;++y)for(unsigned x=100u;x<136u;++x)
                    if(game->visibleE1[0x2000u+y*160u+x]!=game->resources->roundIntro[y*160u+x])++narrativePixels;
                CHECK(narrativePixels>0u);free(presented);
            }

            {
                /* Actual Win32 start_music path at terminal phase12. */
                CeimGSMusic *ending=calloc(1u,sizeof(*ending));int16_t pcm[1024];
                CHECK(ending!=NULL);CeimGS_MusicInit(ending,game->session);
                CHECK(ending->error==0u);
                for(unsigned audio=0u;audio<10000u && ending->sequence.state74>=0;++audio)
                    CeimGS_MusicRender(ending,pcm,1024u);
                CHECK(ending->error==0u && ending->sequence.state74<0);
                game->session->waveSound=NULL;game->session->sampledSound=NULL;
                game->session->audioServices=NULL;game->session->waveSoundUser=NULL;free(ending);
            }

            for(guard=0u;guard<sizeof(game->resources->roundIntro);++guard)
                if(game->resources->roundIntro[guard]!=0u)++endingBytes;
            CHECK(endingBytes>0u);
            respawns=game->play->respawns;
            game->play->roundIntroAudioDone=1;
            game->play->roundIntroDelay=58u;
            CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            CHECK(game->play->gameCompletePending && game->sessionEnded);
            CHECK(game->session->newGame.phaseIndex==12u && game->play->respawns==respawns);
            CHECK(game->attract.scene==RASTAN_ATTRACT_GAME_OVER &&
                  game->attract.awaitGameOverAudio && game->attract.finishedPhase==12u &&
                  game->attract.finishedScore==game->play->score.score);
            CHECK(memcmp(game->visibleE1,game->attract.screen,65536u)==0);
            CHECK(memcmp(game->visibleE1+0x2000u,game->titleShadow,32768u)!=0);
            capture_frame(game,"victory-game-over");
            CHECK(CeimGS_AttractTick(game,30000u));
            CHECK(game->attract.scene==RASTAN_ATTRACT_GAME_OVER);
            puts("4C post-boss delay to ENDPIC4 narrative and terminal GAME OVER passed (real Dragon death; controlled combat pose)");
            /* Replay the real END entry from the just-completed session to
             * verify optional early exit without changing the full-run test. */
            CHECK(!CeimGS_GameCanSkipEnding(game));
            game->sessionEnded=0u;game->play->gameCompletePending=0u;
            game->play->outroPlayed=0u;game->play->roundIntroPending=1;
            CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            CHECK(game->play->outro!=NULL && CeimGS_GameCanSkipEnding(game));
            game->paused=1u;CHECK(!CeimGS_GameSkipEnding(game));
            game->paused=0u;CHECK(CeimGS_GameSkipEnding(game));
            CHECK(game->sessionEnded && game->play->gameCompletePending &&
                  game->play->outro==NULL && game->play->outroPlayed &&
                  !game->play->roundIntroPending && !game->play->roundIntroActive &&
                  game->session->audioSequenceOverride==0u);
            CHECK(game->session->newGame.phaseIndex==12u);
            CHECK(!CeimGS_GameCanSkipEnding(game));
            CHECK(game->attract.scene==RASTAN_ATTRACT_GAME_OVER &&
                  game->attract.awaitGameOverAudio && game->attract.finishedPhase==12u);
            CHECK(game->attract.finishedScore==game->play->score.score);
            /* Controlled leaderboard fixture: test the released phase12
             * score record and normal editor path, not a fabricated reward. */
            {
                RastanHighScoreBlock saved=game->highScores;
                RastanHighScoreEntryView entry;
                Rastan_HighScoreInitCommercialDefaults(&game->highScores);
                /* A known qualifying score is supplied only to the fixture. */
                game->attract.finishedScore=10000u;
                CeimGS_AttractGameOverAudioDone(game,0);
                CHECK(CeimGS_AttractTick(game,4999u));
                CHECK(game->attract.scene==RASTAN_ATTRACT_GAME_OVER);
                CHECK(CeimGS_AttractTick(game,1u));
                CHECK(game->attract.scene==RASTAN_ATTRACT_NAME_ENTRY);
                CHECK(Rastan_HighScoreReadEntry(&game->highScores,0u,&entry));
                CHECK(entry.sectionIndex==12u && entry.score==10000u);
                CHECK(CeimGS_AttractKey(game,0xC1u));
                CHECK(CeimGS_AttractKey(game,0x8Du));
                CHECK(game->attract.scene==RASTAN_ATTRACT_TITLE && game->sessionEnded);
                game->highScores=saved;
            }
        }
        {
            const RastanRngReadTimeHex clock={0x1234u,0x7E10u,0x091Bu,3u};
            CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
            CHECK(CeimGS_LoadPhase(game->resources,7u));
            CeimGS_PlayDestroy(game->play);game->session->newGame.phaseIndex=7u;
            game->play=CeimGS_PlayEnter(game->session);CHECK(game->play!=NULL);
            game->play->invulnerable=1u;
            /* Isolated trap poses stay inside the current viewport. Expected
             * layers come from retail $7D23 descriptors, not host constants. */
            for(unsigned area=0u;area<2u;++area) {
                if(area!=0u) {
                    CHECK(CeimGS_LoadPhase(game->resources,9u));
                    CeimGS_PlayDestroy(game->play);game->session->newGame.phaseIndex=9u;
                    game->play=CeimGS_PlayEnter(game->session);CHECK(game->play!=NULL);
                    game->play->invulnerable=1u;
                }
            RastanDcbIndex trap=Rastan_DcbAlloc(0x68u,(int16_t)(game->play->camera.virtualX+64u),(int16_t)(game->play->camera.virtualY+80u));
            CHECK(trap!=RASTAN_DCB_INVALID_INDEX);
            for(unsigned face=0u;face<2u;++face)for(unsigned phase=0u;phase<7u;++phase) {
                RastanDcbView v=Rastan_DcbRead(trap);v.action1=2u;v.step1=(uint16_t)(phase*2u);v.xtra1=20u;v.face=(uint16_t)(face*0x8000u);v.timer=0x7FFFu;Rastan_DcbWrite(trap,&v);
                Rastan_DrawQueuesReset(&game->play->queues);
                game->play->fixed.dcbDispatch(trap,0x68u,0u,game->play);
                CHECK(game->play->error==0u);
                const uint8_t *r=game->resources->resident02;
                unsigned a=0x7D23u+phase*2u+face*14u;
                unsigned ptr=(unsigned)(r[a]|((unsigned)r[a+1u]<<8u)),expected=0u,draws=0u;
                RastanDrawQueues wanted;Rastan_DrawQueuesReset(&wanted);
                for(;expected<3u;++expected) {
                    unsigned sh=(unsigned)(r[ptr+expected*4u]|((unsigned)r[ptr+expected*4u+1u]<<8u));
                    if(sh&0x8000u)break;
                    int16_t dx=(int16_t)(r[ptr+expected*4u+2u]|((uint16_t)r[ptr+expected*4u+3u]<<8u));
                    CHECK(Rastan_DrawSubmit(&wanted,game->resources->shapeTables.groupBase,(uint16_t)(sh|v.face),
                        (uint16_t)(v.x+dx),(uint16_t)v.y,game->play->camera.virtualX,game->play->camera.virtualY,
                        game->play->pipeline.scrollOffset,0u,NULL)==RAST_DRAW_QUEUED);
                    unsigned token=game->resources->shapeTables.groupBase[sh>>8u]+(sh&255u),found=0u;
                    for(unsigned q=0u;q<4u;++q)for(unsigned e=0u;e<game->play->queues.countBytes[q]/2u;++e)
                        if(game->play->queues.entry[q][e].compiledShapeToken==(uint16_t)(token|v.face))++found;
                    CHECK(found==1u);
                }
                for(unsigned q=0u;q<4u;++q)draws+=game->play->queues.countBytes[q]/2u;
                CHECK(draws==expected && expected>0u);
                CHECK(memcmp(&wanted,&game->play->queues,sizeof(wanted))==0);
            }
            {
                RastanDcbView v=Rastan_DcbRead(trap);v.action1=2u;v.step1=6u;Rastan_DcbWrite(trap,&v);
                CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                capture_frame(game,area==0u?"round3-wall-flame":"round4-wall-flame");
            }
            Rastan_DcbFree(trap);Rastan_DcbRawCounter6CDecrement();
            if(area==0u) {
                /* Original 3B callback installs the paired floor mechanism
                 * at D3/700. Test its real draw queue without moving it. */
                RastanDcbIndex spike=RASTAN_DCB_INVALID_INDEX;
                CHECK(Rastan_FixedCallbackExecute(0x553Du,&game->play->fixed).status==RAST_FIXED_CALLBACK_EXEC_OK);
                for(unsigned slot=1u;slot<Rastan_DcbHighWaterCount();++slot) {
                    RastanDcbIndex d=(RastanDcbIndex)(slot*2u);
                    RastanDcbView v=Rastan_DcbRead(d);
                    if(v.type==0x18u && v.x==0xD3 && v.y==0x700)spike=d;
                }
                CHECK(spike!=RASTAN_DCB_INVALID_INDEX);
                RastanDcbView v=Rastan_DcbRead(spike);
                CHECK(v.priority==3u && v.action2==0x140Au && v.xtra4==0x140Bu && v.xtra5==0x140Cu);
                game->play->camera.virtualX=(uint16_t)(v.x-64);
                game->play->camera.virtualY=(uint16_t)(v.y-80);
                for(unsigned moving=0u;moving<2u;++moving) {
                    RastanDrawQueues wanted;
                    uint16_t extent=moving?31u:2u,shape=v.action2;
                    v.action1=moving?0u:4u;v.step1=15u;v.xtra3=24u;
                    Rastan_DcbWrite(spike,&v);
                    Rastan_DrawQueuesReset(&game->play->queues);
                    game->play->fixed.dcbDispatch(spike,0x18u,6u,game->play);
                    CHECK(!game->play->error);
                    Rastan_DrawQueuesReset(&wanted);
                    for(;;) {
                        CHECK(Rastan_DrawSubmit(&wanted,game->resources->shapeTables.groupBase,
                            shape,(uint16_t)(v.x+v.step2+8),(uint16_t)(v.y-extent),
                            game->play->camera.virtualX,game->play->camera.virtualY,
                            game->play->pipeline.scrollOffset,6u,NULL)==RAST_DRAW_QUEUED);
                        CHECK(Rastan_DrawSubmit(&wanted,game->resources->shapeTables.groupBase,
                            shape,(uint16_t)(v.x+v.step2),(uint16_t)(v.y-extent),
                            game->play->camera.virtualX,game->play->camera.virtualY,
                            game->play->pipeline.scrollOffset,6u,NULL)==RAST_DRAW_QUEUED);
                        if(extent<=16u)break;
                        extent=(uint16_t)(extent-16u);shape=v.xtra4;
                    }
                    CHECK(Rastan_DrawSubmit(&wanted,game->resources->shapeTables.groupBase,
                        v.xtra5,(uint16_t)(v.x-3),(uint16_t)v.y,
                        game->play->camera.virtualX,game->play->camera.virtualY,
                        game->play->pipeline.scrollOffset,4u,NULL)==RAST_DRAW_QUEUED);
                    CHECK(memcmp(&wanted,&game->play->queues,sizeof(wanted))==0);
                }
            }
            }
            CHECK(CeimGS_LoadPhase(game->resources,6u));
            CeimGS_PlayDestroy(game->play);game->session->newGame.phaseIndex=6u;
            game->play=CeimGS_PlayEnter(game->session);CHECK(game->play!=NULL);
            game->play->invulnerable=1u;
            RastanDcbIndex skel=Rastan_SkeletonConstruct((int16_t)(game->play->camera.virtualX+64u),(int16_t)(game->play->camera.virtualY+80u),(int16_t)game->play->player.posX);
            CHECK(skel!=RASTAN_DCB_INVALID_INDEX);
            for(unsigned depth=0u;depth<=22u;depth+=2u) {
                RastanDcbView v=Rastan_DcbRead(skel);v.action1=0x12u;v.action2=2u;v.step2=(uint16_t)depth;v.step1=0u;v.xtra2=100u;Rastan_DcbWrite(skel,&v);
                Rastan_DrawQueuesReset(&game->play->queues);
                game->play->fixed.dcbDispatch(skel,0x62u,0u,game->play);
                if(game->play->error)fprintf(stderr,"Skeleton depth%u error%u addr%06x shapeCount%u\n",depth,game->play->error,game->play->errorAddress,game->resources->groupCount[19u]);
                CHECK(game->play->error==0u);
                unsigned draws=0u,heads=0u;
                for(unsigned q=0u;q<4u;++q)for(unsigned e=0u;e<game->play->queues.countBytes[q]/2u;++e) {
                    unsigned token=game->play->queues.entry[q][e].compiledShapeToken&0x7FFFu;
                    if(token==game->resources->shapeTables.groupBase[19u]+12u)++heads;
                    ++draws;
                }
                CHECK(draws==(24u-depth)/2u && heads==1u);
            }
            CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            capture_frame(game,"skeleton-head-burial");
            Rastan_DcbFree(skel);Rastan_DcbRawCounter6CDecrement();
            CHECK(CeimGS_LoadPhase(game->resources,9u));
            CeimGS_PlayDestroy(game->play);game->session->newGame.phaseIndex=9u;
            game->play=CeimGS_PlayEnter(game->session);CHECK(game->play!=NULL);
            game->play->invulnerable=1u;
            RastanDcbIndex flame=Rastan_DcbAlloc(0x3Cu,(int16_t)(game->play->camera.virtualX+64u),(int16_t)(game->play->camera.virtualY+150u));
            CHECK(flame!=RASTAN_DCB_INVALID_INDEX);
            RastanDcbView v=Rastan_DcbRead(flame);v.xtra1=0x1508u;v.timer=0x7FFFu;Rastan_DcbWrite(flame,&v);
            unsigned transitions=0u;
            for(unsigned tick=0u;tick<600u;++tick) {
                RastanDcbView old=Rastan_DcbRead(flame);RastanRngState rngCopy=game->session->rng;
                uint16_t action=old.action1,extent=old.step1,pulse=old.xtra3,target=old.xtra2;
                const uint8_t *r=game->resources->resident02;
                if((action==0u || action==4u) && extent==0u) {
                    unsigned at=0x70F2u+(Rastan_RngNext(&rngCopy)&0x1Eu);
                    target=(uint16_t)(r[at]|((uint16_t)r[at+1u]<<8u));action=0u;++transitions;
                }
                if(action==0u) {
                    if((uint16_t)(extent+16u)<target)extent=(uint16_t)(extent+16u);
                    else { action=2u;pulse=0u; }
                } else if(action==4u)extent=(uint16_t)(extent-16u);
                if(action==2u) {
                    unsigned at=0x7112u+pulse;
                    extent=(uint16_t)(extent+(uint16_t)(r[at]|((uint16_t)r[at+1u]<<8u)));
                    if(pulse>=14u)action=4u;pulse=(uint16_t)(pulse+2u);
                }
                Rastan_DrawQueuesReset(&game->play->queues);
                game->play->fixed.dcbDispatch(flame,0x3Cu,0u,game->play);CHECK(game->play->error==0u);
                v=Rastan_DcbRead(flame);
                CHECK(v.action1==action && v.step1==extent && v.xtra3==pulse && v.xtra2==target);
                CHECK(memcmp(&game->session->rng,&rngCopy,sizeof(rngCopy))==0);
            }
            CHECK(transitions>10u);
            puts("Retail trap layers/both facings, skeleton head at every burial depth and600-frame fireball/RNG trace passed");
        }
        {
            RastanRngReadTimeHex quitClock={0};
            CeimGSGame *before=malloc(sizeof(*before));uint8_t *overlay=malloc(65536u);
            CeimGSResources *resources=game->resources;
            CHECK(before!=NULL && overlay!=NULL);memcpy(before,game,sizeof(*before));
            memcpy(overlay,game->visibleE1,65536u);
            CHECK(CeimGS_GameQuitOverlay(game,overlay));
            /* The taller one-choice dialog covers rows 74..125 only.
             * Neither surrounding scene pixels nor scene palette change. */
            CHECK(memcmp(overlay+0x2000u,game->visibleE1+0x2000u,74u*160u)==0);
            CHECK(memcmp(overlay+0x2000u+126u*160u,game->visibleE1+0x2000u+126u*160u,74u*160u)==0);
            CHECK(memcmp(overlay+0x9D00u,game->visibleE1+0x9D00u,0x300u)==0);
            CHECK(memcmp(before,game,sizeof(*before))==0);
            CHECK(memcmp(overlay,game->visibleE1,65536u)!=0);
            memcpy(game->visibleE1,overlay,65536u);capture_frame(game,"quit-prompt");
            memcpy(game->visibleE1,before->visibleE1,65536u);free(overlay);
            game->paused=1u;game->play->invulnerable=1u;
            CHECK(CeimGS_GameQuitToTitle(game));
            CHECK(game->play==NULL && game->session==NULL && !game->paused);
            CHECK(game->resources==resources && game->attract.scene==RASTAN_ATTRACT_TITLE);
            CHECK(memcmp(&game->highScores,&before->highScores,sizeof(game->highScores))==0);
            CHECK(CeimGS_GameBeginDemo(game,&quitClock)==CEIMGS_GAME_OK);
            CHECK(game->play->invulnerable==0u && game->demoActive && !game->paused);
            {
                unsigned moved=0u,changed=0u;uint16_t x=game->play->player.posX,y=game->play->player.posY;
                memcpy(before->visibleE1,game->visibleE1,65536u);
                for(unsigned i=0u;i<80u && game->demoActive;++i) {
                    CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
                    if(game->play->player.posX!=x || game->play->player.posY!=y)++moved;
                    if(memcmp(before->visibleE1+0x2F00u,game->visibleE1+0x2F00u,160u*160u)!=0)++changed;
                }
                CHECK(moved>10u && changed>10u);capture_frame(game,"demo-after-cheat-quit");
            }
            CHECK(CeimGS_GameQuitToTitle(game));
            CHECK(CeimGS_GameMenuKey(game,0xB1u)==CEIMGS_GAME_SESSION_NOT_CONNECTED);
            CHECK(CeimGS_GamePrepareSession(game,&quitClock)==CEIMGS_GAME_OK);
            CHECK(game->play->invulnerable==0u);
            CHECK(CeimGS_GameBeginReady(game));
            CHECK(game->play!=NULL && game->session!=NULL && !game->sessionEnded);
            {
                CeimGSMusic *m=calloc(1u,sizeof(*m));int16_t pcm[1024];
                CHECK(m!=NULL);CeimGS_MusicInit(m,game->session);
                CeimGS_MusicCommandFeedback(m);CeimGS_MusicRender(m,pcm,1024u);
                CHECK(m->pickupSamples==1u && m->sampledAccepted==1u && m->error==0u);
                CeimGS_MusicCommandFeedback(m);CeimGS_MusicRender(m,pcm,1024u);
                CHECK(m->pickupSamples==2u && m->sampledAccepted==2u && m->error==0u);free(m);
            }
            free(before);puts("Pause-style quit dialog isolation/title restart and two pickup command cues passed");
        }
        {
            RastanRngReadTimeHex clock={0};
            /* Original score units append two zero glyphs. Score1387 means
             * displayed138700. A legacy table headed13870 is ten times higher. */
            Rastan_HighScoreInitCommercialDefaults(&game->highScores);
            CHECK(CeimGS_GameQuitToTitle(game));
            CHECK(CeimGS_GameMenuKey(game,0xB1u)==CEIMGS_GAME_SESSION_NOT_CONNECTED);
            CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
            CHECK(game->play->engine.playerMode==0u && game->play->engine.credits==6u);
            game->play->score.score=1387u;game->play->engine.reserveLives=0u;
            CHECK(scoring_death(game));CHECK(game->play->continueState.active);
            CHECK(game->play->continueState.creditGlyph==0xB6u);capture_frame(game,"continue-six-remaining");
            CHECK(CeimGS_GameFrame(game,RASTAN_WIN_KEY_ATTACK)==CEIMGS_GAME_OK);
            CHECK(game->play->engine.credits==5u);
            for(unsigned i=0u;i<300u && game->play->respawnWait;++i)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            game->play->engine.reserveLives=0u;CHECK(scoring_death(game));
            CHECK(game->play->continueState.active && game->play->continueState.creditGlyph==0xB5u);
            capture_frame(game,"continue-five-remaining");
            for(unsigned i=0u;i<700u && !game->sessionEnded;++i)CHECK(CeimGS_GameFrame(game,0u)==CEIMGS_GAME_OK);
            CHECK(game->sessionEnded && game->attract.scene==RASTAN_ATTRACT_GAME_OVER);
            CeimGS_AttractGameOverAudioDone(game,0);CHECK(CeimGS_AttractTick(game,5000u));
            CHECK(game->attract.scene==RASTAN_ATTRACT_NAME_ENTRY);capture_frame(game,"single-player-qualifying-name");
            CHECK(CeimGS_AttractKey(game,0xC1u));CHECK(CeimGS_AttractKey(game,0x8Du));
            CHECK(game->attract.scene==RASTAN_ATTRACT_TITLE);
            {
                RastanHighScoreEntryView entry;
                CHECK(Rastan_HighScoreReadEntry(&game->highScores,0u,&entry));
                CHECK(entry.score==1387u && entry.name[0]==0xC1u);
            }
            /* Representative historical bundled-file ranks. This fixture
             * changes only input leaderboard data, not qualification rules. */
            Rastan_HighScoreInitCommercialDefaults(&game->highScores);
            const uint32_t prior[]={8289u,8737u,9956u,11090u,13870u};
            for(unsigned i=0u;i<5u;++i)CHECK(Rastan_HighScoreInsert(&game->highScores,0u,prior[i])==0);
            CHECK(CeimGS_GamePrepareSession(game,&clock)==CEIMGS_GAME_OK);
            CHECK(game->session->health.scoreboard.highScoreLo==13870u);
            capture_frame(game,"legacy-table-high-score");
            game->play->score.score=1387u;game->play->engine.reserveLives=0u;game->play->engine.credits=0u;
            CHECK(scoring_death(game));CHECK(game->sessionEnded);
            CeimGS_AttractGameOverAudioDone(game,0);CHECK(CeimGS_AttractTick(game,5000u));
            CHECK(game->attract.scene==RASTAN_ATTRACT_TITLE);
            puts("Single-player qualifying name entry, remaining credits6->5 and legacy-table nonqualification verified; countdown unchanged");
        }
        CeimGS_GameShutdown(game);
        reader.reject="MAPS/RND1A.FLG";
        CHECK(CeimGS_GameStartOriginal(game,read_resource,&reader,&error)==CEIMGS_GAME_RESOURCE_FAILED);
        CHECK(strcmp(error.path,reader.reject)==0 && game->resources==NULL);
    }
    puts("PASS production resource startup / failure cleanup (retail checks require resource directory)");
done:
    CeimGS_GameShutdown(game);free(game);return result;
}

