/* The network in the native port (port_platform.h, "the network";
 * docs/NETPLAY.md, sections 11 and 12): one UDP socket to one other
 * program, the same build of the port on another PC or beside this one.
 *
 * Two things go over it. The link cable (--link-side): the game's own
 * versus mode for two consoles (src/main/link.c) exchanges an 8-byte
 * packet a frame, and here each is a datagram, numbered so that one that
 * is lost is sent again. And rollback netplay (--netplay, netplay.c),
 * whose datagrams this file only carries.
 *
 * A run can make the network worse on purpose, for testing: every
 * datagram it sends waits --net-latency milliseconds before it goes, and
 * --net-loss of every hundred are dropped, by a sequence of random
 * numbers of its own, so that a test is the same each time. */
#include "common.h"
#include "port_host.h"
#include "port_net.h"
#include "port_replay.h"
#include "bb2.h"

/* A datagram of the port's: a mark, its kind and a number, and then what
 * it carries. */
#define NET_MARK_0 'R'
#define NET_MARK_1 'B'
#define NET_HEADER_BYTES PORT_NET_HEADER_BYTES
#define NET_DATAGRAM_MAX PORT_NET_DATAGRAM_MAX
/* Datagrams held back by --net-latency, at most. */
#define NET_DELAYED_MAX 512
#define NET_LOSS_RANGE 100
#define NET_TICKS_PER_MS (PORT_HOST_TICKS_PER_MICROSECOND * 1000)
/* An address as text: four numbers to 255, a colon and a port to 65535. */
#define ADDRESS_PARTS 4
#define ADDRESS_PART_MAX 0xFF
#define PORT_NUMBER_MAX 0xFFFF
#define PORT_DIGITS_MAX 5
#define DECIMAL 10
#define BITS_PER_BYTE 8
/* IPv6's text: eight groups of up to four hex digits. */
#define V6_GROUPS 8
#define HEX_GROUP_DIGITS 4
#define HEX_BITS 4
#define HEX_BASE 16
#define DIGITS_MAX 12
/* ::ffff:a.b.c.d: ten bytes of zeros, two of ones, then the IPv4. */
#define V6_MAPPED_AT 10
#define WORD_BYTES 4

/* The link cable's packet and how long it is waited for. */
#define LINK_PACKET_BYTES 8
/* A wait sends its own last datagram again this often, and gives up after
 * this long: the other console has gone. */
#define LINK_RESEND_MS 50
#define LINK_GIVE_UP_MS 15000
#define LINK_MEET_GIVE_UP_MS 60000
/* A poll of the socket while waiting. */
#define NET_POLL_MS 5
/* How long a program that ends still answers the other, at most, and
 * once the other has said nothing for how long. */
#define LINGER_MS 3000
#define LINGER_QUIET_MS 500

enum {
    NET_KIND_HELLO = 1, /* the link: here I am; byte 3 says I have heard you */
    NET_KIND_LINK = 2,  /* the link: a packet of the game's */
    NET_KIND_FIRST_NETPLAY = PORT_NET_KIND_NETPLAY /* and up: netplay.c's */
};

/* The header: the mark, the kind, a byte of the kind's own, and the
 * number. */
enum {
    HEADER_MARK = 0,
    HEADER_KIND = 2,
    HEADER_FLAG = 3,
    HEADER_NUMBER = 4,
};

#define HELLO_HEARD 1
#define HELLO_REPLY 2

typedef struct PortNetDelayed {
    u32 due;
    u32 bytes;
    u8 data[NET_DATAGRAM_MAX];
} PortNetDelayed;

/* A link: a socket and the one program it talks to. A session's guest
 * has one, to its host; a host of four players on four PCs one for each
 * guest (docs/NETPLAY.md, section 18), each its own socket, so that each
 * meets its guest by every way of a session of two (the lobby's, the
 * router's, a punch, the relay). What is said of the network is said of
 * the link chosen (port_NetSelectLink), the first unless another is. */
typedef struct {
    s32 socket;
    PortNetAddress bind;
    PortNetAddress peer;
    s32 wanted;
    /* --host: the peer is whoever is heard first, until it is fixed;
     * until then what is sent goes to the last program heard */
    s32 has_peer;
    s32 is_fixed;
    PortNetAddress heard;
    s32 has_heard;
    /* (memory the system gives, for a run with --net-latency alone: it is
     * large, and the program's variables have a place of fixed size) */
    struct PortNetDelayed *delayed;
    u32 delayed_count;
} PortNetLink;

static PortNetLink g_port_net_links[PORT_NET_LINKS] = {
    {.socket = -1}, {.socket = -1}, {.socket = -1}};
static s32 g_port_net_at;
#define LINK (&g_port_net_links[g_port_net_at])
/* a datagram from a program a fixed link does not talk to: the host's
 * session answers it (another guest at a host's first port) */
void (*g_port_net_stranger_hook)(
    const PortNetAddress *from, const u8 *bytes, s32 count);
/* The clock in milliseconds, and the ticks it was last read at. */
static u32 g_port_net_clock_ms;
static u32 g_port_net_clock_ticks;
static u32 g_port_net_clock_rest;
static s32 g_port_net_clock_started;
static u32 g_port_net_latency_ms;
static u32 g_port_net_loss;
static u32 g_port_net_random = 0x2545F491U;
/* What went and what was dropped, for the report. */
static u32 g_port_net_sent;
static u32 g_port_net_dropped;
static u32 g_port_net_received;

/* The link cable: which side this console is, -1 if no cable. */
static s32 g_port_link_side = -1;
static s32 g_port_link_met;
static s32 g_port_link_heard;
static s32 g_port_link_peer_heard;
static u32 g_port_link_out_number;
static u32 g_port_link_in_number;
static u8 g_port_link_last[NET_HEADER_BYTES + LINK_PACKET_BYTES];
static s32 g_port_link_has_last;
static u32 g_port_link_resent;

static void port_NetFlush(void);

/* ---- the socket ---- */

/* `ADDRESS:PORT`, four numbers and a port: 1, or 0 if it is not one. */
static s32 port_ParseNetAddress4(const char *text, PortNetAddress *out) {
    u32 parts[ADDRESS_PARTS + 1];
    s32 count = 0;
    u32 value = 0;
    s32 digits = 0;
    s32 i;

    for (;; text++) {
        if (*text >= '0' && *text <= '9') {
            value = value * DECIMAL + (u32)(*text - '0');
            if (++digits > PORT_DIGITS_MAX) {
                return 0;
            }
            continue;
        }
        if (digits == 0 || count > ADDRESS_PARTS) {
            return 0;
        }
        parts[count++] = value;
        value = 0;
        digits = 0;
        if (*text == 0) {
            break;
        }
        if (*text != (count < ADDRESS_PARTS ? '.' : ':') ||
            count > ADDRESS_PARTS) {
            return 0;
        }
    }
    if (count != ADDRESS_PARTS + 1 || parts[ADDRESS_PARTS] > PORT_NUMBER_MAX) {
        return 0;
    }
    port_ClearNetAddress(out);
    for (i = 0; i < ADDRESS_PARTS; i++) {
        if (parts[i] > ADDRESS_PART_MAX) {
            return 0;
        }
        out->address = (out->address << BITS_PER_BYTE) | parts[i];
    }
    out->port = (u16)parts[ADDRESS_PARTS];
    return 1;
}

void port_ClearNetAddress(PortNetAddress *out) {
    u32 i;

    out->address = 0;
    out->port = 0;
    out->is_v6 = 0;
    for (i = 0; i < PORT_NET_V6_BYTES; i++) {
        out->v6[i] = 0;
    }
}

/* A hex digit's value, or -1. */
static s32 port_HexDigit(char digit) {
    if (digit >= '0' && digit <= '9') {
        return digit - '0';
    }
    if (digit >= 'a' && digit <= 'f') {
        return digit - 'a' + DECIMAL;
    }
    if (digit >= 'A' && digit <= 'F') {
        return digit - 'A' + DECIMAL;
    }
    return -1;
}

/* An IPv6 address's text, as RFC 4291 writes it (groups of hex digits,
 * `::` once for a run of zeros; no IPv4 at its end), up to `end`: its
 * sixteen bytes into `out`, 1; or 0. */
static s32 port_ParseV6(const char *text, const char *end, u8 *out) {
    u16 groups[V6_GROUPS];
    s32 count = 0;
    s32 gap = -1;
    s32 i;

    if (end - text >= 2 && text[0] == ':' && text[1] == ':') {
        gap = 0;
        text += 2;
    }
    while (text < end) {
        u32 value = 0;
        s32 digits = 0;

        while (text < end && port_HexDigit(*text) >= 0) {
            value = (value << HEX_BITS) | (u32)port_HexDigit(*text++);
            if (++digits > HEX_GROUP_DIGITS) {
                return 0;
            }
        }
        if (digits == 0 || count == V6_GROUPS) {
            return 0;
        }
        groups[count++] = (u16)value;
        if (text == end) {
            break;
        }
        if (*text++ != ':') {
            return 0;
        }
        if (text < end && *text == ':') {
            if (gap >= 0) {
                return 0;
            }
            gap = count;
            text++;
        } else if (text == end) {
            return 0;
        }
    }
    if (gap < 0 ? count != V6_GROUPS : count >= V6_GROUPS) {
        return 0;
    }
    for (i = 0; i < PORT_NET_V6_BYTES; i++) {
        out[i] = 0;
    }
    for (i = 0; i < count; i++) {
        s32 at = gap >= 0 && i >= gap ? V6_GROUPS - count + i : i;

        out[2 * at] = (u8)(groups[i] >> BITS_PER_BYTE);
        out[2 * at + 1] = (u8)groups[i];
    }
    return 1;
}

/* `ADDRESS:PORT`, IPv4's four numbers, or `[IPv6]:PORT` (port_net.h). */
s32 port_ParseNetAddress(const char *text, PortNetAddress *out) {
    const char *close = text;
    s32 port = 0;
    s32 digits = 0;

    if (*text != '[') {
        return port_ParseNetAddress4(text, out);
    }
    while (*close != 0 && *close != ']') {
        close++;
    }
    if (*close != ']' || close[1] != ':') {
        return 0;
    }
    port_ClearNetAddress(out);
    if (!port_ParseV6(text + 1, close, out->v6)) {
        return 0;
    }
    for (text = close + 2; *text >= '0' && *text <= '9'; text++) {
        port = port * DECIMAL + (*text - '0');
        if (++digits > PORT_DIGITS_MAX || port > PORT_NUMBER_MAX) {
            return 0;
        }
    }
    if (digits == 0 || *text != 0) {
        return 0;
    }
    out->is_v6 = 1;
    out->port = (u16)port;
    /* ::ffff:a.b.c.d is IPv4 (port_host.h) */
    if (out->v6[V6_MAPPED_AT] == 0xFF && out->v6[V6_MAPPED_AT + 1] == 0xFF) {
        s32 zeros = 1;
        s32 i;

        for (i = 0; i < V6_MAPPED_AT; i++) {
            zeros = zeros && out->v6[i] == 0;
        }
        if (zeros) {
            out->is_v6 = 0;
            out->address = 0;
            for (i = V6_MAPPED_AT + 2; i < PORT_NET_V6_BYTES; i++) {
                out->address = (out->address << BITS_PER_BYTE) | out->v6[i];
            }
            for (i = 0; i < PORT_NET_V6_BYTES; i++) {
                out->v6[i] = 0;
            }
        }
    }
    return 1;
}

/* Whether two addresses are one (port_net.h). */
s32 port_NetAddressesEqual(
    const PortNetAddress *first, const PortNetAddress *second) {
    u32 i;

    if (first->is_v6 != second->is_v6 || first->port != second->port ||
        first->address != second->address) {
        return 0;
    }
    for (i = 0; first->is_v6 && i < PORT_NET_V6_BYTES; i++) {
        if (first->v6[i] != second->v6[i]) {
            return 0;
        }
    }
    return 1;
}

/* A number into `out` as text, in base `base`, at least `least` digits:
 * where it ends. */
static char *port_PutNumber(
    char *out, char *end, u32 value, u32 base, s32 least) {
    char digits[DIGITS_MAX];
    s32 count = 0;

    do {
        digits[count++] = "0123456789abcdef"[value % base];
        value /= base;
    } while (value != 0 || count < least);
    while (count > 0 && out < end) {
        *out++ = digits[--count];
    }
    return out;
}

/* The address as text (port_net.h): IPv6 in brackets, its longest run
 * of zero groups as `::`. */
void port_FormatNetAddress(const PortNetAddress *at, char *out, u32 room) {
    char *end = out + room - 1;
    char *put = out;
    s32 i;

    if (room == 0) {
        return;
    }
    if (!at->is_v6) {
        for (i = 0; i < ADDRESS_PARTS; i++) {
            put = port_PutNumber(
                put, end,
                (at->address >> (BITS_PER_BYTE * (ADDRESS_PARTS - 1 - i))) &
                    ADDRESS_PART_MAX,
                DECIMAL, 1);
            if (put < end) {
                *put++ = i + 1 < ADDRESS_PARTS ? '.' : ':';
            }
        }
    } else {
        /* the longest run of zero groups, if two or more, as `::` */
        s32 best = -1;
        s32 best_length = 1;
        s32 run = 0;

        for (i = 0; i < V6_GROUPS; i++) {
            if (at->v6[2 * i] == 0 && at->v6[2 * i + 1] == 0) {
                run++;
                if (run > best_length) {
                    best_length = run;
                    best = i - run + 1;
                }
            } else {
                run = 0;
            }
        }
        if (put < end) {
            *put++ = '[';
        }
        for (i = 0; i < V6_GROUPS; i++) {
            if (i == best) {
                if (put < end) {
                    *put++ = ':';
                }
                if (i == 0 && put < end) {
                    *put++ = ':';
                }
                i += best_length - 1;
                continue;
            }
            put = port_PutNumber(
                put, end,
                ((u32)at->v6[2 * i] << BITS_PER_BYTE) | at->v6[2 * i + 1],
                HEX_BASE, 1);
            if (i + 1 < V6_GROUPS && put < end) {
                *put++ = ':';
            }
        }
        if (put < end) {
            *put++ = ']';
        }
        if (put < end) {
            *put++ = ':';
        }
    }
    put = port_PutNumber(put, end, at->port, DECIMAL, 1);
    *put = 0;
}

/* Where the socket goes and whom it talks to (port_net.h). */
void port_SetNetAddresses(
    const PortNetAddress *bind, const PortNetAddress *peer) {
    LINK->bind = *bind;
    LINK->peer = *peer;
    LINK->wanted = 1;
    LINK->has_peer = 1;
    LINK->is_fixed = 1;
}

void port_SetNetListen(const PortNetAddress *bind) {
    LINK->bind = *bind;
    LINK->wanted = 1;
    LINK->has_peer = 0;
    LINK->is_fixed = 0;
}

s32 port_GetNetPeer(PortNetAddress *peer) {
    if (LINK->has_peer) {
        *peer = LINK->peer;
        return 1;
    }
    if (LINK->has_heard) {
        *peer = LINK->heard;
        return 1;
    }
    return 0;
}

void port_FixNetPeer(void) {
    if (!LINK->has_peer && LINK->has_heard) {
        LINK->peer = LINK->heard;
        LINK->has_peer = 1;
    }
    LINK->is_fixed = LINK->has_peer;
}

void port_SetNetPeerNow(const PortNetAddress *peer) {
    LINK->peer = *peer;
    LINK->has_peer = 1;
    LINK->is_fixed = 1;
}

/* A datagram straight to `to`, past --net-latency and --net-loss: the
 * relay server's, which is no part of the session (port_net.h). */
void port_NetSendTo(const PortNetAddress *to, const void *bytes, u32 count) {
    if (LINK->socket >= 0 && count <= NET_DATAGRAM_MAX) {
        port_HostUdpSend(LINK->socket, to, bytes, count);
    }
}

/* Anybody's next datagram and who sent it, whoever the peer is: -1 if
 * none came in `wait_ms` (port_net.h). What --net-latency holds back
 * still goes on time. */
s32 port_NetReceiveFrom(
    void *bytes, u32 room, u32 wait_ms, PortNetAddress *from) {
    s32 got;

    if (LINK->socket < 0) {
        return -1;
    }
    for (;;) {
        u32 wait = wait_ms;

        port_NetFlush();
        if (LINK->delayed_count != 0 && wait > NET_POLL_MS) {
            wait = NET_POLL_MS;
        }
        got = port_HostUdpReceive(LINK->socket, bytes, room, from, wait);
        if (got >= 0) {
            g_port_net_received++;
            return got;
        }
        if (wait >= wait_ms) {
            return -1;
        }
        wait_ms -= wait;
    }
}

/* The PC's clock in milliseconds (port_net.h): the host's ticks wrap
 * after minutes, so they are added up as they pass. */
u32 port_NetClock(void) {
    u32 now = port_HostTicks();
    u32 ticks;

    if (!g_port_net_clock_started) {
        g_port_net_clock_started = 1;
        g_port_net_clock_ticks = now;
    }
    ticks = now - g_port_net_clock_ticks + g_port_net_clock_rest;
    g_port_net_clock_ticks = now;
    g_port_net_clock_ms += ticks / NET_TICKS_PER_MS;
    g_port_net_clock_rest = ticks % NET_TICKS_PER_MS;
    return g_port_net_clock_ms;
}

void port_NetPutWord(u8 *out, u32 value) {
    s32 i;

    for (i = 0; i < WORD_BYTES; i++) {
        out[i] = (u8)(value >> (i * BITS_PER_BYTE));
    }
}

u32 port_NetGetWord(const u8 *in) {
    u32 value = 0;
    s32 i;

    for (i = 0; i < WORD_BYTES; i++) {
        value |= (u32)in[i] << (i * BITS_PER_BYTE);
    }
    return value;
}

void port_SetNetTrouble(u32 latency_ms, u32 loss) {
    g_port_net_latency_ms = latency_ms;
    g_port_net_loss = loss > NET_LOSS_RANGE ? NET_LOSS_RANGE : loss;
}

/* The socket, opened as the run starts. */
s32 port_StartNet(void) {
    if (!LINK->wanted) {
        return 1;
    }
    if (g_port_net_latency_ms != 0 && LINK->delayed == NULL) {
        LINK->delayed =
            port_HostAllocate(NET_DELAYED_MAX * (u32)sizeof(PortNetDelayed));
        if (LINK->delayed == NULL) {
            port_Log("rebushido: the network: no memory for --net-latency\n");
            return 0;
        }
    }
    if (!LINK->bind.is_v6 && LINK->bind.address == 0) {
        /* every address of the PC: of both kinds where the system has
         * IPv6 (port_host.h), so that a player with IPv6 is found by it */
        PortNetAddress any = LINK->bind;

        any.is_v6 = 1;
        LINK->socket = port_HostUdpOpen(&any);
        if (LINK->socket >= 0) {
            LINK->bind = any;
        }
    }
    if (LINK->socket < 0) {
        LINK->socket = port_HostUdpOpen(&LINK->bind);
    }
    if (LINK->socket < 0) {
        char at[PORT_NET_ADDRESS_TEXT_BYTES];

        port_FormatNetAddress(&LINK->bind, at, sizeof(at));
        port_Log("rebushido: the network: no socket at %s\n", at);
        return 0;
    }
    return 1;
}

s32 port_IsNetOn(void) { return LINK->socket >= 0; }

/* A program's pads, a bit each, as words: `1`, `1 and 3` (port_net.h). */
const char *port_NetPadsText(u32 mask) {
    static char text[DIGITS_MAX * PORT_NET_LINKS];
    char *put = text;
    s32 pad;

    for (pad = 0; pad < PORT_INPUT_PADS; pad++) {
        if (((mask >> pad) & 1) == 0) {
            continue;
        }
        if (put != text) {
            *put++ = ' ';
            *put++ = '&';
            *put++ = ' ';
        }
        *put++ = (char)('1' + pad);
    }
    *put = 0;
    return text;
}

/* The link the network's words are of (port_net.h). */
void port_NetSelectLink(s32 link) {
    g_port_net_at = link >= 0 && link < PORT_NET_LINKS ? link : 0;
}

s32 port_NetLink(void) { return g_port_net_at; }

s32 port_NetIsFixed(void) { return LINK->is_fixed; }

/* A session in the running program has ended (port_net.h): the socket
 * closed, what it heard forgotten, and nothing wanted until the next
 * session says where it goes. The trouble a test gave it stays. */
void port_StopNet(void) {
    s32 link;

    for (link = 0; link < PORT_NET_LINKS; link++) {
        PortNetLink *at = &g_port_net_links[link];

        if (at->socket >= 0) {
            port_HostUdpClose(at->socket);
        }
        at->socket = -1;
        at->wanted = 0;
        at->has_peer = 0;
        at->is_fixed = 0;
        at->has_heard = 0;
        at->delayed_count = 0;
    }
    g_port_net_at = 0;
    g_port_net_stranger_hook = NULL;
    g_port_net_sent = 0;
    g_port_net_dropped = 0;
    g_port_net_received = 0;
}

s32 port_NetIsV6(void) { return LINK->bind.is_v6; }

s32 port_GetNetBound(PortNetAddress *at) {
    return LINK->socket >= 0 && port_HostUdpBound(LINK->socket, at);
}

/* The next of the run's own random numbers, for --net-loss. */
static u32 port_NetRandom(void) {
    u32 x = g_port_net_random;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_port_net_random = x;
    return x;
}

/* Where a datagram goes: the peer, or before there is one (--host) the
 * program heard last; NULL if there is nobody. */
static const PortNetAddress *port_NetTo(void) {
    if (LINK->has_peer) {
        return &LINK->peer;
    }
    return LINK->has_heard ? &LINK->heard : NULL;
}

/* Sends what --net-latency has held back long enough. */
static void port_NetFlush(void) {
    u32 now = port_HostTicks();
    u32 kept = 0;
    u32 i;

    for (i = 0; i < LINK->delayed_count; i++) {
        PortNetDelayed *delayed = &LINK->delayed[i];

        if ((s32)(now - delayed->due) >= 0) {
            if (port_NetTo() != NULL) {
                port_HostUdpSend(
                    LINK->socket, port_NetTo(), delayed->data, delayed->bytes);
            }
        } else {
            if (kept != i) {
                LINK->delayed[kept] = *delayed;
            }
            kept++;
        }
    }
    LINK->delayed_count = kept;
}

/* A datagram to the other program (port_net.h): dropped, held back or
 * sent now. */
void port_NetSend(const void *bytes, u32 count) {
    if (LINK->socket < 0 || count > NET_DATAGRAM_MAX || port_NetTo() == NULL) {
        return;
    }
    g_port_net_sent++;
    if (g_port_net_loss != 0 &&
        port_NetRandom() % NET_LOSS_RANGE < g_port_net_loss) {
        g_port_net_dropped++;
        return;
    }
    if (g_port_net_latency_ms == 0) {
        port_HostUdpSend(LINK->socket, port_NetTo(), bytes, count);
        return;
    }
    port_NetFlush();
    if (LINK->delayed_count < NET_DELAYED_MAX) {
        PortNetDelayed *delayed = &LINK->delayed[LINK->delayed_count++];
        const u8 *from = bytes;
        u32 i;

        delayed->due =
            port_HostTicks() + g_port_net_latency_ms * NET_TICKS_PER_MS;
        delayed->bytes = count;
        for (i = 0; i < count; i++) {
            delayed->data[i] = from[i];
        }
    }
}

/* The other program's next datagram (port_net.h); one from anybody else
 * is not looked at. Before a host has fixed its peer anybody's is, and
 * the sender is the one answered. */
s32 port_NetReceive(void *bytes, u32 room, u32 wait_ms) {
    PortNetAddress from;
    s32 got;

    if (LINK->socket < 0) {
        return -1;
    }
    for (;;) {
        u32 wait = wait_ms;

        port_NetFlush();
        /* what is held back must go on time while this waits */
        if (LINK->delayed_count != 0 && wait > NET_POLL_MS) {
            wait = NET_POLL_MS;
        }
        got = port_HostUdpReceive(LINK->socket, bytes, room, &from, wait);
        if (got >= 0) {
            /* only the peer's own, once it is fixed */
            if (LINK->is_fixed && !port_NetAddressesEqual(&from, &LINK->peer)) {
                if (g_port_net_stranger_hook != NULL) {
                    g_port_net_stranger_hook(&from, bytes, got);
                }
                continue;
            }
            if (!LINK->is_fixed) {
                LINK->heard = from;
                LINK->has_heard = 1;
            }
            g_port_net_received++;
            return got;
        }
        if (wait >= wait_ms) {
            return -1;
        }
        wait_ms -= wait;
    }
}

/* A datagram's header. */
void port_NetHeader(u8 *out, s32 kind, s32 detail, u32 number) {
    out[HEADER_MARK] = NET_MARK_0;
    out[HEADER_MARK + 1] = NET_MARK_1;
    out[HEADER_KIND] = (u8)kind;
    out[HEADER_FLAG] = (u8)detail;
    out[HEADER_NUMBER] = (u8)number;
    out[HEADER_NUMBER + 1] = (u8)(number >> 8);
    out[HEADER_NUMBER + 2] = (u8)(number >> 16);
    out[HEADER_NUMBER + 3] = (u8)(number >> 24);
}

/* A datagram's kind, its detail and its number: the kind is 0 if it is
 * not the port's. */
s32 port_NetReadHeader(const u8 *in, s32 bytes, s32 *detail, u32 *number) {
    if (bytes < NET_HEADER_BYTES || in[HEADER_MARK] != NET_MARK_0 ||
        in[HEADER_MARK + 1] != NET_MARK_1) {
        return 0;
    }
    *detail = in[HEADER_FLAG];
    *number =
        (u32)in[HEADER_NUMBER] | ((u32)in[HEADER_NUMBER + 1] << 8) |
        ((u32)in[HEADER_NUMBER + 2] << 16) | ((u32)in[HEADER_NUMBER + 3] << 24);
    return in[HEADER_KIND];
}

static s32 port_LinkTake(const u8 *in, s32 bytes, u8 *packet);

/* The run ends: for a while, until the other program has said nothing
 * for LINGER_QUIET_MS, what it asks for again is sent again, so that
 * the last packets it is waiting for are not lost with this program. */
static void port_NetLinger(void) {
    u8 in[NET_DATAGRAM_MAX];
    u32 start = port_HostTicks();
    u32 heard = start;

    for (;;) {
        u32 now = port_HostTicks();
        s32 got;

        if (now - start > LINGER_MS * NET_TICKS_PER_MS ||
            now - heard > LINGER_QUIET_MS * NET_TICKS_PER_MS) {
            break;
        }
        got = port_NetReceive(in, sizeof(in), NET_POLL_MS);
        if (got > 0) {
            heard = port_HostTicks();
            if (g_port_link_side >= 0) {
                port_LinkTake(in, got, NULL);
            }
        }
    }
}

/* What went and what came (port_net.h), once the other program has had
 * what it still waits for. */
void port_PrintNetReport(void) {
    if (LINK->socket < 0) {
        return;
    }
    port_NetLinger();
    port_Log("net: %u datagrams sent, %u of them dropped on purpose, %u "
             "received; latency %u ms, loss %u%%\n",
             g_port_net_sent, g_port_net_dropped, g_port_net_received,
             g_port_net_latency_ms, g_port_net_loss);
    if (g_port_link_side >= 0) {
        port_Log("link: side %d, %u packets sent, %u received, %u sent "
                 "again\n",
                 g_port_link_side, g_port_link_out_number,
                 g_port_link_in_number, g_port_link_resent);
    }
}

/* ---- the link cable ---- */

void port_SetLinkSide(s32 side) { g_port_link_side = side; }

/* While a replay plays, the link is the one of the run it plays, its
 * answers from the file (port_replay.h, port_ReplayLink): the network is
 * not touched. */
s32 port_LinkIsUp(void) {
    s32 side = port_ReplayLinkSide();

    if (side != PORT_REPLAY_LINK_NOT_HELD) {
        return side >= 0;
    }
    return g_port_link_side >= 0 && LINK->socket >= 0;
}

s32 port_LinkSide(void) {
    s32 side = port_ReplayLinkSide();

    return side != PORT_REPLAY_LINK_NOT_HELD ? side : g_port_link_side;
}

static void port_LinkSendHello(s32 flags) {
    u8 hello[NET_HEADER_BYTES];

    port_NetHeader(hello, NET_KIND_HELLO, flags, 0);
    port_NetSend(hello, sizeof(hello));
}

/* What came while the link waits: a hello is answered, and a packet of
 * the game's is kept if it is the next. Returns 1 for the next packet. */
static s32 port_LinkTake(const u8 *in, s32 bytes, u8 *packet) {
    s32 detail;
    u32 number;
    s32 kind = port_NetReadHeader(in, bytes, &detail, &number);
    s32 i;

    if (kind == NET_KIND_HELLO) {
        g_port_link_heard = 1;
        if (detail & HELLO_HEARD) {
            g_port_link_peer_heard = 1;
        }
        if (!(detail & HELLO_REPLY)) {
            port_LinkSendHello(HELLO_HEARD | HELLO_REPLY);
        }
        return 0;
    }
    if (kind != NET_KIND_LINK ||
        bytes != NET_HEADER_BYTES + LINK_PACKET_BYTES) {
        return 0;
    }
    /* a packet means the other console has met this one */
    g_port_link_heard = 1;
    g_port_link_peer_heard = 1;
    if (number != g_port_link_in_number) {
        /* one it had: what this console sent last was lost on the way */
        if (number < g_port_link_in_number && g_port_link_has_last) {
            port_NetSend(g_port_link_last, sizeof(g_port_link_last));
            g_port_link_resent++;
        }
        return 0;
    }
    g_port_link_in_number++;
    if (packet != NULL) {
        for (i = 0; i < LINK_PACKET_BYTES; i++) {
            packet[i] = in[NET_HEADER_BYTES + i];
        }
    }
    return 1;
}

/* The two consoles meet as they connect (link.c, link_HandshakeStep):
 * each says it is here until it has heard the other and the other has
 * heard it. It waits for that, in the PC's time and none of the game's,
 * so the two take the same frames to connect. 1, or 0 if the other never
 * came. */
s32 port_LinkMeet(void) {
    u8 in[NET_DATAGRAM_MAX];
    u32 start = port_HostTicks();
    u32 last = 0;
    s32 answer;

    if (port_ReplayLinkSide() != PORT_REPLAY_LINK_NOT_HELD) {
        return port_ReplayLinkAnswer(PORT_LINK_TAKE_MEET, &answer, NULL) &&
               answer;
    }
    if (g_port_link_met) {
        port_ReplayTookLink(PORT_LINK_TAKE_MEET, 1, NULL);
        return 1;
    }
    g_port_link_out_number = 0;
    g_port_link_in_number = 0;
    g_port_link_has_last = 0;
    while (!(g_port_link_heard && g_port_link_peer_heard)) {
        u32 now = port_HostTicks();
        s32 got;

        if (now - start > LINK_MEET_GIVE_UP_MS * NET_TICKS_PER_MS) {
            port_ReplayTookLink(PORT_LINK_TAKE_MEET, 0, NULL);
            return 0;
        }
        if (last == 0 || now - last > LINK_RESEND_MS * NET_TICKS_PER_MS) {
            port_LinkSendHello(g_port_link_heard ? HELLO_HEARD : 0);
            last = now;
        }
        got = port_NetReceive(in, sizeof(in), NET_POLL_MS);
        if (got > 0) {
            port_LinkTake(in, got, NULL);
        }
    }
    /* one more, so that the other has heard this one too */
    port_LinkSendHello(HELLO_HEARD);
    g_port_link_met = 1;
    port_ReplayTookLink(PORT_LINK_TAKE_MEET, 1, NULL);
    return 1;
}

/* The game's packet to the other console: its two words. */
s32 port_LinkSend(s32 first, s32 second) {
    u8 *out = g_port_link_last;
    u32 words[2];
    s32 i;

    if (port_ReplayLinkSide() != PORT_REPLAY_LINK_NOT_HELD) {
        /* (what the game sends is its own state's: nothing to keep) */
        return 1;
    }
    words[0] = (u32)first;
    words[1] = (u32)second;
    port_NetHeader(out, NET_KIND_LINK, 0, g_port_link_out_number++);
    for (i = 0; i < LINK_PACKET_BYTES; i++) {
        out[NET_HEADER_BYTES + i] =
            (u8)(words[i / WORD_BYTES] >> ((i % WORD_BYTES) * BITS_PER_BYTE));
    }
    g_port_link_has_last = 1;
    port_NetSend(out, sizeof(g_port_link_last));
    return 1;
}

/* The other console's next packet into `words`: 1, or 0 if it has
 * gone. While it waits, what this one sent last goes again now and then,
 * in case it was lost. */
s32 port_LinkReceive(s32 *words) {
    u8 in[NET_DATAGRAM_MAX];
    u8 packet[LINK_PACKET_BYTES];
    u32 start = port_HostTicks();
    u32 last = start;
    s32 answer;
    s32 i;

    if (port_ReplayLinkSide() != PORT_REPLAY_LINK_NOT_HELD) {
        return port_ReplayLinkAnswer(PORT_LINK_TAKE_RECEIVE, &answer, words) &&
               answer;
    }
    for (;;) {
        u32 now = port_HostTicks();
        s32 got;

        if (now - start > LINK_GIVE_UP_MS * NET_TICKS_PER_MS) {
            port_ReplayTookLink(PORT_LINK_TAKE_RECEIVE, 0, NULL);
            return 0;
        }
        if (now - last > LINK_RESEND_MS * NET_TICKS_PER_MS) {
            if (g_port_link_has_last) {
                port_NetSend(g_port_link_last, sizeof(g_port_link_last));
                g_port_link_resent++;
            } else {
                port_LinkSendHello(HELLO_HEARD);
            }
            last = now;
        }
        got = port_NetReceive(in, sizeof(in), NET_POLL_MS);
        if (got > 0 && port_LinkTake(in, got, packet)) {
            break;
        }
    }
    for (i = 0; i < 2; i++) {
        words[i] = (s32)((u32)packet[i * 4] | ((u32)packet[i * 4 + 1] << 8) |
                         ((u32)packet[i * 4 + 2] << 16) |
                         ((u32)packet[i * 4 + 3] << 24));
    }
    port_ReplayTookLink(PORT_LINK_TAKE_RECEIVE, 1, words);
    return 1;
}
