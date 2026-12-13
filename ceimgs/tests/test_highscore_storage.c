/*
 CeimGS - High-score storage regression tests

 Exercise native score import, persistence and host file service behavior.
 See LEGAL.md for copyright and licensing information.
*/

#ifdef NDEBUG
#undef NDEBUG /* Assertions execute the test actions in Release builds too. */
#endif
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"

typedef struct Store {
    uint8_t bytes[RAST_HIGHSCORE_TOTAL_BYTES];
    size_t size;
    unsigned reads, writes;
    int present, denyWrite;
} Store;

static int read_score(const char *path, uint8_t *out, size_t cap,
                      size_t *size, void *user)
{
    Store *store = user;
    ++store->reads;
    assert(strcmp(path, CEIMGS_HIGHSCORE_PATH) == 0);
    if (!store->present) return 0;
    *size=store->size;
    if(store->size > cap)return 0;
    memcpy(out, store->bytes, store->size);
    *size = store->size;
    return 1;
}
static int write_score(const char *path, const uint8_t *data,
                       size_t size, void *user)
{
    Store *store = user;
    ++store->writes;
    assert(strcmp(path, CEIMGS_HIGHSCORE_PATH) == 0);
    if (store->denyWrite || size > sizeof(store->bytes)) return 0;
    memcpy(store->bytes, data, size);
    store->size = size;
    store->present = 1;
    return 1;
}
int main(void)
{
    Store store = {{0}, 0u, 0u, 0u, 0, 0};
    RastanHighScoreBlock block, restored, before;
    CeimGSGame *game = calloc(1u, sizeof(*game));
    RastanHighScoreEntryView entry;
    assert(game != NULL);
    Rastan_HighScoreInitCommercialDefaults(&block);
    before = block;
    assert(CeimGS_HighScoreTryLoad(&block, read_score, &store) ==
           CEIMGS_HIGHSCORE_ABSENT);
    assert(memcmp(&block, &before, sizeof(block)) == 0);
    assert(CeimGS_HighScoreSave(&block, write_score, &store));
    assert(store.size == RAST_HIGHSCORE_TOTAL_BYTES);
    assert(store.bytes[RAST_HIGHSCORE_CHECKSUM_OFFSET] == 0xF2u);
    assert(Rastan_HighScoreXor(store.bytes, store.size) == 0u);
    assert(Rastan_HighScoreInsert(&block, 8u, 999u) == 0);
    assert(CeimGS_HighScoreSave(&block, write_score, &store));
    Rastan_HighScoreInitCommercialDefaults(&restored);
    assert(CeimGS_HighScoreTryLoad(&restored, read_score, &store) ==
           CEIMGS_HIGHSCORE_IMPORTED);
    assert(Rastan_HighScoreReadEntry(&restored, 0u, &entry));
    assert(entry.sectionIndex == 8u && entry.score == 999u);
    assert(Rastan_HighScoreReadEntry(&restored, 1u, &entry));
    assert(entry.score == 732u);
    before = restored;
    store.bytes[15] ^= 1u;
    assert(CeimGS_HighScoreTryLoad(&restored, read_score, &store) ==
           CEIMGS_HIGHSCORE_INVALID);
    assert(memcmp(&restored, &before, sizeof(restored)) == 0);
    store.bytes[15] ^= 1u;

    /* A file claiming a short XOR-valid prefix is not the 101-byte file.
     * Keep the low-level retail importer unchanged; validate its host input. */
    {
        Store malformed=store;
        malformed.bytes[0]=3u;malformed.bytes[1]=0u;malformed.bytes[2]=3u;
        assert(CeimGS_HighScoreTryLoad(&restored,read_score,&malformed)==CEIMGS_HIGHSCORE_INVALID);
        assert(memcmp(&restored,&before,sizeof(restored))==0);
    }

    {
        Store malformed=store;
        const size_t lengths[]={0u,100u,102u};
        for(unsigned i=0u;i<sizeof(lengths)/sizeof(lengths[0]);++i) {
            malformed.size=lengths[i];
            assert(CeimGS_HighScoreTryLoad(&restored,read_score,&malformed)==CEIMGS_HIGHSCORE_INVALID);
            assert(memcmp(&restored,&before,sizeof(restored))==0);
        }
    }

    /* A failed write is visible to the host and never destroys the in-memory
     * leaderboard. Startup/quit do not write scores; only editor commit does. */
    game->initialized = 1u;
    game->highScores = restored;
    CeimGS_GameSetHighScoreWriter(game, write_score, &store);
    store.denyWrite = 1;
    assert(!CeimGS_GameSaveHighScores(game));
    assert(game->highScoreWriteFailed == 1u);
    assert(memcmp(&game->highScores, &before, sizeof(before)) == 0);
    store.denyWrite = 0;
    game->highScoreWriteFailed = 0u;
    assert(CeimGS_GameSaveHighScores(game));
    assert(store.writes == 4u);
    assert(!game->highScoreWriteFailed);
    assert(Rastan_HighScoreXor(store.bytes, store.size) == 0u);
    /* Exercise the actual production editor-to-save route, not only the
     * serializer: a typed character must not write before Enter, and the
     * original editor timeout must also write exactly once. */
    {
        CeimGSResources *resources = calloc(1u,sizeof(*resources));
        unsigned initialWrites = store.writes;
        assert(resources != NULL);
        game->resources = resources;
        game->frontend.inputDeviceOffset = RAST_FRONTEND_INPUT_KEYBOARD;
        game->attract.scene = RASTAN_ATTRACT_NAME_ENTRY;
        assert(Rastan_HighScoreEditorInit12A6(&game->attract.editor,0u));
        assert(CeimGS_AttractKey(game,0xC1u)); /* A */
        assert(store.writes == initialWrites);
        assert(CeimGS_AttractKey(game,0x8Du)); /* Return */
        assert(store.writes == initialWrites+1u);
        assert(game->attract.scene == RASTAN_ATTRACT_TITLE);
        assert(store.bytes[4u+5u] == 1u);
        assert(store.bytes[4u+6u] == 0xC1u);
        assert(Rastan_HighScoreXor(store.bytes,store.size) == 0u);

        game->attract.scene = RASTAN_ATTRACT_NAME_ENTRY;
        assert(Rastan_HighScoreEditorInit12A6(&game->attract.editor,0u));
        game->attract.editor.inactivityCounter =
            (uint16_t)(RASTAN_HIGHSCORE_EDITOR_TIMEOUT-
                       RASTAN_HIGHSCORE_EDITOR_TICK);
        assert(CeimGS_AttractTick(game,17u)); /* one 60-Hz editor step */
        assert(store.writes == initialWrites+2u);
        assert(game->attract.scene == RASTAN_ATTRACT_TITLE);
        assert(store.bytes[4u+5u] == 0u);
        /* Both manual and timeout commits append the same reserved byte,
         * and the existing serializer/checksum round-trip is unchanged. */
        game->attract.scene=RASTAN_ATTRACT_NAME_ENTRY;
        game->attract.finishedEnhanced=1u;
        assert(Rastan_HighScoreEditorInit12A6(&game->attract.editor,0u));
        for(unsigned i=0u;i<10u;++i)assert(CeimGS_AttractKey(game,0xC1u));
        assert(game->attract.editor.typedCount==9u);
        assert(CeimGS_AttractKey(game,0x8Du));
        assert(store.bytes[4u+5u]==10u && store.bytes[4u+15u]==CEIMGS_HIGHSCORE_ENHANCED_MARK);
        assert(CeimGS_HighScoreTryLoad(&restored,read_score,&store)==CEIMGS_HIGHSCORE_IMPORTED);
        assert(Rastan_HighScoreReadEntry(&restored,0u,&entry));
        assert(entry.nameLength==10u && entry.name[9]==CEIMGS_HIGHSCORE_ENHANCED_MARK);
        assert(Rastan_HighScoreXor(store.bytes,store.size)==0u);
        game->attract.scene=RASTAN_ATTRACT_NAME_ENTRY;
        game->attract.finishedEnhanced=1u;
        assert(Rastan_HighScoreEditorInit12A6(&game->attract.editor,0u));
        assert(CeimGS_AttractKey(game,0xC2u));
        game->attract.editor.inactivityCounter=
            (uint16_t)(RASTAN_HIGHSCORE_EDITOR_TIMEOUT-RASTAN_HIGHSCORE_EDITOR_TICK);
        assert(CeimGS_AttractTick(game,17u));
        assert(store.bytes[4u+5u]==2u && store.bytes[4u+7u]==CEIMGS_HIGHSCORE_ENHANCED_MARK);
        assert(Rastan_HighScoreXor(store.bytes,store.size)==0u);
        free(resources);
        game->resources = NULL;
    }
    free(game);
    puts("PASS production high-score persistence, byte format, fallback and write failure");
    return 0;
}

