/* A state from elsewhere held to what this program could have saved,
 * before it is put in (port_state.h, port_StateCheckForeign; docs/
 * NETPLAY.md, "A state from elsewhere").
 *
 * A snapshot is the game's memory, its variables, its stack and its stack
 * pointer: put in, the switch of stacks returns off the stack it holds,
 * and the game reads and writes through the addresses its memory holds.
 * One made by somebody else could therefore make this program run what
 * he likes. A state from a replay's file this program did not write is
 * never put in (the replay is played from power on instead: replay.c);
 * a resync's and a spectator's start, which cannot be had otherwise, are
 * held here first, and refused where any of this is not so:
 *
 *   - the stack pointer is within the stack the snapshot holds, on a
 *     word, with room for the switch's frame above it, and every byte
 *     below it is 0 (port_StateClearDeadStack clears them);
 *   - the switch's frame is this program's: it returns where every
 *     switch out of the game returns, and on Windows the thread's record
 *     in it is the game's stack's own (fiber.c, g_port_fiber_fixed);
 *   - every word of the stack above it that is an address in the core's
 *     code is one a call returns to, or the start of a function;
 *   - every word of the port's variables that may hold a pointer (not the
 *     bulk's nor the run's) that is an address in the core's code, and is
 *     not what this program itself holds there, is the start of a
 *     function (the core is compiled with -fcf-protection=branch, so each
 *     begins with the instruction that says so); on 64 bits only a whole
 *     aligned 64-bit word with a zero high half is such an address, as
 *     every pointer of the program's is: a 32-bit word that is not (the
 *     game's packed halves, positions and counts) is a number;
 *   - no word outside the stack is an address in the game's stack, where
 *     the game could be led to write over a return address.
 *
 * What the memory holds is not checked otherwise: the game's RAM holds the
 * GPU's packets, whose tags look like addresses of the program's own, and
 * the stack the port's own pointers to its variables outside the state,
 * so no range of the program's memory can be refused as an address.
 *
 * The checks are of addresses alone: a number that happens to be one is
 * refused too, and the state with it (the session then ends on the
 * desync, or the spectator waits for the next start, as before there were
 * either). What they cannot hold is the game's own code run on memory
 * made to lead it astray: they make the attack a matter of the game's
 * logic and not of a return address. */
#include "common.h"
#include "port_fiber.h"
#include "port_host.h"
#include "bb2.h"

#define CHECK_WORD_BYTES 4
#define CHECK_BYTE_BITS 8
#define CHECK_NAMED_MAX 3
/* Smaller numbers are none of the program's addresses: skipped at once. */
#define CHECK_SMALL 0x00100000U
/* The instructions a function begins with under -fcf-protection: endbr64,
 * endbr32. */
#define ENDBR_BYTES 4
#define ENDBR_0 0xF3
#define ENDBR_1 0x0F
#define ENDBR_2 0x1E
#if defined(__x86_64__)
#define ENDBR_3 0xFA
#else
#define ENDBR_3 0xFB
#endif
/* The longest call instruction looked for before a return address. */
#define CALL_BYTES_MOST 7

typedef enum {
    WORD_GOOD,
    WORD_CODE, /* in the core's code, and not where a function begins */
    WORD_STACK /* in the game's stack, from outside its live frames */
} CheckWord;

static const char * const g_check_word_names[] = {
    "", "an address in the code that no function begins at",
    "an address in the game's stack"};

/* What the check found, for the reason given and the log. */
typedef struct {
    u32 bad;
    const char *piece;
    u32 offset;
    u32 value;
    CheckWord kind;
} CheckFound;

/* The core's code, as the check sees it: from the link's marks, once. */
typedef struct {
    PortAddress text;
    PortAddress text_end;
    /* the ends of the variables that may hold pointers */
    PortAddress data_end;
    PortAddress bss_end;
} CheckImage;

static CheckImage g_check_image;
/* (a variable, so that a loop over none is not a comparison with 0) */
static const s32 g_port_fiber_tib_words = PORT_FIBER_TIB_WORDS;

static void port_CheckWhy(char *why, u32 room, const char *format, ...) {
    PortArgs args;

    PORT_ARGS_START(args, format);
    port_FormatText(why, room, format, args);
    PORT_ARGS_END(args);
}

static void port_CheckFindImage(void) {
    if (g_check_image.text != 0) {
        /* (a host test's code, given before) */
        return;
    }
    g_check_image.text = (PortAddress)g_port_core_text;
    g_check_image.text_end = (PortAddress)g_port_core_text_end;
    g_check_image.data_end = (PortAddress)g_port_link_data_end;
    g_check_image.bss_end = (PortAddress)g_port_link_bss_end;
}

/* `at` begins a function: the instruction -fcf-protection puts there. */
static s32 port_CheckIsEntry(PortAddress at) {
    const u8 *code = (const u8 *)at;

    if (at < g_check_image.text || at + ENDBR_BYTES > g_check_image.text_end) {
        return FALSE;
    }
    return code[0] == ENDBR_0 && code[1] == ENDBR_1 && code[2] == ENDBR_2 &&
           code[3] == ENDBR_3;
}

/* `at` follows a call: one of the forms of the instruction ends there. */
static s32 port_CheckIsReturn(PortAddress at) {
    const u8 *before = (const u8 *)at;

    if (at < g_check_image.text + CALL_BYTES_MOST ||
        at > g_check_image.text_end) {
        return FALSE;
    }
    /* call rel32 */
    if (before[-5] == 0xE8) {
        return TRUE;
    }
    /* call *%reg, and with a REX prefix */
    if (before[-2] == 0xFF && (before[-1] & 0xF8) == 0xD0) {
        return TRUE;
    }
    /* call *(%reg) */
    if (before[-2] == 0xFF && (before[-1] & 0xF8) == 0x10 &&
        (before[-1] & 7) != 4 && (before[-1] & 7) != 5) {
        return TRUE;
    }
    /* call *disp8(%reg), call *(%reg,%index) */
    if (before[-3] == 0xFF &&
        (((before[-2] & 0xF8) == 0x50 && (before[-2] & 7) != 4) ||
         before[-2] == 0x14)) {
        return TRUE;
    }
    /* call *disp8(%reg,%index) */
    if (before[-4] == 0xFF && before[-3] == 0x54) {
        return TRUE;
    }
    /* call *disp32(%rip) or *abs32, call *disp32(%reg) */
    if (before[-6] == 0xFF &&
        (before[-5] == 0x15 ||
         ((before[-5] & 0xF8) == 0x90 && (before[-5] & 7) != 4))) {
        return TRUE;
    }
    /* call *disp32(%reg,%index) */
    if (before[-7] == 0xFF && before[-6] == 0x94) {
        return TRUE;
    }
    return FALSE;
}

/* What a word of the snapshot is: `live` the stack's live part where the
 * word is of it, else 0. */
static CheckWord port_CheckWord(
    PortAddress value, PortAddress live, PortAddress live_end) {
    if (value >= g_check_image.text && value < g_check_image.text_end) {
        if (port_CheckIsEntry(value) ||
            (live != 0 && port_CheckIsReturn(value))) {
            return WORD_GOOD;
        }
        return WORD_CODE;
    }
    if (value >= (PortAddress)PORT_STACK_ADDR &&
        value < (PortAddress)PORT_STACK_ADDR + PORT_STACK_SIZE) {
        return live != 0 && value >= live && value <= live_end
                   ? WORD_GOOD
                   : WORD_STACK;
    }
    return WORD_GOOD;
}

/* A word found not to be this program's: counted, the first few logged,
 * the first kept for the reason. */
static void port_CheckNote(CheckFound *found, const char *piece, u32 offset,
                           u32 value, CheckWord kind) {
    if (found->bad < CHECK_NAMED_MAX) {
        port_Log("state: a state from elsewhere: %s at %s+0x%X: 0x%08X\n",
                 g_check_word_names[kind], piece, offset, value);
    }
    if (found->bad == 0) {
        found->piece = piece;
        found->offset = offset;
        found->value = value;
        found->kind = kind;
    }
    found->bad++;
}

static u32 port_CheckGetWord(const u8 *at) {
    return (u32)at[0] | ((u32)at[1] << 8) | ((u32)at[2] << 16) |
           ((u32)at[3] << 24);
}

static PortAddress port_CheckGetAddress(const u8 *at) {
    PortAddress value = 0;
    u32 i;

    for (i = 0; i < sizeof(PortAddress); i++) {
        value |= (PortAddress)at[i] << (CHECK_BYTE_BITS * i);
    }
    return value;
}

/* Whether the code's address at `at` of a piece may be a pointer of the
 * program's. On 64 bits one is a whole 64-bit word, aligned, whose high
 * half is zero (the program lies below 4 GB): the game's numbers that
 * look like addresses of the code, two halves of 16 bits in one word,
 * are not (a spectator's start was refused for its fighters' figures
 * otherwise). On 32 bits every word may be one. */
static s32 port_CheckMayBeCode(const u8 *bytes, u32 at, u32 size) {
    if (sizeof(PortAddress) == CHECK_WORD_BYTES) {
        return TRUE;
    }
    return at % sizeof(PortAddress) == 0 && at + sizeof(PortAddress) <= size &&
           port_CheckGetWord(bytes + at + CHECK_WORD_BYTES) == 0;
}

/* The words of a piece other than the stack: each 32 bits, which is all an
 * address of the game's is (and the low half of one of the port's). */
static void port_CheckPiece(const u8 *bytes, const u8 *own, u32 size,
                            const char *name, CheckFound *found) {
    u32 at;

    for (at = 0; at + CHECK_WORD_BYTES <= size; at += CHECK_WORD_BYTES) {
        u32 value = port_CheckGetWord(bytes + at);
        CheckWord kind;

        if (value < CHECK_SMALL) {
            /* the common case, a small number, at once */
            continue;
        }
        if (own != NULL && value == port_CheckGetWord(own + at)) {
            /* what this program holds there itself: the game's tables of
             * numbers (packed halves look like addresses of the code) */
            continue;
        }
        kind = port_CheckWord((PortAddress)value, 0, 0);
        if (kind == WORD_CODE && !port_CheckMayBeCode(bytes, at, size)) {
            /* a number, not a pointer of the program's */
            continue;
        }
        if (kind != WORD_GOOD) {
            port_CheckNote(found, name, at, value, kind);
        }
    }
}

/* The stack: the pointer, what lies below it, the switch's frame and the
 * words above. FALSE, with `why`, where it is not this program's. */
static s32 port_CheckStack(
    const u8 *stack, u32 size, PortAddress bottom, PortAddress sp,
    CheckFound *found, char *why, u32 room) {
    PortAddress top = bottom + size;
    u32 frame_bytes = (PORT_FIBER_WORDS + 1) * (u32)sizeof(PortAddress);
    u32 below;
    u32 at;
    u32 i;

    if (sp < bottom || sp > top || top - sp < frame_bytes ||
        sp % sizeof(PortAddress) != 0) {
        port_CheckWhy(why, room, "its stack pointer is not within its stack");
        return FALSE;
    }
    below = (u32)(sp - bottom);
    for (at = 0; at < below; at++) {
        if (stack[at] != 0) {
            port_CheckWhy(
                why, room, "its stack holds something below its pointer");
            return FALSE;
        }
    }
    if (!g_port_fiber_fixed_known) {
        port_CheckWhy(
            why, room, "this program's game has not run yet to hold it to");
        return FALSE;
    }
    for (i = 0; i < (u32)g_port_fiber_tib_words; i++) {
        if (port_CheckGetAddress(stack + below + i * sizeof(PortAddress)) !=
            g_port_fiber_fixed[i]) {
            port_CheckWhy(
                why, room, "its stack's record is not this program's");
            return FALSE;
        }
    }
    if (port_CheckGetAddress(
            stack + below + PORT_FIBER_WORDS * sizeof(PortAddress)) !=
        g_port_fiber_fixed[PORT_FIBER_TIB_WORDS]) {
        port_CheckWhy(
            why, room, "its stack does not return where this program's does");
        return FALSE;
    }
    /* the registers the switch keeps, and every frame above it */
    for (at = below + (PORT_FIBER_TIB_WORDS + PORT_FIBER_XMM_WORDS) *
                          (u32)sizeof(PortAddress);
         at + sizeof(PortAddress) <= size; at += sizeof(PortAddress)) {
        PortAddress value;
        CheckWord kind;

        if (at == below + PORT_FIBER_WORDS * sizeof(PortAddress)) {
            continue;
        }
        value = port_CheckGetAddress(stack + at);
        if (((u64)value >> 32) != 0) {
            /* no address the program's own code or memory has */
            continue;
        }
        kind = port_CheckWord(value, sp, top);
        if (kind != WORD_GOOD) {
            port_CheckNote(found, "stack", at, (u32)value, kind);
        }
    }
    return TRUE;
}

/* The snapshot held to every rule above (port_state.h). */
s32 port_StateCheckForeign(const u8 *snapshot, char *why, u32 room) {
    CheckFound found;
    PortStatePiece piece;
    PortStatePiece stack;
    PortStatePiece context;
    s32 has_stack = FALSE;
    s32 has_context = FALSE;
    s32 count = port_StatePieceCount();
    s32 i;

    port_CheckFindImage();
    found.bad = 0;
    stack.start = NULL;
    stack.offset = 0;
    stack.bytes = 0;
    context.offset = 0;
    context.bytes = 0;
    for (i = 0; i < count; i++) {
        port_StateGetPiece(i, &piece);
        if (port_TextsEqual(piece.name, "stack")) {
            stack = piece;
            has_stack = TRUE;
        } else if (port_TextsEqual(piece.name, "context")) {
            context = piece;
            has_context = TRUE;
        }
    }
    if (!has_stack || !has_context ||
        context.bytes != (u32)sizeof(PortAddress)) {
        port_CheckWhy(why, room, "this program's state has no stack");
        return FALSE;
    }
    if (!port_CheckStack(
            snapshot + stack.offset, stack.bytes, (PortAddress)stack.start,
            port_CheckGetAddress(snapshot + context.offset), &found, why,
            room)) {
        port_Log("state: a state from elsewhere refused: %s\n", why);
        return FALSE;
    }
    for (i = 0; i < count; i++) {
        port_StateGetPiece(i, &piece);
        if (port_TextsEqual(piece.name, "data")) {
            /* the variables that may hold pointers: not the bulk's (video
             * memory, the sound chip's, the cards'), nor the run's own,
             * which a load keeps this program's */
            port_CheckPiece(
                snapshot + piece.offset, piece.start,
                (u32)(g_check_image.data_end - (PortAddress)piece.start),
                piece.name, &found);
        } else if (port_TextsEqual(piece.name, "bss")) {
            port_CheckPiece(
                snapshot + piece.offset, piece.start,
                (u32)(g_check_image.bss_end - (PortAddress)piece.start),
                piece.name, &found);
        }
        /* the console's memory and the port's buffers of primitives hold
         * the GPU's packets, whose tags (a count of words over 24 bits of
         * an address) fall among the code's addresses: not read */
    }
    if (found.bad != 0) {
        port_CheckWhy(
            why, room, "%u of its words are %s (the first at %s+0x%X)",
            found.bad, g_check_word_names[found.kind], found.piece,
            found.offset);
        port_Log("state: a state from elsewhere refused: %s\n", why);
        return FALSE;
    }
    return TRUE;
}
