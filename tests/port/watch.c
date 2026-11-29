/* A room's match's feed to the lobby (src/port/watch.c; docs/NETPLAY.md,
 * section 16): the inputs of a hashed frame wait for the frame's final
 * hash, so that the datagram the server takes them from carries it. A
 * frame's inputs are known a few frames before its host has run it, and
 * sent then they went without the hash, which no later datagram carried:
 * on a loaded PC the spectators held 3 of a match's 21 hashes to the
 * players' (2026-11-29, NETPLAY.md, section 14, "Under load"). At the
 * feed's end, and far past a hash that has not come, every frame known
 * goes. The server and the network are this file's: each datagram the
 * feed sends is read here. */
#include "common.h"
#include "port_host.h"
#include "port_net.h"
#include "port_replay.h"
#include "port_room.h"
#include "src/port/net.c"
#include "src/port/watch.c"
#include "runtime/runtime.h"

/* ---- what the feed reaches ---- */

/* The last input datagram the feed sent: its first frame, its count, and
 * the frames of the hashes it carried. */
static u32 g_test_first;
static u32 g_test_count;
static u32 g_test_hashes;
static u32 g_test_hash_frames[HASHES_A_DATAGRAM];
static u32 g_test_sends;

void port_RoomSend(const void *bytes, u32 count) {
    const u8 *in = bytes;
    s32 detail;
    u32 number;
    u32 i;

    if (port_NetReadHeader(in, (s32)count, &detail, &number) != KIND_FEED ||
        detail != PART_INPUTS) {
        return;
    }
    g_test_sends++;
    g_test_first = port_NetGetWord(in + FEED_BODY);
    g_test_count = (u32)(in[FEED_BODY + WORD_BYTES] |
                         (in[FEED_BODY + WORD_BYTES + 1] << BITS_PER_BYTE));
    g_test_hashes = in[FEED_BODY + WORD_BYTES + HALF_BYTES];
    for (i = 0; i < g_test_hashes && i < HASHES_A_DATAGRAM; i++) {
        g_test_hash_frames[i] =
            port_NetGetWord(in + FEED_INPUT_HASHES + i * HASH_BYTES);
    }
}

void *port_HostAllocate(u32 size) { return test_Alloc(size); }

void port_SessionSettings(u8 *out) {
    u32 i;

    for (i = 0; i < SETTINGS_BYTES; i++) {
        out[i] = 0;
    }
}

void port_ReplayServe(s32 on) { (void)on; }

s32 port_ReplayServedStart(const u8 **blob, u32 *size, u32 *frame, u32 *made) {
    *blob = NULL;
    *size = 0;
    *frame = 0;
    *made = 0;
    return FALSE;
}

void port_RoomWait(u32 wait_ms) { (void)wait_ms; }

void port_Log(const char *format, ...) { (void)format; }

u32 port_HostTicks(void) { return 0; }

/* ---- the feed ---- */

/* The feed's frames to `to` known, the server having every one before
 * `next`; and the datagrams that go now. */
static void test_Known(u32 to) {
    u16 pads[PADS] = {0, 0, 0, 0};

    while (g_feed.fed < to) {
        port_FeedFrame(g_feed.fed, pads);
    }
}

static void test_Send(u32 next) {
    g_feed.server_next = next;
    g_test_sends = 0;
    g_test_count = 0;
    g_test_hashes = 0;
    port_FeedInputs();
}

void test_Main(void) {
    PortRoomMatch match;
    u32 i;

    for (i = 0; i < sizeof(match); i++) {
        ((u8 *)&match)[i] = 0;
    }
    port_FeedBegin(&match);
    CHECK(g_feed.on);

    /* frames 0 to 33 known, frame 30's hash not yet: up to 29 go */
    test_Known(34);
    test_Send(0);
    CHECK_EQ(g_test_first, 0);
    CHECK_EQ(g_test_count, 30);
    CHECK_EQ(g_test_hashes, 0);
    /* nothing more before the hash, whatever the server has */
    test_Send(30);
    CHECK_EQ(g_test_sends, 0);

    /* the hash come: frame 30 on, the hash with it */
    port_FeedHash(30, 0x1122334455667788ULL);
    test_Send(30);
    CHECK_EQ(g_test_first, 30);
    CHECK_EQ(g_test_count, 4);
    CHECK_EQ(g_test_hashes, 1);
    CHECK_EQ(g_test_hash_frames[0], 30);

    /* far past a hash that does not come: every frame known goes */
    test_Known(60 + HASH_WAIT_FRAMES + 1);
    test_Send(34);
    CHECK(g_test_sends > 0);
    CHECK_EQ(g_test_first + g_test_count, g_feed.fed);

    /* a hash in the wait, then the feed's end: every frame known */
    port_FeedBegin(&match);
    test_Known(65);
    port_FeedHash(30, 1);
    test_Send(31);
    CHECK_EQ(g_test_first + g_test_count, 60);
    g_feed.ended = TRUE;
    test_Send(60);
    CHECK_EQ(g_test_first, 60);
    CHECK_EQ(g_test_count, 5);
}
