#ifndef TESTS_PORT_FUZZ_H
#define TESTS_PORT_FUZZ_H
/* Mutations of a good file, the same in every run, for a parser to be
 * handed (the review's 2.10: a deterministic mutation harness over the
 * parsers the host tests already link). Each is the file with bytes
 * changed, a piece cut out or doubled, or the file cut short; the parser
 * must come back from every one, whatever it says of it, and the test
 * holds what it filled to its bounds. Included by a test after its own
 * headers; it calls nothing of the C library's. */

/* How many mutations of each file a test hands its parser, and the most
 * of a file mutated (a longer one is cut to it first). */
#define FUZZ_MUTATIONS 1500
#define FUZZ_BYTES 4096
/* the kinds of mutation, and the most bytes one changes */
#define FUZZ_KINDS 5
#define FUZZ_MOST 8

/* The next number of the sequence (xorshift32): never 0 from a seed not
 * 0. */
static u32 fuzz_Next(u32 *state) {
    u32 x = *state;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

/* The `n`th mutation of `size` bytes of `text` into `out` (FUZZ_BYTES and
 * a zero after them): its length. */
static u32 fuzz_Mutate(const char *text, u32 size, u32 n, char *out) {
    u32 state = 0x9E3779B9U ^ (n * 2654435761U);
    u32 length = size < FUZZ_BYTES ? size : FUZZ_BYTES;
    u32 kind;
    u32 at;
    u32 count;
    u32 i;

    if (state == 0) {
        state = 1;
    }
    for (i = 0; i < length; i++) {
        out[i] = text[i];
    }
    kind = fuzz_Next(&state) % FUZZ_KINDS;
    at = length > 0 ? fuzz_Next(&state) % length : 0;
    count = 1 + fuzz_Next(&state) % FUZZ_MOST;
    switch (kind) {
    case 0:
        /* bytes of any value */
        for (i = 0; i < count && at + i < length; i++) {
            out[at + i] = (char)(fuzz_Next(&state) & 0xFF);
        }
        break;
    case 1:
        /* the letters a text file is made of, where they do not belong */
        for (i = 0; i < count && at + i < length; i++) {
            static const char some[] = "=#,\n \t-0919x[]";

            out[at + i] = some[fuzz_Next(&state) % (sizeof(some) - 1)];
        }
        break;
    case 2:
        /* a piece cut out */
        for (i = at; i + count < length; i++) {
            out[i] = out[i + count];
        }
        length = length > count ? length - count : 0;
        break;
    case 3:
        /* a piece doubled, as room allows */
        for (i = length; i > at && i + count < FUZZ_BYTES; i--) {
            out[i - 1 + count] = out[i - 1];
        }
        length = length + count < FUZZ_BYTES ? length + count : FUZZ_BYTES;
        break;
    default:
        /* cut short */
        length = at;
        break;
    }
    out[length] = 0;
    return length;
}

#endif /* TESTS_PORT_FUZZ_H */
