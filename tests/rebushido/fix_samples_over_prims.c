/* A sound bank's samples moved down the sound chip's memory (snd.c,
 * RB_FIX_SAMPLES_OVER_PRIMS): by way of a scratch that ends short of the
 * frame's primitives, and to where the original's move puts them. */
#include "src/main/snd.c"
#include "src/rebushido/settings.c"
#include "runtime/runtime.h"

/* Gengoro's story with the katana, after the last henchman under the lost
 * bridge: the stage's bank, 108,000 bytes, moved from 0x31300 to 0x154A0 of
 * the chip's memory by way of the end of the weapons' file in the staging
 * area (docs/REBUSHIDO.md, "The fixes"). */
#define TEST_SCRATCH 0x801BE75C
#define TEST_SIZE 108000
#define TEST_SRC 0x31300
#define TEST_DEST 0x154A0
#define TEST_ID SND_VAB_STAGE
/* the bytes of the primitives' buffer watched, from its start: past what
 * the original's move reaches (0x53C) */
#define TEST_WATCHED 0x1000
#define TEST_UNTOUCHED 0xA5

/* The chip's memory, its transfers and what a move touches of Sony's
 * libraries, stood in for. */
#define TEST_SPU_SIZE 0x80000
static u8 *g_test_spu;
static s32 g_test_spu_at;
static s32 g_test_reads;
static u32 g_test_scratch_end; /* the highest byte a read wrote, and 1 */

void SsUtAllKeyOff(s16 mode) {}

void SsVabClose(s16 vabid) {}

s16 SsVabFakeHead(u8 *addr, s16 vabid, u32 sbaddr) { return vabid; }

s16 SsVabFakeBody(s16 vabid) { return vabid; }

s32 SpuSetTransferStartAddr(s32 addr) {
    g_test_spu_at = addr;
    return addr;
}

s32 SpuRead(s32 addr, s32 size) {
    test_Copy((u8 *)ADDR(addr), g_test_spu + g_test_spu_at, (unsigned)size);
    g_test_reads++;
    if ((u32)addr + (u32)size > g_test_scratch_end) {
        g_test_scratch_end = (u32)addr + (u32)size;
    }
    return size;
}

s32 SpuWrite(s32 addr, s32 size) {
    test_Copy(g_test_spu + g_test_spu_at, (u8 *)ADDR(addr), (unsigned)size);
    return size;
}

s32 SpuIsTransferCompleted(s32 flag) { return 1; }

/* Moves the bank with the setting `bugfixes`; checks that its samples end
 * up where the original's move puts them and returns how many pieces it
 * took. */
static s32 test_Move(s32 bugfixes) {
    static SoundVab vab;
    u8 *prims = (u8 *)ADDR(SYS_PRIM_BUFFER_0);
    s32 i;
    s32 end;

    for (i = 0; i < TEST_SPU_SIZE; i++) {
        g_test_spu[i] = (u8)(i * 7 + (i >> 9));
    }
    for (i = 0; i < TEST_WATCHED; i++) {
        prims[i] = TEST_UNTOUCHED;
    }
    vab.vab_body_size = TEST_SIZE;
    g_snd_vabs[TEST_ID] = &vab;
    g_rb_settings.bugfixes = bugfixes;
    g_test_reads = 0;
    g_test_scratch_end = 0;

    end = snd_MoveVabSamples(TEST_SCRATCH, TEST_ID, TEST_DEST, TEST_SRC);
    CHECK_EQ(end, TEST_DEST + TEST_SIZE);
    CHECK_EQ(g_snd_vab_spu_addrs[TEST_ID], TEST_DEST);
    /* the move is down, and the pieces go up from its start: each one's
     * samples are read before anything is written over them */
    for (i = 0; i < TEST_SIZE; i++) {
        s32 at = TEST_SRC + i;

        if (g_test_spu[TEST_DEST + i] != (u8)(at * 7 + (at >> 9))) {
            break;
        }
    }
    CHECK_EQ(i, TEST_SIZE);
    return g_test_reads;
}

void test_Main(void) {
    u8 *prims;
    s32 i;

    CHECK_EQ(RB_FIX_SAMPLES_OVER_PRIMS, 1);
    g_test_spu = test_Alloc(TEST_SPU_SIZE);
    /* the staging area from the scratch up, and the primitives' buffer */
    test_AllocAt(TEST_SCRATCH & ~0xFFF,
                 SYS_PRIM_BUFFER_0 + TEST_WATCHED - (TEST_SCRATCH & ~0xFFF));
    prims = (u8 *)ADDR(SYS_PRIM_BUFFER_0);

    /* What the original's single move would do: 0x53C bytes past the
     * scratch's room. */
    CHECK_EQ(TEST_SCRATCH + TEST_SIZE - SYS_PRIM_BUFFER_0, 0x53C);
    CHECK_EQ(snd_MovePiece(TEST_SCRATCH, TEST_SIZE, TEST_DEST, TEST_SRC),
             (SYS_PRIM_BUFFER_0 - TEST_SCRATCH) & ~SND_MOVE_ALIGN_MASK);
    /* where the samples fit below the primitives, or the move is up the
     * chip's memory, it is one piece */
    CHECK_EQ(
        snd_MovePiece(TEST_SCRATCH, 0x1A000, TEST_DEST, TEST_SRC), 0x1A000);
    CHECK_EQ(
        snd_MovePiece(TEST_SCRATCH, TEST_SIZE, TEST_SRC, TEST_DEST), TEST_SIZE);
    CHECK_EQ(snd_MovePiece(SYS_PRIM_BUFFER_0, TEST_SIZE, TEST_DEST, TEST_SRC),
             TEST_SIZE);

    /* With Bugfixes on: two pieces, none reaching the primitives, and the
     * chip's memory as the original's move leaves it. */
    CHECK_EQ(test_Move(TRUE), 2);
    CHECK(g_test_scratch_end <= SYS_PRIM_BUFFER_0);
    for (i = 0; i < TEST_WATCHED && prims[i] == TEST_UNTOUCHED; i++) {
    }
    CHECK_EQ(i, TEST_WATCHED);

    /* With it off: on the PlayStation the original's one move, run into
     * the primitives; the native port moves in pieces whatever the
     * setting. */
#if RB_PORT
    CHECK_EQ(test_Move(FALSE), 2);
    CHECK(g_test_scratch_end <= SYS_PRIM_BUFFER_0);
#else
    CHECK_EQ(test_Move(FALSE), 1);
    CHECK_EQ(g_test_scratch_end, TEST_SCRATCH + TEST_SIZE);
    CHECK(prims[0x53B] != TEST_UNTOUCHED || prims[0x53A] != TEST_UNTOUCHED);
    CHECK_EQ(prims[0x53C], TEST_UNTOUCHED);
#endif
}
