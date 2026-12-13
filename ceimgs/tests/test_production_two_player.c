/*
 CeimGS - Two-player production regression tests

 Exercise player switching, session transitions and score persistence.
 See LEGAL.md for copyright and licensing information.
*/

/* Resource-backed production state/transition regression. Death/score/phase
 * setup is controlled; this is not a natural Windows controller playthrough. */
#include "game.h"
#include "rastan_win_keyboard_input.h"
#include "progression/rastan_checkpoints.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);exit(1); } } while(0)
/* File-backed host seam, isolated from original resources. The actual
 * Windows temporary-file/rename writer is built separately. */
static FILE *savedScores;
static unsigned scoreWrites;
static int denyScoreWrite;
static int write_scores(const char *path,const uint8_t *data,size_t size,void *user)
{
    (void)user;CHECK(strcmp(path,CEIMGS_HIGHSCORE_PATH)==0);
    ++scoreWrites;if(denyScoreWrite)return 0;
    CHECK(size==101u);
    if(!savedScores)savedScores=tmpfile();
    CHECK(savedScores!=NULL);rewind(savedScores);
    return fwrite(data,1u,size,savedScores)==size && fflush(savedScores)==0;
}
static int read_file(const char *relative,uint8_t *out,size_t cap,size_t *size,void *user)
{
    char name[4096];FILE *f;long n;
    /* Controlled rank fixtures use commercial defaults, not the resource
     * archive's previously saved operator scores. */
    if(strcmp(relative,CEIMGS_HIGHSCORE_PATH)==0) {
        if(!savedScores)return 0;
        rewind(savedScores);*size=fread(out,1u,cap,savedScores);return 1;
    }
    if(snprintf(name,sizeof(name),"%s/%s",(const char *)user,relative)<0)return 0;
    f=fopen(name,"rb");if(!f)return 0;
    if(fseek(f,0,SEEK_END)!=0) { fclose(f);return 0; }
    n=ftell(f);rewind(f);
    if(n<=0 || (size_t)n>cap) { fclose(f);return 0; }
    *size=fread(out,1,(size_t)n,f);fclose(f);return *size==(size_t)n;
}
static void frame(CeimGSGame *g,uint32_t keys)
{
    CeimGSGameStatus status=CeimGS_GameFrame(g,keys);
    if(status!=CEIMGS_GAME_OK)fprintf(stderr,"status=%u error=%u address=%x phase=%u active=%u X=%x Y=%x action=%x step=%x\n",status,g->play->error,g->play->errorAddress,g->session->newGame.phaseIndex,g->session->newGame.activePlayer,g->play->player.posX,g->play->player.posY,g->play->player.action1,g->play->player.step1);
    CHECK(status==CEIMGS_GAME_OK);
    CHECK(g->play->error==0u && g->session->memoryErrors==0u);
}
static void ready_done(CeimGSGame *g)
{
    unsigned before=g->play->respawns;
    uint16_t counter=g->play->engine.frameCounter;
    CHECK(g->play->respawnWait==CEIMGS_RESPAWN_READY_MS && CEIMGS_RESPAWN_READY_MS==1500u);
    CHECK(CeimGS_GameFrameElapsed(g,0u,400u)==CEIMGS_GAME_OK);
    CHECK(g->play->respawnWait==1100u);
    g->paused=1u;
    CHECK(CeimGS_GameFrameElapsed(g,0u,5000u)==CEIMGS_GAME_OK);
    CHECK(g->play->respawnWait==1100u);
    g->paused=0u;
    CHECK(CeimGS_GameFrameElapsed(g,0u,1099u)==CEIMGS_GAME_OK);
    CHECK(g->play->respawnWait==1u && g->play->respawns==before);
    CHECK(g->play->engine.frameCounter==counter);
    CHECK(CeimGS_GameFrameElapsed(g,0u,1u)==CEIMGS_GAME_OK);
    CHECK(g->play->respawns==before+1u);
    CHECK(g->play->error==0u && g->session->memoryErrors==0u);
    CHECK(g->play->respawnWait==0u && g->play->player.life==48u);
    CHECK(g->play->player.weaponSelector==0u && g->play->player.ringState45E7<0);
}
static void die(CeimGSGame *g)
{
    RastanDcbView d=Rastan_DcbRead(0u);
    g->play->player.life=0u;g->play->player.action1=0x18u;g->play->player.step1=0u;
    d.life=0u;d.action1=0x18u;d.step1=0u;Rastan_DcbWrite(0u,&d);
    for(unsigned i=0u;i<300u && !g->play->respawnWait &&
        !g->play->continueState.active && !g->sessionEnded;++i)frame(g,0u);
    CHECK(g->play->respawnWait || g->play->continueState.active || g->sessionEnded);
}
static void finish_score(CeimGSGame *g,uint8_t letter)
{
    CHECK(g->sessionEnded && g->attract.scene==RASTAN_ATTRACT_GAME_OVER);
    CeimGS_AttractGameOverAudioDone(g,0);
    CHECK(CeimGS_AttractTick(g,5000u));
    if(g->attract.scene==RASTAN_ATTRACT_NAME_ENTRY) {
        CHECK(CeimGS_AttractKey(g,letter));
        if(letter==0xC2u)CHECK(CeimGS_AttractTick(g,30000u));
        else CHECK(CeimGS_AttractKey(g,0x8Du));
    }
}
static uint16_t word(CeimGSSession *s,unsigned a)
{ return (uint16_t)(s->resources->resident02[a]|((uint16_t)s->resources->resident02[a+1u]<<8u)); }
int main(int argc,char **argv)
{
    CeimGSGame *g=calloc(1u,sizeof(*g));CeimGSResourceError error;
    RastanRngReadTimeHex clock={0};unsigned firstX;
    CHECK(argc==2 && g!=NULL);
    CHECK(CeimGS_GameStartOriginal(g,read_file,argv[1],&error)==CEIMGS_GAME_OK);
    CHECK(CeimGS_GameMenuKey(g,0xCBu)==CEIMGS_GAME_OK);
    CHECK(CeimGS_GameMenuKey(g,0xB2u)==CEIMGS_GAME_SESSION_NOT_CONNECTED);
    CHECK(CeimGS_GamePrepareSession(g,&clock)==CEIMGS_GAME_OK);
    CeimGS_GameSetHighScoreWriter(g,write_scores,NULL);
    firstX=g->play->player.posX;
    g->play->score.score=123u;g->play->score.extraLifeProgress=17u;
    /* A later authored phase0 checkpoint: native lookup, not a host checkpoint. */
    g->play->player.posX=0x0600u;g->play->player.posY=0x0100u;
    g->play->camera.virtualX=0x05F0u;g->play->camera.virtualY=0x0080u;
    g->play->camera.oldPlayerX=0x0600u;g->play->camera.oldPlayerY=0x0100u;
    die(g);
    CHECK(g->session->newGame.activePlayer==1u && g->play->score.score==0u);
    CHECK(g->play->engine.reserveLives==2u && g->play->engine.credits==6u);
    CHECK(g->session->health.scoreboard.currentPlayer==1u);
    CHECK(word(g->session,0x2A3Fu)==123u && word(g->session,0x2A43u)==0u);
    ready_done(g);CHECK(g->play->player.posX==firstX);
    g->play->score.score=456u;g->play->score.extraLifeProgress=29u;
    die(g);CHECK(g->session->newGame.activePlayer==0u && g->play->score.score==123u);
    CHECK(g->play->engine.reserveLives==1u && g->play->score.extraLifeProgress==17u);
    CHECK(word(g->session,0x2A43u)==456u);ready_done(g);
    CHECK(g->play->player.posX!=firstX);
    /* Controlled live travel reaches authentic fortress resources; the other
     * player's outdoor checkpoint must survive both resource replacements. */
    CHECK(CeimGS_PlaySkipSublevel(g->play));CHECK(g->session->newGame.phaseIndex==1u);
    die(g);CHECK(g->session->newGame.activePlayer==1u && g->session->newGame.phaseIndex==0u);
    CHECK(g->resources->stage.phase==0u && g->play->score.score==456u);ready_done(g);
    die(g);CHECK(g->session->newGame.activePlayer==0u && g->session->newGame.phaseIndex==1u);
    CHECK(g->resources->stage.phase==1u);ready_done(g);
    /* Exhaustion offers the dying player continue BEFORE selecting the other. */
    g->play->engine.reserveLives=0u;die(g);CHECK(g->play->continueState.active);
    CHECK(g->session->newGame.activePlayer==0u);frame(g,RASTAN_WIN_KEY_ATTACK);
    CHECK(g->session->newGame.activePlayer==1u && g->play->engine.credits==6u);ready_done(g);
    g->play->engine.reserveLives=1u; /* Keep P2 eligible for the next return. */
    die(g);CHECK(g->session->newGame.activePlayer==0u);
    CHECK(g->play->engine.credits==5u && g->play->engine.reserveLives==2u);ready_done(g);
    /* Decline P1: its score/editor finishes, then P2 continues the same game. */
    g->play->engine.reserveLives=0u;die(g);CHECK(g->play->continueState.active);
    for(unsigned i=0u;i<700u && !g->sessionEnded;++i)frame(g,0u);
    denyScoreWrite=1;
    finish_score(g,0xC1u);CHECK(g->highScoreWriteFailed && scoreWrites==1u);
    denyScoreWrite=0;
    CHECK(!g->sessionEnded && g->session->newGame.activePlayer==1u);
    ready_done(g);CHECK(g->play->score.score==456u);
    die(g);CHECK(g->play->continueState.active);
    frame(g,RASTAN_WIN_KEY_ATTACK);
    CHECK(g->session->newGame.activePlayer==1u && g->play->engine.credits==5u);ready_done(g);
    /* Last eligible player, no credits: independent second score submission. */
    g->play->engine.reserveLives=0u;g->play->engine.credits=0u;die(g);
    finish_score(g,0xC2u);CHECK(!g->highScoreWriteFailed && scoreWrites==2u);
    CHECK(g->sessionEnded && g->attract.scene==RASTAN_ATTRACT_TITLE);
    {
        unsigned names=0u;
        for(unsigned i=0u;i<5u;++i) {
            RastanHighScoreEntryView entry;CHECK(Rastan_HighScoreReadEntry(&g->highScores,i,&entry));
            if((entry.score==123u && entry.name[0]==0xC1u) ||
               (entry.score==456u && entry.name[0]==0xC2u))++names;
        }
        CHECK(names==2u);
    }
    /* Destroy the application completely, then load the saved file through
     * production startup. Both names must survive the failed-first-save case. */
    CeimGS_GameShutdown(g);free(g);g=calloc(1u,sizeof(*g));CHECK(g!=NULL);
    CHECK(CeimGS_GameStartOriginal(g,read_file,argv[1],&error)==CEIMGS_GAME_OK);
    CHECK(g->highScoreLoadResult==CEIMGS_HIGHSCORE_IMPORTED);
    {
        unsigned names=0u;
        for(unsigned i=0u;i<5u;++i) {
            RastanHighScoreEntryView entry;CHECK(Rastan_HighScoreReadEntry(&g->highScores,i,&entry));
            if((entry.score==123u && entry.name[0]==0xC1u) ||
               (entry.score==456u && entry.name[0]==0xC2u))++names;
        }
        CHECK(names==2u);
    }
    CHECK(CeimGS_GameMenuKey(g,0xB2u)==CEIMGS_GAME_SESSION_NOT_CONNECTED);
    CHECK(CeimGS_GamePrepareSession(g,&clock)==CEIMGS_GAME_OK);
    CHECK(g->session->newGame.activePlayer==0u && g->play->score.score==0u);
    /* Bounded phase-replacement census, using each phase's authored starting
     * checkpoint in the inactive native lane. Not a full-route/boss victory test. */
    for(unsigned phase=0u;phase<12u;++phase) {
        unsigned other=g->session->newGame.activePlayer^1u;
        RastanSavedPlayerState *saved=&g->play->turn.saved[other];
        const RastanCheckpointDef *c=&g_rastanCheckpoints[g_rastanPhaseCheckpointRanges[phase].first];
        memset(saved,0,sizeof(*saved));saved->phaseIndex=(uint16_t)phase;
        saved->playerX=c->playerX;saved->playerY=c->playerY;
        saved->reserveLives=2;saved->credits=6u;
        die(g);CHECK(g->session->newGame.activePlayer==other);
        CHECK(g->session->newGame.phaseIndex==phase && g->resources->stage.phase==phase);
        ready_done(g);frame(g,0u);
    }
    CeimGS_GameShutdown(g);free(g);if(savedScores)fclose(savedScores);
    puts("PASS: alternating scores/checkpoints/phases/continue/exhaustion/name entries/new game");
    return 0;
}
