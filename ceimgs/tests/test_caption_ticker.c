/*
 CeimGS - Host controls and timing regression tests

 Verify caption ticker behavior, input mapping and game and presentation clocks.
 See LEGAL.md for copyright and licensing information.
*/

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <limits.h>
#include <wchar.h>
#include "caption_ticker.h"
#include "controller_input.h"
#include "bat_timing.h"
#include "game_clock.h"
#include "presentation_clock.h"

static void test_game_clock(void)
{
    CeimGSGameClock c = {0};
    const uint64_t origin = 1234567u;
    unsigned ticks = 0u;
    assert(CeimGS_GameClockDue(&c, origin) == 0u);
    assert(CeimGS_GameClockDue(&c, origin + 49999u) == 0u);
    assert(CeimGS_GameClockFraction(&c, origin + 25000u) == 500u);
    assert(CeimGS_GameClockDue(&c, origin + 50000u) == 1u);
    ticks = 1u;
    /* Irregular wake delivery; each deadline remains on its original grid. */
    for (uint64_t t = 60000u; t < 32000000u; t += 15625u)
        ticks += CeimGS_GameClockDue(&c, origin + t);
    assert(ticks == 639u);
    ticks += CeimGS_GameClockDue(&c, origin + 32000000u);
    assert(ticks == 640u && c.nextUs == origin + 32050000u);
    assert(c.rebases == 0u);
    for (unsigned i = 1u; i <= 320u; ++i)
        ticks += CeimGS_GameClockDue(&c, origin + 32000000u + i * UINT64_C(50000));
    assert(ticks == 960u && c.nextUs == origin + 48050000u);
    for (unsigned i = 1u; i <= 160u; ++i)
        ticks += CeimGS_GameClockDue(&c, origin + 48000000u + i * UINT64_C(50000));
    assert(ticks == 1120u && c.nextUs == origin + 56050000u);
    assert(CeimGS_GameClockDue(&c, origin + 56100000u) == 2u);
    assert(CeimGS_GameClockDue(&c, origin + 57000000u) == 0u && c.rebases == 1u);
    assert(CeimGS_GameClockDue(&c, origin + 57050000u) == 1u);
    CeimGS_GameClockReset(&c);
    assert(CeimGS_GameClockDue(&c, origin + 99000000u) == 0u);
    assert(CeimGS_GameClockDue(&c, origin + 99049999u) == 0u);
    assert(CeimGS_GameClockDue(&c, origin + 99050000u) == 1u);
    assert(CeimGS_GameClockDue(&c, origin + 100u) == 0u && c.rebases == 2u);
}


static void test_presentation_clock(void)
{
    CeimGSPresentationClock p={0};
    CeimGSGameClock g={0};
    unsigned frames=0u,ticks=0u;
    const uint64_t origin=1234567u;
    CeimGS_PresentationClockArm(&p,origin);
    CeimGS_GameClockArm(&g,origin);
    assert(!CeimGS_PresentationClockDue(&p,origin+16666u));
    for(unsigned i=1u;i<=60u;++i) {
        const uint64_t now=origin+((uint64_t)i*1000000u+59u)/60u;
        assert(p.nextUs==now);
        frames+=(unsigned)CeimGS_PresentationClockDue(&p,now);
        assert(!CeimGS_PresentationClockDue(&p,now));
        ticks+=CeimGS_GameClockDue(&g,now);
    }
    assert(frames==60u && ticks==20u && g.rebases==0u);
    assert(p.nextUs==origin+1016667u);
    /* A delayed render has no backlog; the game clock is untouched. */
    assert(CeimGS_PresentationClockDue(&p,origin+1750000u));
    assert(p.nextUs==origin+1766667u);
    assert(!CeimGS_PresentationClockDue(&p,origin+1750000u));
    assert(g.nextUs==origin+1050000u);
    assert(!CeimGS_PresentationClockDue(&p,origin));
    assert(p.nextUs==origin+16667u);
}

static void test_bat_timing(void)
{
    CeimGSBatTiming t = {0};
    wchar_t text[96];
    assert(!CeimGS_BatTimingRequested(0u,L'\0'));
    assert(!CeimGS_BatTimingRequested(0u,L'1'));
    assert(!CeimGS_BatTimingRequested(1u,L'0'));
    assert(!CeimGS_BatTimingRequested(1u,L'Y'));
    assert(!CeimGS_BatTimingRequested(2u,L'1'));
    assert(!CeimGS_BatTimingRequested(3u,L'1'));
    assert(CeimGS_BatTimingRequested(1u,L'1'));
    CeimGS_BatTimingSample(&t, 1000u, 0u, 0u, 0u, 0u);
    CeimGS_BatTimingSample(&t, 32950u, 0u, 0u, 0u, 639u);
    CeimGS_BatTimingSample(&t, 33000u, 0u, 0u, 1u, 0u);
    assert(t.waveNumber == 1u && t.lastValid && t.lastMs == 32000u);
    CeimGS_BatTimingSample(&t, 49000u, 0u, 0u, 2u, 0u);
    assert(t.waveNumber == 2u && t.lastMs == 16000u);
    CeimGS_BatTimingSample(&t, 57000u, 0u, 0u, 3u, 0u);
    CeimGS_BatTimingSample(&t, 59400u, 0u, 0u, 3u, 48u);
    assert(t.waveNumber == 3u && t.lastMs == 8000u && t.elapsedMs == 2400u);
    assert(CeimGS_BatTimingFormat(&t, text, 96u) > 0);
    assert(wcscmp(text, L"BAT 3 | LAST 8.00s | NOW 2.40s") == 0);
    CeimGS_BatTimingSample(&t, 60200u, 0u, 0u, 3u, 0u);
    assert(t.waveNumber == 3u && t.lastMs == 8000u && t.elapsedMs == 0u);
    CeimGS_BatTimingSample(&t, 68200u, 0u, 0u, 4u, 0u);
    assert(t.lastValid && t.lastMs == 8000u);
    CeimGS_BatTimingInterrupt(&t);
    CeimGS_BatTimingSample(&t, 88200u, 0u, 0u, 5u, 0u);
    assert(!t.lastValid && t.waveNumber == 5u && t.continuous);
    CeimGS_BatTimingSample(&t, 96200u, 0u, 0u, 6u, 0u);
    assert(t.lastValid && t.lastMs == 8000u);
    CeimGS_BatTimingSample(&t, 99000u, 0u, 1u, 6u, 0u);
    assert(t.waveNumber == 0u && !t.lastValid && t.elapsedMs == 0u);
    CeimGS_BatTimingSample(&t, 131000u, 0u, 1u, 7u, 0u);
    assert(t.waveNumber == 1u && t.lastMs == 32000u);
    CeimGS_BatTimingSample(&t, 135000u, 1u, 2u, 7u, 1u);
    assert(t.waveNumber == 0u && !t.lastValid && !t.continuous);
    CeimGS_BatTimingSample(&t, 136000u, 0u, 0u, 0u, 0u);
    assert(t.waveNumber == 0u && !t.lastValid && t.continuous);
}


static void test_bat_menu_resume(void)
{
    CeimGSBatTiming t = {0};
    wchar_t label[96];
    CeimGS_BatTimingSample(&t, 1000u, 0u, 0u, 0u, 0u);
    CeimGS_BatTimingSample(&t, 33000u, 0u, 0u, 1u, 0u);
    CeimGS_BatTimingSample(&t, 36200u, 0u, 0u, 1u, 64u);
    assert(CeimGS_BatTimingFormat(&t, label, 96u) > 0);
    assert(wcscmp(label, L"BAT 1 | LAST 32.00s | NOW 3.20s") == 0);
    CeimGS_BatTimingInterrupt(&t);
    CeimGS_BatTimingInterrupt(&t);
    assert(t.counter == 64u && t.waveNumber == 1u && t.lastValid);
    CeimGS_BatTimingSample(&t, 46200u, 0u, 0u, 1u, 64u);
    assert(CeimGS_BatTimingFormat(&t, label, 96u) > 0);
    assert(wcscmp(label, L"BAT 1 | LAST 32.00s | SIM 3.20s") == 0);
    CeimGS_BatTimingSample(&t, 47200u, 0u, 0u, 1u, 84u);
    assert(CeimGS_BatTimingFormat(&t, label, 96u) > 0);
    assert(wcscmp(label, L"BAT 1 | LAST 32.00s | SIM 4.20s") == 0);
    CeimGS_BatTimingSample(&t, 59000u, 0u, 0u, 2u, 0u);
    assert(!t.lastValid && t.continuous && t.waveNumber == 2u);
    assert(CeimGS_BatTimingFormat(&t, label, 96u) > 0);
    assert(wcscmp(label, L"BAT 2 | LAST -- | NOW 0.00s") == 0);
    CeimGS_BatTimingSample(&t, 67000u, 0u, 0u, 3u, 0u);
    assert(t.lastValid && t.lastMs == 8000u);
    CeimGS_BatTimingSample(&t, 69000u, 0u, 0u, 3u, 40u);
    CeimGS_BatTimingInterrupt(&t);
    CeimGS_BatTimingSample(&t, 79000u, 0u, 0u, 3u, 0u);
    assert(t.continuous && t.waveNumber == 3u && t.elapsedMs == 0u);
    CeimGS_BatTimingSample(&t, 80000u, 0u, 1u, 3u, 0u);
    assert(t.continuous && t.waveNumber == 0u && !t.lastValid);
}

int main(void)
{
    wchar_t crawl[CEIMGS_TICKER_CHARS+1u];
    const unsigned chars=CEIMGS_TICKER_CHARS;
    assert(CeimGS_TickerBuildCrawl(crawl,chars+1u,0,0,1,320,200));
    assert(wcslen(crawl)==chars);
    assert(wcsstr(crawl,L"INPUT: KEYBOARD")!=NULL);
    assert(wcsstr(crawl,L"MIN SCALE - ORIGINAL RESOLUTION 320x200 (1x)")!=NULL);
    const unsigned width=chars*6u;
    const uint64_t period=(uint64_t)chars*CEIMGS_TICKER_CHAR_US;
    unsigned edges[CEIMGS_TICKER_CHARS+1u];
    wchar_t native[CEIMGS_NATIVE_CAPACITY],tiny[8];
    size_t normal=CeimGS_TickerCapacity(640u,width);
    /* A longer crawl can cover 3840 pixels in one cycle. Exercise a
     * window beyond a full cycle rather than assuming a fixed label length. */
    const unsigned widePixels=width>=3840u?width+1u:3840u;
    size_t wide=CeimGS_TickerCapacity(widePixels,width);
    const wchar_t *expected=L"CeimGS  |  FPS 40  |  GAME 20/s  | ";
    const size_t prefix=wcslen(expected);
    CeimGSNativeTickerFrame frame;
    assert(CEIMGS_TICKER_TIMER_MS==16);
    assert(CEIMGS_TICKER_CHAR_US==107143);
    assert(wcsstr(crawl,L"F1 - HELP")!=NULL);
    assert(wcsstr(crawl,L"F2 - KEYBOARD")!=NULL);
    assert(wcsstr(crawl,L"F3 - JOYSTICK")!=NULL);
    assert(wcsstr(crawl,L"F4 - SOUND")!=NULL);
    assert(wcsstr(crawl,L"F5 - CHEATS")!=NULL);
    assert(wcsstr(crawl,L"F11 - CAMERA")!=NULL);
    assert(wcsstr(crawl,L"F7 - TICKER")!=NULL);
    assert(wcsstr(crawl,L"F6 - GAMEPLAY")!=NULL);
    assert(wcsstr(crawl,L"F6 - CAMERA")==NULL);
    assert(wcsstr(crawl,L"F6 - TICKER")==NULL);
    assert(wcsstr(crawl,L"F8 - AUTO-FIRE")!=NULL);
    assert(wcsstr(crawl,L"F9/F10 - SCALE DOWN/UP")!=NULL);
    assert(wcsstr(crawl,L"F12 - PRESENTATION")!=NULL);
    assert(wcsstr(crawl,L"ALT+ENTER - FULLSCREEN")!=NULL);
    assert(wcsstr(crawl,L"DEATHDEFIER - INVULNERABILITY")!=NULL);
    assert(wcsstr(crawl,L"LEAPFROGGER - SKIP LEVEL")!=NULL);
    assert(CeimGS_TickerPixelPhase(0u,width)==0u);
    assert(CeimGS_TickerPixelPhase(17857u,width)==0u);
    assert(CeimGS_TickerPixelPhase(17858u,width)==1u);
    assert(CeimGS_TickerPixelPhase(1000000u,width)==55u);
    assert(CeimGS_TickerPixelPhase(2000000u,width)==111u);
    assert(CeimGS_TickerPixelPhase(period-1u,width)==width-1u);
    assert(CeimGS_TickerPixelPhase(period,width)==0u);
    assert(CeimGS_TickerPixelPhase(period*100u+17858u,width)==1u);
    assert(CeimGS_TickerPixelPhase(UINT64_MAX,0u)==0u);
    assert(CeimGS_TickerCapacity(0u,width)==CEIMGS_NATIVE_DEFAULT_CAPACITY);
    assert(CeimGS_TickerCapacity(3840u,chars)==CEIMGS_NATIVE_DEFAULT_CAPACITY);
    assert(normal>=CEIMGS_NATIVE_DEFAULT_CAPACITY);
    assert(wide>normal && wide<=CEIMGS_NATIVE_CAPACITY);
    assert((wide-1u-CEIMGS_NATIVE_PREFIX_RESERVE)/chars*width>=widePixels);
    assert(CeimGS_TickerCapacity(UINT_MAX,width)==CEIMGS_NATIVE_CAPACITY);
    edges[0]=0u;edges[1]=2u;edges[2]=12u;
    for(unsigned i=3u;i<=chars;++i)edges[i]=i*6u;
    assert(CeimGS_TickerNativePosition(0u,edges)==0u);
    assert(CeimGS_TickerNativePosition(35714u,edges)==0u);
    assert(CeimGS_TickerNativePosition(35715u,edges)==1u);
    frame=CeimGS_TickerNativeFrame(17858u,edges,1u);
    assert(frame.position==1u && frame.padding==1u);
    frame=CeimGS_TickerNativeFrame(53572u,edges,2u);
    assert(frame.position==2u && frame.padding==5u);
    frame=CeimGS_TickerNativeFrame(53572u,edges,0u);
    assert(frame.position==1u && frame.padding==0u);
    frame=CeimGS_TickerNativeFrame(period-1u,edges,1u);
    assert(frame.position==0u && frame.padding==1u);
    frame=CeimGS_TickerNativeFrame(period,edges,1u);
    assert(frame.position==0u && frame.padding==0u);
    assert(CeimGS_TickerNativePaddedText(native,wide,40u,20u,chars-1u,3u,L'\u200A',NULL,crawl));
    assert(wcsncmp(native,expected,prefix)==0);
    assert(native[prefix]==0x200Au && native[prefix+2u]==0x200Au);
    assert(native[prefix+3u]==crawl[chars-1u]);
    assert(native[prefix+4u]==crawl[0]);
    assert(wcslen(native)==wide-1u);
    assert(wcsstr(native,L"F11 - CAMERA")!=NULL);
    assert(wcsstr(native,L"F7 - TICKER")!=NULL);
    assert(wcsstr(native,L"F8 - AUTO-FIRE")!=NULL);
    assert(CeimGS_TickerNativePaddedText(native,normal,40u,20u,0u,0u,L'\0',L"SMOOTH CAMERA  |  ",crawl));
    assert(wcsstr(native,L"SMOOTH CAMERA  |  ")!=NULL);
    assert(wcsstr(native,L"MOVEMENT KEYBOARD: CURSOR KEYS")!=NULL);
    assert(!CeimGS_TickerNativePaddedText(tiny,8u,40u,20u,0u,0u,L'\0',NULL,crawl));
    assert(!CeimGS_TickerNativePaddedText(native,wide,40u,20u,0u,65u,L'\u200A',NULL,crawl));
    assert(!CeimGS_TickerNativePaddedText(native,wide,40u,20u,0u,1u,L'\0',NULL,crawl));
    assert(CEIMGS_MIN_GAME_WIDTH==320 && CEIMGS_MIN_GAME_HEIGHT==200);
    assert(CeimGS_TickerBuildCrawl(crawl,chars+1u,1,1,3,960,600));
    assert(wcslen(crawl)==chars && wcsstr(crawl,L"INPUT: JOYSTICK")!=NULL);
    assert(wcsstr(crawl,L"3x SCALE - RESOLUTION 960x600")!=NULL);
    assert(wcsstr(crawl,L"MOVEMENT JOYSTICK: STICK / D-PAD")!=NULL);
    assert(wcsstr(crawl,L"JUMP - BUTTON 2")!=NULL);
    assert(wcsstr(crawl,L"ATTACK - BUTTON 1")!=NULL);
    assert(wcsstr(crawl,L"JUMP - BUTTON 1")==NULL);
    assert(wcsstr(crawl,L"ATTACK - BUTTON 2")==NULL);
    assert(CeimGS_TickerBuildCrawl(crawl,chars+1u,1,0,5,1600,1000));
    assert(wcsstr(crawl,L"KEYBOARD FALLBACK")!=NULL);
    assert(wcsstr(crawl,L"5x SCALE - RESOLUTION 1600x1000")!=NULL);
    assert(CeimGS_TickerBuildCrawl(crawl,chars+1u,0,0,10,3200,2000));
    assert(wcsstr(crawl,L"10x SCALE - RESOLUTION 3200x2000")!=NULL);
    assert(CeimGS_TickerBuildCrawl(crawl,chars+1u,0,0,0,100,62));
    assert(wcsstr(crawl,L"FIT - RESOLUTION 100x62")!=NULL);
    assert(!CeimGS_TickerBuildCrawl(crawl,chars,0,0,1,320,200));
    assert(CEIMGS_PAD_ATTACK==(1u<<0));
    assert(CEIMGS_PAD_JUMP==(1u<<1));
    assert(CEIMGS_PAD_START==(1u<<2));
    assert(CEIMGS_PAD_ESCAPE==(1u<<3));
    assert(CeimGS_PadPressed(0u,CEIMGS_PAD_START)==CEIMGS_PAD_START);
    assert(CeimGS_PadPressed(CEIMGS_PAD_START,CEIMGS_PAD_START)==0u);
    assert(CeimGS_PadPressed(0x80000000u,0u)==0u);
    assert(CeimGS_PadPressed(0u,0x80000000u)==0x80000000u);
    assert(CeimGS_PadCommand(CEIMGS_PAD_START,0,0,0,0,0)=='1');
    assert(CeimGS_PadCommand(CEIMGS_PAD_START,1,1,0,0,0)=='1');
    assert(CeimGS_PadCommand(CEIMGS_PAD_START,1,0,0,0,0)=='P');
    assert(CeimGS_PadCommand(CEIMGS_PAD_START,1,0,1,0,0)=='T');
    assert(CeimGS_PadCommand(CEIMGS_PAD_START,0,0,1,1,0)=='Y');
    assert(CeimGS_PadCommand(CEIMGS_PAD_ESCAPE|CEIMGS_PAD_START,1,0,1,0,0)==0x1Bu);
    assert(CeimGS_PadCommand(CEIMGS_PAD_START,0,0,0,0,1)==0u);
    assert(CeimGS_PadCommand(CEIMGS_PAD_ATTACK,1,0,0,0,0)==0u);
    test_bat_timing();
    test_bat_menu_resume();
    test_game_clock();
    test_presentation_clock();
    puts("PASS native caption, live labels, controller command edges and bat timing");
    return 0;
}
