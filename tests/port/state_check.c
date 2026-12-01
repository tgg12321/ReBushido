/* A state from elsewhere held to what this program could have saved
 * (src/port/state_check.c; docs/NETPLAY.md, "A state from elsewhere"): a
 * snapshot made here of a stack, a stack pointer and the port's variables
 * is taken; one whose stack pointer, frame of the switch, return
 * addresses or pointers into the code or the stack are another's is
 * refused, and a thousand made by changing words of a good one at random
 * are each judged as the rules say, with nothing read outside it. The
 * code is a page of this file's own, at a low address as the program's is,
 * with a function's first instruction and a call in it. */
#include "common.h"
#include "port_fiber.h"
#include "port_host.h"
#include "port_platform.h"
#include "port_state.h"
#include "src/port/state_check.c"
#include "runtime/runtime.h"

#define TEST_CODE_ADDR 0x08200000U
#define TEST_CODE_BYTES 0x1000U
#define TEST_ENTRY 0x100U  /* a function begins (endbr) */
#define TEST_CALL 0x200U   /* a call rel32 ... */
#define TEST_RETURN 0x205U /* ... returns here */
#define TEST_NOWHERE 0x300U
#define TEST_RAM_BYTES 64
#define TEST_STACK_BYTES 256
#define TEST_DATA_BYTES 64
#define TEST_PIECES 5
#define TEST_ROUNDS 1000
#define TEST_WHY_BYTES 200

/* ---- what the check reaches ---- */

char g_port_core_text[1];
char g_port_core_text_end[1];
char g_port_link_data_end[1];
char g_port_link_bss_end[1];
/* this program's own variables, data and bss, all of them read */
static u8 g_test_own[2][64];
PortAddress g_port_fiber_fixed[PORT_FIBER_TIB_WORDS + 1];
s32 g_port_fiber_fixed_known;

static const char * const g_test_names[TEST_PIECES] = {
    "ram", "stack", "context", "data", "bss"};
static const u32 g_test_sizes[TEST_PIECES] = {
    TEST_RAM_BYTES, TEST_STACK_BYTES, sizeof(PortAddress), TEST_DATA_BYTES,
    TEST_DATA_BYTES};

s32 port_StatePieceCount(void) { return TEST_PIECES; }

void port_StateGetPiece(s32 piece, PortStatePiece *out) {
    u32 offset = 0;
    s32 i;

    for (i = 0; i < piece; i++) {
        offset += g_test_sizes[i];
    }
    out->name = g_test_names[piece];
    out->bytes = g_test_sizes[piece];
    out->offset = offset;
    /* the stack's place is the game's stack's top (only its address is
     * read); the others' are not read */
    if (piece == 1) {
        out->start =
            (u8 *)ADDR(PORT_STACK_ADDR + PORT_STACK_SIZE - TEST_STACK_BYTES);
    } else {
        out->start = piece >= 3 ? g_test_own[piece - 3] : NULL;
    }
}

void port_Log(const char *format, ...) { (void)format; }

u32 port_FormatText(char *out, u32 room, const char *format, PortArgs args) {
    u32 i;

    (void)args;
    for (i = 0; i + 1 < room && format[i] != 0; i++) {
        out[i] = format[i];
    }
    if (room > 0) {
        out[i] = 0;
    }
    return i;
}

s32 port_TextsEqual(const char *first, const char *second) {
    return test_StringsEqual(first, second);
}

/* ---- a snapshot ---- */

#define TEST_SNAPSHOT_BYTES                                                    \
    (TEST_RAM_BYTES + TEST_STACK_BYTES + sizeof(PortAddress) +                 \
     2 * TEST_DATA_BYTES)
#define TEST_STACK_AT TEST_RAM_BYTES
#define TEST_CONTEXT_AT (TEST_STACK_AT + TEST_STACK_BYTES)
#define TEST_DATA_AT (TEST_CONTEXT_AT + sizeof(PortAddress))
/* the stack pointer: this far below the top */
#define TEST_DEPTH 160

static u8 g_test_good[TEST_SNAPSHOT_BYTES];
static u8 g_test_try[TEST_SNAPSHOT_BYTES];
static u32 g_test_seed = 12345;

static u32 test_Random(void) {
    g_test_seed ^= g_test_seed << 13;
    g_test_seed ^= g_test_seed >> 17;
    g_test_seed ^= g_test_seed << 5;
    return g_test_seed;
}

static PortAddress test_Code(u32 at) {
    return (PortAddress)TEST_CODE_ADDR + at;
}

static PortAddress test_StackTop(void) {
    return (PortAddress)PORT_STACK_ADDR + PORT_STACK_SIZE;
}

static void test_PutAddress(u8 *at, PortAddress value) {
    u32 i;

    for (i = 0; i < sizeof(PortAddress); i++) {
        at[i] = (u8)(value >> (8 * i));
    }
}

static void test_PutWord(u8 *at, u32 value) {
    at[0] = (u8)value;
    at[1] = (u8)(value >> 8);
    at[2] = (u8)(value >> 16);
    at[3] = (u8)(value >> 24);
}

/* A snapshot as the program saves one: zero below the stack pointer, the
 * switch's frame, a return address and a pointer into the frames above
 * it; a function's address and a number among the variables; a packet's
 * tag that looks like a code address in the RAM. */
static void test_MakeGood(void) {
    PortAddress sp = test_StackTop() - TEST_DEPTH;
    u8 *frame = g_test_good + TEST_STACK_AT + (TEST_STACK_BYTES - TEST_DEPTH);
    u32 i;

    for (i = 0; i < TEST_SNAPSHOT_BYTES; i++) {
        g_test_good[i] = 0;
    }
    for (i = 0; i < PORT_FIBER_TIB_WORDS; i++) {
        test_PutAddress(frame + i * sizeof(PortAddress), g_port_fiber_fixed[i]);
    }
    test_PutAddress(frame + PORT_FIBER_WORDS * sizeof(PortAddress),
                    g_port_fiber_fixed[PORT_FIBER_TIB_WORDS]);
    /* above the frame: a return address, and a pointer into the frames */
    test_PutAddress(frame + (PORT_FIBER_WORDS + 2) * sizeof(PortAddress),
                    test_Code(TEST_RETURN));
    test_PutAddress(frame + (PORT_FIBER_WORDS + 3) * sizeof(PortAddress),
                    sp + 2 * sizeof(PortAddress));
    test_PutAddress(g_test_good + TEST_CONTEXT_AT, sp);
    test_PutWord(g_test_good + TEST_DATA_AT + 8, (u32)test_Code(TEST_ENTRY));
    test_PutWord(g_test_good + TEST_DATA_AT + 12, 0x12345678U);
    test_PutWord(g_test_good + 16, (u32)test_Code(TEST_NOWHERE + 1));
}

static s32 test_Check(const u8 *snapshot) {
    char why[TEST_WHY_BYTES];

    return port_StateCheckForeign(snapshot, why, sizeof(why));
}

static void test_Copy2(void) {
    test_Copy(g_test_try, g_test_good, TEST_SNAPSHOT_BYTES);
}

/* What the rules say of a word put at `at` of the good snapshot (a word
 * of the stack's frames, or of the variables), as the check is to judge
 * it, written here apart from it. */
static s32 test_Expected(u32 at, PortAddress value, s32 in_stack) {
    PortAddress sp = test_StackTop() - TEST_DEPTH;
    PortAddress text = (PortAddress)TEST_CODE_ADDR;
    u32 in_piece = (at - TEST_DATA_AT) % TEST_DATA_BYTES;

    if (value >= text && value < text + TEST_CODE_BYTES && !in_stack &&
        sizeof(PortAddress) == 8 &&
        (in_piece % 8 != 0 || g_test_try[at + 4] != 0 ||
         g_test_try[at + 5] != 0 || g_test_try[at + 6] != 0 ||
         g_test_try[at + 7] != 0)) {
        /* a number, on 64 bits: no whole pointer */
        return TRUE;
    }
    if (value >= text && value < text + TEST_CODE_BYTES) {
        return value == test_Code(TEST_ENTRY) ||
               (in_stack && value == test_Code(TEST_RETURN));
    }
    if (value >= (PortAddress)PORT_STACK_ADDR &&
        value < (PortAddress)PORT_STACK_ADDR + PORT_STACK_SIZE) {
        return in_stack && value >= sp && value <= test_StackTop();
    }
    (void)at;
    return TRUE;
}

void test_Main(void) {
    u8 *code = test_AllocAt(TEST_CODE_ADDR, TEST_CODE_BYTES);
    PortAddress sp = test_StackTop() - TEST_DEPTH;
    u32 frame_at = TEST_STACK_AT + (TEST_STACK_BYTES - TEST_DEPTH);
    u32 frames_at = frame_at + (PORT_FIBER_WORDS + 1) * sizeof(PortAddress);
    u32 round;
    u32 i;

    /* the code: filler, a function's start, a call */
    for (i = 0; i < TEST_CODE_BYTES; i++) {
        code[i] = 0xCC;
    }
    code[TEST_ENTRY] = ENDBR_0;
    code[TEST_ENTRY + 1] = ENDBR_1;
    code[TEST_ENTRY + 2] = ENDBR_2;
    code[TEST_ENTRY + 3] = ENDBR_3;
    code[TEST_CALL] = 0xE8;
    g_check_image.text = (PortAddress)TEST_CODE_ADDR;
    g_check_image.text_end = (PortAddress)TEST_CODE_ADDR + TEST_CODE_BYTES;
    g_check_image.data_end = (PortAddress)g_test_own[0] + TEST_DATA_BYTES;
    g_check_image.bss_end = (PortAddress)g_test_own[1] + TEST_DATA_BYTES;
    for (i = 0; i < PORT_FIBER_TIB_WORDS; i++) {
        g_port_fiber_fixed[i] = 0x1000 + i;
    }
    g_port_fiber_fixed[PORT_FIBER_TIB_WORDS] = test_Code(TEST_RETURN);
    test_MakeGood();

    /* the game not yet run here: nothing to hold it to */
    CHECK(!test_Check(g_test_good));
    g_port_fiber_fixed_known = TRUE;
    CHECK(test_Check(g_test_good));

    /* the stack pointer: below the stack, above it, off a word, without
     * room for the frame */
    test_Copy2();
    test_PutAddress(g_test_try + TEST_CONTEXT_AT, sp - TEST_STACK_BYTES);
    CHECK(!test_Check(g_test_try));
    test_PutAddress(g_test_try + TEST_CONTEXT_AT, test_StackTop() + 16);
    CHECK(!test_Check(g_test_try));
    test_PutAddress(g_test_try + TEST_CONTEXT_AT, sp + 1);
    CHECK(!test_Check(g_test_try));
    test_PutAddress(g_test_try + TEST_CONTEXT_AT, test_StackTop() - 8);
    CHECK(!test_Check(g_test_try));
    /* a byte below the pointer */
    test_Copy2();
    g_test_try[frame_at - 1] = 1;
    CHECK(!test_Check(g_test_try));
    /* the switch returns elsewhere, or to a function's start */
    test_Copy2();
    test_PutAddress(
        g_test_try + frame_at + PORT_FIBER_WORDS * sizeof(PortAddress),
        test_Code(TEST_ENTRY));
    CHECK(!test_Check(g_test_try));
#if PORT_FIBER_TIB_WORDS > 0
    /* the thread's record another's */
    test_Copy2();
    test_PutAddress(g_test_try + frame_at, 0x7777);
    CHECK(!test_Check(g_test_try));
#endif
    /* a frame's return address into the middle of the code */
    test_Copy2();
    test_PutAddress(g_test_try + frames_at, test_Code(TEST_NOWHERE));
    CHECK(!test_Check(g_test_try));
    /* ... a function's start there is one (a function pointer kept) */
    test_PutAddress(g_test_try + frames_at, test_Code(TEST_ENTRY));
    CHECK(test_Check(g_test_try));
    /* a variable that points into the middle of the code, or at a return */
    test_Copy2();
    test_PutWord(g_test_try + TEST_DATA_AT + 24, (u32)test_Code(TEST_NOWHERE));
    CHECK(!test_Check(g_test_try));
    test_PutWord(g_test_try + TEST_DATA_AT + 24, (u32)test_Code(TEST_RETURN));
    CHECK(!test_Check(g_test_try));
    /* ... on 64 bits, not a word that is no whole pointer: off the
     * pointers' alignment, or with a high half (the game's packed
     * numbers) */
    test_Copy2();
    test_PutWord(g_test_try + TEST_DATA_AT + 20, (u32)test_Code(TEST_NOWHERE));
    CHECK(test_Check(g_test_try) == (sizeof(PortAddress) == 8));
    test_Copy2();
    test_PutWord(g_test_try + TEST_DATA_AT + 24, (u32)test_Code(TEST_NOWHERE));
    test_PutWord(g_test_try + TEST_DATA_AT + 28, 0x01BE);
    CHECK(test_Check(g_test_try) == (sizeof(PortAddress) == 8));
    /* ... but one this program holds there itself is its own (a table of
     * numbers that look like addresses) */
    test_Copy2();
    test_PutWord(g_test_try + TEST_DATA_AT + 24, (u32)test_Code(TEST_RETURN));
    test_PutWord(g_test_own[0] + 24, (u32)test_Code(TEST_RETURN));
    CHECK(test_Check(g_test_try));
    test_PutWord(g_test_own[0] + 24, 0);
    /* ... one of the bss into the game's stack */
    test_Copy2();
    test_PutWord(g_test_try + TEST_DATA_AT + TEST_DATA_BYTES + 4, (u32)sp);
    CHECK(!test_Check(g_test_try));
    /* ... the stack's own pointer below the live frames */
    test_Copy2();
    test_PutAddress(g_test_try + frames_at, sp - 64);
    CHECK(!test_Check(g_test_try));
    /* the RAM is not read for addresses: a packet's tag that looks like
     * one is the game's */
    test_Copy2();
    test_PutWord(g_test_try + 20, (u32)test_Code(TEST_NOWHERE));
    CHECK(test_Check(g_test_try));

    /* words of the frames and the variables changed at random: each
     * judged as the rules say */
    for (round = 0; round < TEST_ROUNDS; round++) {
        u32 kind = test_Random() % 4;
        s32 in_stack = test_Random() % 2;
        PortAddress value;
        u32 at;
        s32 want;

        if (kind == 0) {
            value = test_Code(test_Random() % TEST_CODE_BYTES);
        } else if (kind == 1) {
            value = test_Code(test_Random() % 2 ? TEST_ENTRY : TEST_RETURN);
        } else if (kind == 2) {
            value =
                (PortAddress)PORT_STACK_ADDR + test_Random() % PORT_STACK_SIZE;
        } else {
            value = test_Random();
        }
        test_Copy2();
        if (in_stack) {
            at = frames_at + (test_Random() %
                              ((TEST_STACK_AT + TEST_STACK_BYTES - frames_at) /
                               sizeof(PortAddress))) *
                                 sizeof(PortAddress);
            test_PutAddress(g_test_try + at, value);
        } else {
            at = TEST_DATA_AT + (test_Random() % (2 * TEST_DATA_BYTES / 4)) * 4;
            value = (u32)value;
            test_PutWord(g_test_try + at, (u32)value);
        }
        want = test_Expected(at, value, in_stack);
        if (test_Check(g_test_try) != want) {
            test_Print("round %u: word at %u, 0x%X, %s: the check says %d\n",
                       round, at, (u32)value, in_stack ? "stack" : "data",
                       !want);
            CHECK(FALSE);
        }
    }
    CHECK(TRUE);
}
