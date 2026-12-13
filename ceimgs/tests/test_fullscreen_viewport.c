/*
 CeimGS - Viewport regression tests

 Verify aspect-preserving fullscreen placement and windowed scaling.
 See LEGAL.md for copyright and licensing information.
*/

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include "fullscreen_viewport.h"

static void fit(int screenWidth, int screenHeight, int x, int y,
                int width, int height)
{
    CeimGSFullscreenViewport actual =
        CeimGS_FullscreenViewport(screenWidth, screenHeight);
    assert(actual.x == x);
    assert(actual.y == y);
    assert(actual.width == width);
    assert(actual.height == height);
}

static void windowed(int clientWidth, int clientHeight, int x, int y,
                     int width, int height)
{
    CeimGSFullscreenViewport actual =
        CeimGS_WindowedViewport(clientWidth, clientHeight);
    assert(actual.x == x);
    assert(actual.y == y);
    assert(actual.width == width);
    assert(actual.height == height);
}

static void selected(int clientWidth,int clientHeight,unsigned preference,
                     int x,int y,int width,int height)
{
    CeimGSFullscreenViewport actual=CeimGS_ScaledViewport(clientWidth,clientHeight,preference);
    assert(actual.x==x && actual.y==y && actual.width==width && actual.height==height);
}

int main(void)
{
    /* The same preference applies to restored, maximized and fullscreen.
     * A smaller client temporarily clamps the display, not the preference. */
    selected(640,400,2u,0,0,640,400);
    selected(1920,1000,2u,640,300,640,400);
    selected(1920,1080,2u,640,340,640,400);
    selected(1920,1080,1u,800,440,320,200);
    selected(1920,1080,5u,160,40,1600,1000);
    selected(3840,2160,10u,320,80,3200,2000);
    selected(1920,1080,10u,160,40,1600,1000);
    selected(1280,720,10u,160,60,960,600);
    selected(3840,2160,10u,320,80,3200,2000);
    selected(641,401,2u,0,0,640,400);
    selected(100,100,10u,0,19,100,62);
    selected(0,200,2u,0,0,0,0);
    assert(CeimGS_EffectiveScale(0u,1920,1080)==1);
    assert(CeimGS_EffectiveScale(UINT_MAX,1920,1080)==5);
    assert(CeimGS_EffectiveScale(3u,319,200)==0);
    assert(CeimGS_WindowedStepScale(CeimGS_EffectiveScale(3u,1920,1080),5,1)==4);
    assert(CeimGS_WindowedStepScale(CeimGS_EffectiveScale(3u,1920,1080),5,0)==2);
    fit(320, 200, 0, 0, 320, 200);
    fit(640, 400, 0, 0, 640, 400);
    fit(1920, 1080, 96, 0, 1728, 1080);
    fit(1280, 720, 64, 0, 1152, 720);
    fit(1024, 768, 0, 64, 1024, 640);
    fit(100, 100, 0, 19, 100, 62);
    fit(0, 1080, 0, 0, 0, 0);
    fit(1920, 0, 0, 0, 0, 0);
    windowed(320, 200, 0, 0, 320, 200);
    windowed(640, 400, 0, 0, 640, 400);
    windowed(1280, 800, 0, 0, 1280, 800);
    windowed(960, 600, 0, 0, 960, 600);
    windowed(1600, 1000, 0, 0, 1600, 1000);
    windowed(1920, 1080, 160, 40, 1600, 1000);
    windowed(1280, 720, 160, 60, 960, 600);
    windowed(641, 401, 0, 0, 640, 400);
    windowed(100, 100, 0, 19, 100, 62);
    windowed(0, 200, 0, 0, 0, 0);
    assert(CeimGS_WindowedFitScale(1279, 800) == 3);
    assert(CeimGS_WindowedFitScale(1280, 799) == 3);
    assert(CeimGS_WindowedFitScale(1599, 1000) == 4);
    assert(CeimGS_WindowedFitScale(1600, 999) == 4);
    assert(CeimGS_WindowedFitScale(INT_MAX, INT_MAX) == INT_MAX/320);
    assert(CeimGS_WindowedFitScale(3840,2160)==10);
    assert(CeimGS_WindowedFitScale(7680,4320)==21);
    windowed(3840,2160,320,80,3200,2000);
    assert(CeimGS_WindowedStepScale(1,10,0)==1);
    assert(CeimGS_WindowedStepScale(5,10,1)==6);
    assert(CeimGS_WindowedStepScale(10,10,1)==10);
    assert(CeimGS_WindowedStepScale(10,10,0)==9);
    assert(CeimGS_WindowedStepScale(12,6,1)==6);
    assert(CeimGS_WindowedSnapScale(3200,2000,10,CEIMGS_SIZE_BOTH)==10);
    assert(CeimGS_WindowedFitScale(320, 199) == 0);
    assert(CeimGS_WindowedSnapScale(479, 999, 4, CEIMGS_SIZE_WIDTH) == 1);
    assert(CeimGS_WindowedSnapScale(480, 1, 4, CEIMGS_SIZE_WIDTH) == 2);
    assert(CeimGS_WindowedSnapScale(799, 999, 5, CEIMGS_SIZE_WIDTH) == 2);
    assert(CeimGS_WindowedSnapScale(800, 1, 5, CEIMGS_SIZE_WIDTH) == 3);
    assert(CeimGS_WindowedSnapScale(1119, 999, 5, CEIMGS_SIZE_WIDTH) == 3);
    assert(CeimGS_WindowedSnapScale(1120, 1, 5, CEIMGS_SIZE_WIDTH) == 4);
    assert(CeimGS_WindowedSnapScale(1440, 1, 5, CEIMGS_SIZE_WIDTH) == 5);
    assert(CeimGS_WindowedSnapScale(1600, 1000, 3, CEIMGS_SIZE_BOTH) == 3);
    assert(CeimGS_WindowedSnapScale(999, 299, 4, CEIMGS_SIZE_HEIGHT) == 1);
    assert(CeimGS_WindowedSnapScale(1, 300, 4, CEIMGS_SIZE_HEIGHT) == 2);
    assert(CeimGS_WindowedSnapScale(999, 499, 5, CEIMGS_SIZE_HEIGHT) == 2);
    assert(CeimGS_WindowedSnapScale(1, 500, 5, CEIMGS_SIZE_HEIGHT) == 3);
    assert(CeimGS_WindowedSnapScale(1, 700, 5, CEIMGS_SIZE_HEIGHT) == 4);
    assert(CeimGS_WindowedSnapScale(1, 900, 5, CEIMGS_SIZE_HEIGHT) == 5);
    assert(CeimGS_WindowedSnapScale(480, 299, 4, CEIMGS_SIZE_BOTH) == 1);
    assert(CeimGS_WindowedSnapScale(480, 300, 4, CEIMGS_SIZE_BOTH) == 2);
    assert(CeimGS_WindowedSnapScale(800, 499, 5, CEIMGS_SIZE_BOTH) == 2);
    assert(CeimGS_WindowedSnapScale(800, 500, 5, CEIMGS_SIZE_BOTH) == 3);
    assert(CeimGS_WindowedSnapScale(1120, 700, 5, CEIMGS_SIZE_BOTH) == 4);
    assert(CeimGS_WindowedSnapScale(1440, 900, 5, CEIMGS_SIZE_BOTH) == 5);
    assert(CeimGS_WindowedSnapScale(INT_MAX, INT_MAX, 2, CEIMGS_SIZE_BOTH) == 2);
    assert(CeimGS_WindowedSnapScale(1280, 800, 1, CEIMGS_SIZE_BOTH) == 1);
    assert(CeimGS_WindowedSnapScale(0, 0, 0, CEIMGS_SIZE_BOTH) == 1);
    puts("PASS fullscreen aspect fit and discrete windowed scaling");
    return 0;
}
