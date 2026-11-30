#!/usr/bin/env python3
"""Test of the relay server: python tools/relay/test_relay.py (or python3 in WSL).

Starts rebushido_relay.py on 127.0.0.1 and [::1] (the IPv6 part is skipped
where there is no IPv6) on ports the system picks, with short timeouts, and
drives fake clients through every state and refusal of the protocol. A few
more servers, each with one limit set low, test the limits. Prints OK and
exits 0, or names the first check that failed and exits 1.
"""

import json
import os
import shutil
import socket
import sqlite3
import struct
import subprocess
import sys
import tempfile
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import ladder  # noqa: E402
import relay_client as rc  # noqa: E402

SERVER = os.path.join(HERE, "rebushido_relay.py")
SETUP = "P5-7Q2K-M9XD-0000"
ALPHABET = "ACDEFGHJKMNPQRTUVWXY3479"
WINDOWS = sys.platform == "win32"


def has_ipv6():
    if not socket.has_ipv6:
        return False
    try:
        s = socket.socket(socket.AF_INET6, socket.SOCK_DGRAM)
        s.bind(("::1", 0))
        s.close()
        return True
    except OSError:
        return False


IPV6 = has_ipv6()


class Failure(Exception):
    pass


def check(condition, what):
    if not condition:
        raise Failure(what)


class Server:
    """The server in a process of its own, on ports the system picks."""

    def __init__(self, *options, v6=True):
        listens = ["--listen", "127.0.0.1:0"]
        if v6 and IPV6:
            listens += ["--listen", "[::1]:0"]
        flags = subprocess.CREATE_NEW_PROCESS_GROUP if WINDOWS else 0
        self.proc = subprocess.Popen(
            [sys.executable, "-u", SERVER] + listens + list(options),
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            creationflags=flags,
        )
        first = self.proc.stdout.readline()
        if "listening on" not in first:
            self.proc.kill()
            raise Failure("the server did not start: %r" % (first + self.proc.stdout.read()))
        self.lines = [first.strip()]
        self.v4 = self.v6 = None
        for part in first.split("listening on", 1)[1].split(","):
            part = part.strip()
            if part.startswith("["):
                host, port = part[1:].split("]:")
                self.v6 = (host, int(port))
            else:
                host, port = part.rsplit(":", 1)
                self.v4 = (host, int(port))
        self.reader = threading.Thread(target=self.read, daemon=True)
        self.reader.start()

    def read(self):
        for line in self.proc.stdout:
            self.lines.append(line.rstrip("\n"))

    def stop(self):
        """Ctrl+Break on Windows, SIGTERM elsewhere: it must end cleanly."""
        import signal

        self.proc.send_signal(signal.CTRL_BREAK_EVENT if WINDOWS else signal.SIGTERM)
        try:
            code = self.proc.wait(10)
        except subprocess.TimeoutExpired:
            self.proc.kill()
            raise Failure("the server did not stop on a signal")
        self.reader.join(5)
        check(code == 0, "the server exited %r on a signal" % code)
        check(any(line.startswith("stopped") for line in self.lines), "no 'stopped' line")

    def kill(self):
        if self.proc.poll() is None:
            self.proc.kill()
            self.proc.wait()


class Client:
    def __init__(self, server, v6=False):
        family = socket.AF_INET6 if v6 else socket.AF_INET
        self.sock = socket.socket(family, socket.SOCK_DGRAM)
        if hasattr(socket, "SIO_UDP_CONNRESET"):
            self.sock.ioctl(socket.SIO_UDP_CONNRESET, False)
        self.sock.bind(("::1" if v6 else "127.0.0.1", 0))
        self.ip = "::1" if v6 else "127.0.0.1"
        self.port = self.sock.getsockname()[1]
        self.family = 6 if v6 else 4
        self.server = server.v6 if v6 else server.v4

    def address(self):
        return (self.family, self.ip, self.port)

    def send(self, data):
        self.sock.sendto(data, self.server)

    def recv(self, kind=None, timeout=1.0):
        """The next datagram (of `kind`), or None."""
        end = time.monotonic() + timeout
        while True:
            left = end - time.monotonic()
            if left <= 0:
                return None
            self.sock.settimeout(left)
            try:
                data = self.sock.recv(65536)
            except socket.timeout:
                return None
            except OSError:
                continue
            if kind is None or (len(data) >= 8 and data[2] == kind):
                return data

    def drain(self):
        self.sock.setblocking(False)
        try:
            while True:
                self.sock.recv(65536)
        except OSError:
            pass
        self.sock.setblocking(True)

    def ask(self, data, timeout=1.0):
        """Send once; the STATE that answers it (parsed), or None."""
        self.drain()
        self.send(data)
        reply = self.recv(rc.K_STATE, timeout)
        return rc.parse_state(reply) if reply else None

    def close(self):
        self.sock.close()


def host_hello(code=b"", name="Dojo", player="Mikado", setup=SETUP, salt=b"", secret=b"", cands=(), flags=0):
    return rc.hello(rc.F_HOST | flags, code, name, player, setup, salt, secret, cands)


def guest_hello(code, player="Utsusemi", setup=SETUP, secret=b"", cands=(), flags=0):
    return rc.hello(rc.F_GUEST | flags, code, b"", player, setup, b"", secret, cands)


def list_all(client):
    """Every room the server lists, by paging."""
    rooms = []
    first = 0
    while True:
        client.drain()
        client.send(rc.list_rooms(first))
        reply = client.recv(rc.K_ROOMS)
        check(reply is not None, "no ROOMS")
        page = rc.parse_rooms(reply)
        rooms += page["rooms"]
        first += 12
        if first >= page["total"]:
            return rooms


def codes(client):
    return [r["code"] for r in list_all(client)]


def until_both(host, hdata, guest, gdata, want, timeout=3.0):
    """Both send HELLO every 50 ms until both are told `want`; the seconds it took."""
    start = time.monotonic()
    got = {}
    while time.monotonic() - start < timeout:
        for name, client, data in (("host", host, hdata), ("guest", guest, gdata)):
            if got.get(name) == want:
                continue
            state = client.ask(data, 0.05)
            if state:
                got[name] = state["detail"]
        if got.get("host") == want and got.get("guest") == want:
            return time.monotonic() - start
        time.sleep(0.05)
    raise Failure("not %s in %.1f s: %r" % (rc.STATE_NAMES[want], timeout, got))


def pair(server, host_cands=(), guest_cands=(), guest_v6=False, host_v6=False, want=rc.S_PUNCH):
    """A host opens a room and a guest joins; both are checked."""
    host = Client(server, host_v6)
    guest = Client(server, guest_v6)
    state = host.ask(host_hello(cands=host_cands))
    check(state and state["detail"] == rc.S_WAITING, "host not WAITING: %r" % state)
    code = state["code"]
    g = guest.ask(guest_hello(code, cands=guest_cands))
    check(g and g["detail"] == want, "guest not %s: %r" % (rc.STATE_NAMES[want], g))
    pushed = host.recv(rc.K_STATE)
    check(pushed is not None, "the host was not told the guest joined")
    h = rc.parse_state(pushed)
    check(h["detail"] == want, "host pushed %r" % h["name"])
    check(g["token"] != 0 and g["token"] == h["token"], "tokens %r %r" % (g["token"], h["token"]))
    check(g["code"] == code and h["code"] == code, "codes in PUNCH")
    check(g["you"] == guest.address() and h["you"] == host.address(), "you addresses")
    check(g["peer"] == host.address() and h["peer"] == guest.address(), "peer addresses")
    check(g["player"] == "Mikado" and h["player"] == "Utsusemi", "players")
    check(g["setup"] == SETUP and h["setup"] == SETUP, "setups")
    host_public = (0, host.ip, host.port)
    guest_public = (0, guest.ip, guest.port)
    check(g["candidates"][0] == host_public, "guest's first candidate is not the host's PUBLIC")
    check(h["candidates"][0] == guest_public, "host's first candidate is not the guest's PUBLIC")
    expect_h = [rc.parse_candidate(c) for c in host_cands][:3]
    expect_g = [rc.parse_candidate(c) for c in guest_cands][:3]
    check(g["candidates"][1:] == expect_h, "host's own candidates: %r" % g["candidates"])
    check(h["candidates"][1:] == expect_g, "guest's own candidates: %r" % h["candidates"])
    return host, guest, code, g["token"]


LAN = rc.candidate(rc.C_LAN4, "192.168.1.20", 7845)
MAPPED = rc.candidate(rc.C_MAPPED4, "203.0.113.9", 40000)
GLOBAL6 = rc.candidate(rc.C_GLOBAL6, "2001:db8::20", 7845)


# --- the main server ---------------------------------------------------------


def test_whoami(server):
    c = Client(server)
    c.send(rc.whoami())
    reply = c.recv(rc.K_YOUARE)
    check(reply is not None, "no YOUARE")
    check(rc.parse_youare(reply) == c.address(), "YOUARE %r" % (rc.parse_youare(reply),))
    c.send(rc.whoami() + b"x")
    check(c.recv(rc.K_YOUARE, 0.3) is None, "a WHOAMI of 17 bytes was answered")
    if IPV6:
        c6 = Client(server, v6=True)
        c6.send(rc.whoami())
        reply = c6.recv(rc.K_YOUARE)
        check(reply is not None and rc.parse_youare(reply) == c6.address(), "YOUARE over IPv6")


def test_create(server):
    h = Client(server)
    s = h.ask(host_hello(name="Alpha"))
    check(s and s["detail"] == rc.S_WAITING, "not WAITING: %r" % s)
    code = s["code"]
    check(len(code) == 6 and all(ch in ALPHABET for ch in code), "code %r" % code)
    check(s["you"] == h.address() and s["token"] == 0 and s["peer"][0] == 0, "WAITING fields")
    again = h.ask(host_hello(name="Alpha"))
    check(again["code"] == code, "a second HELLO with no code made another room")
    again = h.ask(host_hello(code=code, name="Alpha"))
    check(again["code"] == code, "a HELLO with the code made another room")
    rooms = [r for r in list_all(h) if r["code"] == code]
    check(len(rooms) == 1, "the room is not listed once")
    r = rooms[0]
    check(r["name"] == "Alpha" and r["player"] == "Mikado" and r["setup"] == SETUP, "listed fields %r" % r)
    check(r["players"] == 1 and r["locked"] == 0 and r["salt"] == bytes(16), "listed players/lock %r" % r)
    return h, code


def test_list_paging(server):
    hosts = [Client(server) for _ in range(14)]
    made = []
    for i, h in enumerate(hosts):
        s = h.ask(host_hello(name="Room %d" % i))
        check(s and s["detail"] == rc.S_WAITING, "room %d not made" % i)
        made.append(s["code"])
    c = Client(server)
    c.send(rc.list_rooms(0))
    page0 = rc.parse_rooms(c.recv(rc.K_ROOMS))
    check(len(page0["rooms"]) == 12 and page0["total"] >= 14, "page 0: %d of %d" % (len(page0["rooms"]), page0["total"]))
    newest = list(reversed(made))
    check([r["code"] for r in page0["rooms"]] == newest[:12], "page 0 is not newest first")
    check(page0["rooms"][0]["name"] == "Room 13", "page 0's first name")
    c.send(rc.list_rooms(12))
    page1 = rc.parse_rooms(c.recv(rc.K_ROOMS))
    check([r["code"] for r in page1["rooms"]][:2] == newest[12:], "page 1 does not follow page 0")
    c.send(rc.list_rooms(page0["total"] + 5))
    beyond = rc.parse_rooms(c.recv(rc.K_ROOMS))
    check(beyond["rooms"] == [] and beyond["total"] == page0["total"], "a page past the end")
    c.send(rc.list_rooms(0)[:15])
    check(c.recv(rc.K_ROOMS, 0.3) is None, "a LIST of 15 bytes was answered")
    c.send(rc.list_rooms(0)[:8] + b"\x01" + bytes(7))
    check(c.recv(rc.K_ROOMS, 0.3) is None, "a LIST with bytes 8..15 not zero was answered")
    return hosts, made


def test_direct4(server):
    host, guest, code, _ = pair(server, host_cands=[LAN, MAPPED], guest_cands=[LAN])
    hd = host_hello(code=code, cands=[LAN, MAPPED], flags=rc.F_PUNCHED4)
    # One side alone is not enough.
    s = host.ask(hd)
    check(s["detail"] == rc.S_PUNCH, "DIRECT4 with one side punched")
    until_both(host, hd, guest, guest_hello(code, cands=[LAN], flags=rc.F_PUNCHED4), rc.S_DIRECT4, 1.0)
    s = guest.ask(guest_hello(code))
    check(s["detail"] == rc.S_DIRECT4 and s["peer"] == host.address(), "DIRECT4 does not stay decided")
    rooms = [r for r in list_all(host) if r["code"] == code]
    check(rooms and rooms[0]["players"] == 2, "a room with a guest is not listed with 2 players")
    return host, guest, code


def test_direct6(server):
    host, guest, code, _ = pair(server, host_cands=[GLOBAL6], guest_cands=[GLOBAL6, LAN])
    flags = rc.F_PUNCHED4 | rc.F_PUNCHED6
    until_both(host, host_hello(code=code, flags=flags), guest, guest_hello(code, flags=flags), rc.S_DIRECT6, 1.0)


def test_direct4_waits_for_v6(server, grace):
    host, guest, code, _ = pair(server, host_cands=[GLOBAL6], guest_cands=[LAN])
    start = time.monotonic()
    hd = host_hello(code=code, cands=[GLOBAL6], flags=rc.F_PUNCHED4)
    gd = guest_hello(code, cands=[LAN], flags=rc.F_PUNCHED4)
    host.ask(hd)
    s = guest.ask(gd)
    check(s["detail"] == rc.S_PUNCH, "DIRECT4 at once though the host sent an IPv6 candidate")
    until_both(host, hd, guest, gd, rc.S_DIRECT4, 2.0)
    check(time.monotonic() - start >= grace * 0.8, "DIRECT4 before the IPv6 grace")


def test_relayed(server, window, relayed_timeout):
    host, guest, code, _ = pair(server)
    start = time.monotonic()
    until_both(host, host_hello(code=code), guest, guest_hello(code), rc.S_RELAYED, window + 2.0)
    check(time.monotonic() - start >= window * 0.8, "RELAYED before the punch window")
    forwarding(host, guest)
    third = Client(server)
    third.send(rc.header(1, 0, 1) + b"from a third")
    check(host.recv(None, 0.3) is None and guest.recv(None, 0.1) is None, "a third address's datagram was relayed")
    host.send(rc.header(2) + bytes(1300))
    check(guest.recv(None, 0.3) is None, "a datagram over 1200 bytes was relayed")
    host.send(rc.header(rc.K_PUNCH) + bytes(8))
    check(guest.recv(None, 0.3) is None, "a PUNCH was relayed")
    s = host.ask(host_hello(code=code))
    check(s["detail"] == rc.S_RELAYED, "RELAYED does not stay decided")
    # Traffic alone keeps a relayed room, past its timeout.
    end = time.monotonic() + relayed_timeout * 1.6
    while time.monotonic() < end:
        host.send(rc.header(3) + b"keep")
        check(guest.recv(None, 0.5) is not None, "relaying stopped while traffic flowed")
        time.sleep(0.15)
    check(code in codes(third), "a relayed room with traffic expired")
    return host, guest, code


def forwarding(a, b):
    for sender, receiver in ((a, b), (b, a)):
        for size in (8, 200, 1200):
            data = rc.header(7, 9, size) + bytes(range(256)) * 5
            data = data[:size]
            sender.send(data)
            got = receiver.recv(None)
            check(got == data, "a datagram of %d bytes was not relayed as it was" % size)


def test_cross_family(server):
    host, guest, code, _ = pair(server, guest_v6=True)
    until_both(host, host_hello(code=code), guest, guest_hello(code), rc.S_RELAYED, 4.0)
    forwarding(host, guest)


def test_locked(server):
    salt = os.urandom(16)
    verifier = rc.verifier(salt, "kabuto")
    host = Client(server)
    s = host.ask(host_hello(name="Locked", salt=salt, secret=verifier))
    code = s["code"]
    listed = [r for r in list_all(host) if r["code"] == code][0]
    check(listed["locked"] == 1 and listed["salt"] == salt, "a locked room is not listed locked with its salt")
    guest = Client(server)
    p = guest.ask(guest_hello(code))
    check(p["detail"] == rc.S_PASSWORD and p["salt"] == salt and p["challenge"] != bytes(16), "PASSWORD: %r" % p)
    check(p["token"] == 0 and p["peer"][0] == 0 and p["player"] == "Mikado", "PASSWORD gives the peer away")
    wrong = rc.proof(rc.verifier(salt, "kabuta"), p["challenge"])
    w = guest.ask(guest_hello(code, secret=wrong))
    check(w["detail"] == rc.E_WRONG_PASSWORD, "a wrong proof: %r" % w["name"])
    # A proof to a challenge never sent to this address is not counted wrong.
    other = Client(server)
    o = other.ask(guest_hello(code, secret=rc.proof(verifier, p["challenge"])))
    check(o["detail"] == rc.S_PASSWORD, "a proof to another's challenge: %r" % o["name"])
    right = rc.proof(verifier, p["challenge"])
    ok = guest.ask(guest_hello(code, secret=right))
    check(ok["detail"] == rc.S_PUNCH and ok["peer"] == host.address(), "the right proof: %r" % ok["name"])
    pushed = host.recv(rc.K_STATE)
    check(pushed and rc.parse_state(pushed)["detail"] == rc.S_PUNCH, "the host of a locked room was not told")
    # A salt alone, or a verifier alone, locks a room too.
    h2 = Client(server)
    c2 = h2.ask(host_hello(name="Salt only", salt=salt))["code"]
    check(Client(server).ask(guest_hello(c2))["detail"] == rc.S_PASSWORD, "a room with only a salt is not locked")


def test_refusals(server):
    host, guest, code, _ = pair(server)
    third = Client(server)
    full = third.ask(guest_hello(code))
    check(full["detail"] == rc.E_ROOM_FULL, "ROOM_FULL: %r" % full["name"])
    check(full["code"] == code, "ROOM_FULL names the room")
    other = Client(server)
    inc = other.ask(guest_hello(code, setup="P5-0000-0000-0001"))
    check(inc["detail"] == rc.E_INCOMPATIBLE and inc["setup"] == SETUP, "INCOMPATIBLE: %r" % inc)
    check(other.ask(guest_hello("ZZZZZZ"))["detail"] == rc.E_NO_ROOM, "NO_ROOM for an unknown code")
    check(other.ask(guest_hello(""))["detail"] == rc.E_NO_ROOM, "NO_ROOM for no code")
    check(host.ask(guest_hello(code))["detail"] == rc.E_BAD_REQUEST, "a host joining its own room")
    # RESET: the guest goes, the room waits again under the same code.
    s = host.ask(host_hello(code=code, flags=rc.F_RESET))
    check(s["detail"] == rc.S_WAITING and s["code"] == code and s["token"] == 0, "RESET: %r" % s["name"])
    s = host.ask(host_hello(code=code))
    check(s["detail"] == rc.S_WAITING, "after RESET")
    newcomer = third.ask(guest_hello(code))
    check(newcomer["detail"] == rc.S_PUNCH, "a new guest after RESET: %r" % newcomer["name"])
    check(guest.ask(guest_hello(code))["detail"] == rc.E_ROOM_FULL, "the old guest after RESET")


def test_bad_requests(server):
    c = Client(server)

    def answer(data):
        s = c.ask(data)
        check(s is not None, "no answer to a malformed HELLO")
        return s["detail"]

    good = host_hello(name="Bad")
    check(answer(good[:100]) == rc.E_BAD_REQUEST, "a short HELLO")
    check(answer(good + b"\0") == rc.E_BAD_REQUEST, "a long HELLO")
    check(answer(rc.hello(rc.F_HOST | rc.F_GUEST, name="x")) == rc.E_BAD_REQUEST, "HOST and GUEST")
    check(answer(rc.hello(0, name="x")) == rc.E_BAD_REQUEST, "neither HOST nor GUEST")
    check(answer(rc.hello(rc.F_GUEST | rc.F_RESET, code="AAAAAA")) == rc.E_BAD_REQUEST, "a guest's RESET")
    check(answer(rc.hello(rc.F_HOST | 0x40, name="x")) == rc.E_BAD_REQUEST, "an unknown detail bit")
    check(answer(rc.hello(rc.F_HOST | rc.F_TICKET, code="AAAAAA", name="x")) == rc.E_NO_ROOM, "a ticket of no match")
    check(answer(host_hello(name="")) == rc.E_BAD_REQUEST, "a room with no name")
    check(answer(host_hello(player="Mi\x01kado")) == rc.E_BAD_REQUEST, "a control byte in a name")
    check(answer(host_hello(name=b"Dojo\0x")) == rc.E_BAD_REQUEST, "text after a name's padding")
    check(answer(host_hello(name=b"Doj\xe9")) == rc.E_BAD_REQUEST, "a byte over 0x7E")
    public = rc.candidate(rc.C_LAN4, "10.0.0.1", 5)
    public = bytes([rc.C_PUBLIC]) + public[1:]
    check(answer(host_hello(cands=[public])) == rc.E_BAD_REQUEST, "a PUBLIC candidate from a client")
    check(answer(host_hello(cands=[rc.candidate(9, "10.0.0.1", 5)])) == rc.E_BAD_REQUEST, "a candidate of type 9")
    check(answer(host_hello(cands=[rc.candidate(rc.C_LAN4, "10.0.0.1", 0)])) == rc.E_BAD_REQUEST, "a candidate of port 0")
    five = host_hello(cands=[LAN] * 4)
    five = five[:124] + b"\x05" + five[125:]
    check(answer(five) == rc.E_BAD_REQUEST, "five candidates")
    # the clients of versions 1 to 3 are refused, cleanly: their HELLO was
    # 208 bytes, and the version is looked at before the size
    for old in (1, 2, 3):
        check(answer(rc.hello(rc.F_HOST, name="x", version=old)[:208]) == rc.E_VERSION, "version %d" % old)
    check(answer(rc.hello(rc.F_HOST, name="x", version=3)) == rc.E_VERSION, "version 3 of 232 bytes")
    check(answer(rc.hello(rc.F_HOST, name="x", version=5)) == rc.E_VERSION, "version 5")
    # version 4's seat, players and key
    key = os.urandom(16)
    check(answer(rc.hello(rc.F_HOST, name="x", players=3)) == rc.E_BAD_REQUEST, "players 3")
    check(answer(rc.hello(rc.F_HOST, name="x", seat=4)) == rc.E_BAD_REQUEST, "seat 4")
    check(answer(good[:226] + b"\x01" + good[227:]) == rc.E_BAD_REQUEST, "a byte after the seat")
    check(answer(rc.hello(rc.F_GUEST, code="AAAAAA", players=4)) == rc.E_BAD_REQUEST, "a guest's players")
    check(answer(rc.hello(rc.F_HOST, name="x", players=4)) == rc.E_BAD_REQUEST, "a room of four with no seat key")
    check(answer(rc.hello(rc.F_HOST, code="AAAAAA", seat=2)) == rc.E_BAD_REQUEST, "a second seat with no key")
    check(answer(rc.hello(rc.F_HOST, seat=2, seat_key=key)) == rc.E_BAD_REQUEST, "a second seat with no code")
    check(answer(rc.hello(rc.F_HOST, code="AAAAAA", seat=2, seat_key=key)) == rc.E_NO_ROOM, "a seat of no room")
    # None of these made a room.
    check(answer(host_hello(name="Good")) == rc.S_WAITING, "a good HELLO after bad ones")


def test_vanish(client, codes_gone, room_timeout):
    end = time.monotonic() + room_timeout + 2.0
    while time.monotonic() < end:
        listed = set(codes(client))
        if not listed & set(codes_gone):
            break
        time.sleep(0.2)
    check(not set(codes(client)) & set(codes_gone), "rooms of silent hosts are still listed")
    check(client.ask(guest_hello(codes_gone[0]))["detail"] == rc.E_NO_ROOM, "an expired room is joinable")


def main_server():
    window, grace, waiting, direct, relayed = 0.8, 0.4, 1.5, 1.0, 1.0
    server = Server(
        "--verbose",
        "--punch-window", str(window),
        "--v6-grace", str(grace),
        "--waiting-timeout", str(waiting),
        "--direct-timeout", str(direct),
        "--relayed-timeout", str(relayed),
        "--rooms-per-ip", "1000",
        "--creations-per-min", "100000",
        "--hello-rate", "100000",
        "--query-rate", "100000",
        "--wrong-passwords-per-min", "1000",
        "--stats-interval", "0.5",
    )
    try:
        test_whoami(server)
        _, alpha = test_create(server)
        _, paged = test_list_paging(server)
        _, _, direct_code = test_direct4(server)
        test_direct6(server)
        test_direct4_waits_for_v6(server, grace)
        test_locked(server)
        test_refusals(server)
        test_bad_requests(server)
        if IPV6:
            test_cross_family(server)
        host, guest, relayed_code = test_relayed(server, window, relayed)
        # Every host above has gone quiet: their rooms vanish.
        watcher = Client(server)
        test_vanish(watcher, [alpha] + paged + [direct_code, relayed_code], max(waiting, direct, relayed))
        host.send(rc.header(4) + b"late")
        check(guest.recv(None, 0.3) is None, "an expired relayed room still relays")
        server.stop()
        check(any(line.startswith("rooms ") for line in server.lines), "no count line")
        check(any("joined" in line for line in server.lines), "--verbose logs no rooms")
    finally:
        server.kill()


# --- rooms of several (docs/NETPLAY.md, section 16) --------------------------


class Member:
    """A member of a room of several: its client, token and last roster."""

    def __init__(self, server, player, plays=True):
        self.client = Client(server)
        self.player = player
        self.plays = plays
        self.token = b""
        self.code = ""
        self.roster = None

    def say(self, action, **fields):
        fields.setdefault("plays", self.plays)
        fields.setdefault("code", self.code)
        fields.setdefault("token", self.token)
        self.client.drain()
        self.client.send(rc.room_hello(action, player=self.player, setup=SETUP, **fields))
        reply = self.client.recv(rc.K_ROSTER)
        check(reply is not None, "%s: no ROSTER to action %d" % (self.player, action))
        self.roster = rc.parse_roster(reply)
        if self.roster["status"] == 1:
            self.token = self.roster["token"]
            self.code = self.roster["code"]
        return self.roster

    def stay(self):
        return self.say(rc.A_STAY)

    def names(self, *ids):
        by_id = {m["id"]: m["player"] for m in self.roster["members"]}
        return tuple(by_id.get(i) for i in ids)


def open_group(server, rule, players=("Ayame", "Bunta", "Chie"), **fields):
    members = [Member(server, p) for p in players]
    r = members[0].say(rc.A_OPEN, name="Many", rule=rule, rtt=37, **fields)
    check(r["status"] == 1 and len(r["code"]) == 6 and r["you"] == r["host"], "OPEN: %r" % r["name"])
    for m in members[1:]:
        e = m.say(rc.A_ENTER, code=r["code"])
        check(e["status"] == 1 and e["code"] == r["code"] and e["token"] != members[0].token, "ENTER: %r" % e["name"])
    return members


def pair_now(member):
    """The rotation's match as `member` sees it: the two players' names."""
    match = member.stay()["match"]
    return member.names(match["a"], match["b"])


def test_group_rotation(server):
    a, b, c = open_group(server, rc.RULE_FIXED)
    # each stay says the member's round trip to the server
    r = a.say(rc.A_STAY, rtt=37)
    check(len(r["members"]) == 3 and r["rule"] == rc.RULE_FIXED, "three members: %r" % r["members"])
    listed = [x for x in list_all(a.client) if x["code"] == a.code]
    check(listed and listed[0]["group"] and listed[0]["players"] == 3 and listed[0]["ping"] == 37,
          "a room of several is listed with its members and its host's round trip: %r" % listed)
    turns = []
    for number in range(1, 5):
        match = a.stay()["match"]
        turns.append(a.names(match["a"], match["b"]))
        check(match["number"] == number, "match %d numbered %d" % (number, match["number"]))
        # the ticket only to the two who play
        seen = {m.player: m.stay()["match"]["ticket"] for m in (a, b, c)}
        players = a.names(match["a"], match["b"])
        for who, ticket in seen.items():
            check((ticket != bytes(16)) == (who in players), "%s's ticket of match %d" % (who, number))
        first = [m for m in (a, b, c) if m.player == players[0]][0]
        first.say(rc.A_RESULT, number=number, arg=rc.W_FIRST)
    check(turns == [("Ayame", "Bunta"), ("Bunta", "Chie"), ("Chie", "Ayame"), ("Ayame", "Bunta")],
          "a fixed turn: %r" % turns)
    wins = {m["player"]: m["wins"] for m in a.stay()["members"]}
    check(wins == {"Ayame": 2, "Bunta": 1, "Chie": 1}, "the wins: %r" % wins)
    last = a.roster["last"]
    check(last["number"] == 4 and a.names(last["a"])[0] == "Ayame" and last["winner"] == rc.W_FIRST,
          "the last result: %r" % last)
    return a, b, c


def test_group_winner_stays(server):
    a, b, c = open_group(server, rc.RULE_WINNER, ("Dai", "Eiko", "Fumi"))
    turns = []
    # the second wins, then the first, then a draw
    for winner in (rc.W_SECOND, rc.W_FIRST, rc.W_DRAW, rc.W_FIRST):
        match = a.stay()["match"]
        turns.append(a.names(match["a"], match["b"]))
        a.say(rc.A_RESULT, number=match["number"], arg=winner) if a.player in turns[-1] else \
            b.say(rc.A_RESULT, number=match["number"], arg=winner)
    # Dai+Eiko, Eiko wins and stays: Eiko+Fumi; Eiko wins: Eiko+Dai; a
    # draw: both to the end, Fumi first: Fumi+Eiko
    check(turns == [("Dai", "Eiko"), ("Eiko", "Fumi"), ("Eiko", "Dai"), ("Fumi", "Eiko")],
          "the winner staying: %r" % turns)
    # Fumi+Dai now: a result by one not in the match counts for nothing,
    # and one told twice once
    match = a.stay()["match"]
    check(a.names(match["a"], match["b"]) == ("Fumi", "Dai"), "the fifth match: %r" % (match,))
    b.say(rc.A_RESULT, number=match["number"], arg=rc.W_FIRST)
    check(a.stay()["match"]["number"] == match["number"], "a result by one not in the match")
    c.say(rc.A_RESULT, number=match["number"], arg=rc.W_FIRST)
    c.say(rc.A_RESULT, number=match["number"], arg=rc.W_FIRST)
    check(a.stay()["match"]["number"] == match["number"] + 1, "a result told twice")
    # the host turns the rotation off: no match after this one
    a.say(rc.A_RULE, rule=rc.RULE_OFF)
    match = a.stay()["match"]
    first = [m for m in (a, b, c) if m.player == a.names(match["a"])[0]][0]
    first.say(rc.A_RESULT, number=match["number"], arg=rc.W_FIRST)
    check(a.stay()["match"]["a"] == rc.NOBODY, "a match made with the rotation off")
    check(b.say(rc.A_RULE, rule=rc.RULE_FIXED)["rule"] == rc.RULE_OFF, "a member who is not the host set the rule")


def test_group_meeting(server):
    """A match is met as a two-player room is, by its ticket alone."""
    a, b, c = open_group(server, rc.RULE_FIXED, ("Goro", "Hana", "Isao"))
    match = a.stay()["match"]
    b.stay()
    ticket = match["ticket"]
    check(match["code"] not in codes(a.client), "a match's meeting is listed before it opens")
    guest = Client(server)
    early = guest.ask(rc.hello(rc.F_GUEST | rc.F_TICKET, code=match["code"], player="Hana", setup=SETUP, secret=ticket))
    check(early["detail"] == rc.S_WAITING, "a guest before the match's host: %r" % early["name"])
    host = Client(server)
    s = host.ask(rc.hello(rc.F_HOST | rc.F_TICKET, code=match["code"], player="Goro", setup=SETUP, secret=ticket))
    check(s["detail"] == rc.S_WAITING and s["code"] == match["code"], "the match's host: %r" % s)
    check(match["code"] not in codes(a.client), "a match's meeting is listed")
    wrong = Client(server).ask(rc.hello(rc.F_GUEST | rc.F_TICKET, code=match["code"], setup=SETUP,
                                        secret=bytes(16)))
    check(wrong["detail"] == rc.E_NO_ROOM, "a wrong ticket: %r" % wrong["name"])
    plain = Client(server).ask(guest_hello(match["code"]))
    check(plain["detail"] == rc.E_NO_ROOM, "a guest without a ticket: %r" % plain["name"])
    g = guest.ask(rc.hello(rc.F_GUEST | rc.F_TICKET, code=match["code"], player="Hana", setup=SETUP, secret=ticket))
    check(g["detail"] == rc.S_PUNCH and g["peer"] == host.address(), "the match's guest: %r" % g["name"])
    # the room of several's opener can open a two-player room still
    check(a.client.ask(host_hello(name="Two"))["detail"] == rc.S_WAITING, "a room of the same address")
    return a, b, c, match, host, guest


def test_group_sides(server):
    a, b, c, d, e = open_group(server, rc.RULE_FIXED, ("Jun", "Kei", "Mai", "Nao", "Oto"))
    rotation = pair_now(a)
    check(rotation == ("Jun", "Kei"), "the rotation's first: %r" % (rotation,))
    s = d.say(rc.A_SIDE_OPEN)
    check(len(s["sides"]) == 1 and d.names(s["sides"][0]["a"]) == ("Nao",) and s["sides"][0]["b"] == rc.NOBODY,
          "a match beside: %r" % s["sides"])
    check(s["sides"][0]["ticket"] != bytes(16), "the side's opener has no ticket")
    check(c.stay()["sides"][0]["ticket"] == bytes(16), "a member not in the side has its ticket")
    s = e.say(rc.A_SIDE_JOIN, arg=0)
    side = s["sides"][0]
    check(e.names(side["b"]) == ("Oto",) and side["ticket"] != bytes(16), "the side joined: %r" % side)
    check(side["code"] != a.stay()["match"]["code"], "the side's code is the rotation's")
    busy = {m["player"]: bool(m["flags"] & rc.M_BUSY) for m in a.roster["members"]}
    check(busy == {"Jun": True, "Kei": True, "Mai": False, "Nao": True, "Oto": True}, "busy: %r" % busy)
    # the rotation goes on without the two beside it
    a.say(rc.A_RESULT, number=a.roster["match"]["number"], arg=rc.W_FIRST)
    check(pair_now(a) == ("Kei", "Mai"), "the rotation took a member beside it: %r" % (pair_now(a),))
    d.say(rc.A_SIDE_DONE, number=side["number"])
    check(a.stay()["sides"] == [], "a side done is still there")
    # leaving in the middle: the one who stays wins
    match = a.stay()["match"]
    b.say(rc.A_LEAVE)
    r = a.stay()
    check(len(r["members"]) == 4 and r["last"]["number"] == match["number"] and r["last"]["winner"] == rc.W_SECOND,
          "a member left a match: %r" % r["last"])
    # the host leaves: the next is the host
    a.say(rc.A_LEAVE)
    r = c.stay()
    check(r["host"] == [m["id"] for m in r["members"] if m["player"] == "Mai"][0], "the host after the host left")


def test_group_feed(server):
    """A match's feed, from its host, to a spectator who comes in the middle."""
    a, b, c, match, host, guest = test_group_meeting(server)
    code, ticket = match["code"], match["ticket"]
    feeder = a.client
    feeder.drain()
    settings = bytes(range(64))
    start = os.urandom(2500)
    feeder.send(rc.feed_settings(code, ticket, settings))
    ack = feeder.recv(rc.K_FEED_ACK)
    check(ack and rc.parse_feed_ack(ack)["settings"], "the settings not taken")
    feeder.send(rc.feed_settings(code, bytes(16), settings))
    check(feeder.recv(rc.K_FEED_ACK, 0.3) is None, "a feed of a wrong ticket was taken")
    # the right ticket from another address than the host's own: no ack
    # anywhere (a FEED from a forged address is not answered)
    elsewhere = Client(server)
    elsewhere.send(rc.feed_settings(code, ticket, settings))
    check(elsewhere.recv(rc.K_FEED_ACK, 0.3) is None and feeder.recv(rc.K_FEED_ACK, 0.3) is None,
          "a feed from another address than its host's was taken")
    # a spectator before the start: nothing yet
    c.stay()
    c.client.send(rc.watch(c.code, c.token, code))
    got = [rc.parse_scene(c.client.recv(rc.K_SCENE)) for _ in range(2)]
    check(got[0]["part"] == rc.P_SETTINGS and got[0]["settings"] == settings and
          got[0]["names"] == ["Goro", "Hana", "", ""], "the settings to a spectator: %r" % got[0])
    check(got[1]["part"] == rc.P_NONE and got[1]["why"] == 1, "nothing yet: %r" % got[1])
    for index in range(3):
        feeder.send(rc.feed_start(code, ticket, 600, start, index))
        feeder.recv(rc.K_FEED_ACK)
    frames = bytes(range(240)) * 4  # 120 frames of 8 bytes, the most of a datagram
    hashes = [(630, b"H" * 8), (660, b"I" * 8)]
    feeder.send(rc.feed_inputs(code, ticket, 600, frames, hashes))
    ack = rc.parse_feed_ack(feeder.recv(rc.K_FEED_ACK))
    check(ack["start_frame"] == 600 and ack["chunks"] == {0, 1, 2} and ack["next"] == 720, "the feed's ack: %r" % ack)
    # more than a datagram's frames are not taken
    feeder.send(rc.feed_inputs(code, ticket, 720, bytes(8) * 121))
    check(feeder.recv(rc.K_FEED_ACK, 0.3) is None, "121 frames in a FEED")
    # inputs that overlap are taken from where the server is
    feeder.send(rc.feed_inputs(code, ticket, 700, bytes(8) * 100))
    check(rc.parse_feed_ack(feeder.recv(rc.K_FEED_ACK))["next"] == 800, "overlapping inputs")
    # the start, all of it, then the inputs
    c.client.drain()
    c.client.send(rc.watch(c.code, c.token, code, has_settings=True))
    pieces = {}
    while True:
        reply = c.client.recv(rc.K_SCENE, 0.3)
        if reply is None:
            break
        scene = rc.parse_scene(reply)
        if scene["part"] == rc.P_START:
            pieces[scene["index"]] = scene["data"]
    check(b"".join(pieces[i] for i in range(3)) == start, "the start as it was sent: %r" % sorted(pieces))
    c.client.send(rc.watch(c.code, c.token, code, 600, 600, True, {0, 1, 2}))
    scenes = []
    while True:
        reply = c.client.recv(rc.K_SCENE, 0.3)
        if reply is None:
            break
        scenes.append(rc.parse_scene(reply))
    inputs = b"".join(s["inputs"] for s in scenes if s["part"] == rc.P_INPUTS)
    check(inputs == frames + bytes(8) * 80, "the inputs from the start: %d bytes" % len(inputs))
    check(scenes[0]["hashes"] == hashes, "the hashes among them: %r" % scenes[0]["hashes"])
    # the end, and a spectator who is not a member
    feeder.send(rc.feed_end(code, ticket, 800, rc.W_SECOND))
    feeder.recv(rc.K_FEED_ACK)
    c.client.send(rc.watch(c.code, c.token, code, 600, 800, True, {0, 1, 2}))
    end = rc.parse_scene(c.client.recv(rc.K_SCENE))
    check(end["part"] == rc.P_END and end["frame"] == 800 and end["winner"] == rc.W_SECOND, "the end: %r" % end)
    stranger = Client(server)
    stranger.send(rc.watch(c.code, bytes(16), code))
    reply = stranger.recv(rc.K_SCENE)
    scene = rc.parse_scene(reply)
    check(scene["part"] == rc.P_NONE and scene["why"] == 3, "a stranger watched: %r" % scene)
    sent = len(rc.watch(c.code, bytes(16), code))
    check(len(reply) < sent, "a stranger's answer is %d bytes, its WATCH %d" % (len(reply), sent))
    # a member's token from another address (a WATCH with a forged
    # source): nothing is sent, to it or to the member
    c.client.drain()
    stranger.send(rc.watch(c.code, c.token, code))
    check(stranger.recv(rc.K_SCENE, 0.3) is None and c.client.recv(rc.K_SCENE, 0.3) is None,
          "a WATCH from another address than the member's was answered")
    # the match over, its feed is kept a while for those still watching
    a.say(rc.A_RESULT, number=match["number"], arg=rc.W_SECOND)
    c.client.send(rc.watch(c.code, c.token, code, 600, 800, True, {0, 1, 2}))
    check(rc.parse_scene(c.client.recv(rc.K_SCENE))["part"] == rc.P_END, "the feed of a match over")


def test_group_moved(server):
    """A member heard from another address (its router's mapping changed) is
    given a new token there; the old token is no longer taken from the old
    address, so a member cannot point the room's answers at another's
    address and keep its place."""
    a, b = open_group(server, rc.RULE_OFF, ("Akio", "Bin"))
    old = b.token
    moved = Client(server)
    b.client, before = moved, b.client
    r = b.stay()
    check(r["status"] == 1 and r["token"] != old, "a moved member's token: %r" % r["name"])
    # (from the new address, the old token holds a moment: datagrams on the way)
    b.token, new = old, b.token
    check(b.stay()["status"] == 1, "the old token from the new address at once")
    b.token = new
    b.client = before
    b.token = old
    check(b.stay()["status"] == rc.E_NO_ROOM, "the old token from the old address")
    b.client, b.token = moved, new
    check(b.stay()["status"] == 1, "the new token from the new address")


def test_feed_budget():
    """The server keeps at most --room-feed-bytes of a room's feeds."""
    server = Server("--rooms-per-ip", "1000", "--hello-rate", "100000", "--watch-rate", "100000",
                    "--room-feed-bytes", "3000", v6=False)
    try:
        a, b, c, match, host, guest = test_group_meeting(server)
        code, ticket = match["code"], match["ticket"]
        a.client.drain()
        start = os.urandom(5000)
        a.client.send(rc.feed_start(code, ticket, 600, start, 0))
        check(a.client.recv(rc.K_FEED_ACK, 0.3) is None, "a start past the room's budget was taken")
        small = os.urandom(2000)
        a.client.send(rc.feed_start(code, ticket, 600, small, 0))
        ack = a.client.recv(rc.K_FEED_ACK)
        check(ack is not None and rc.parse_feed_ack(ack)["chunks"] == {0}, "a start within the budget")
        a.client.send(rc.feed_inputs(code, ticket, 600, bytes(8) * 120))
        ack = rc.parse_feed_ack(a.client.recv(rc.K_FEED_ACK))
        check(ack["next"] == 720, "inputs within the budget: %r" % ack)
        a.client.send(rc.feed_inputs(code, ticket, 720, bytes(8) * 120))
        ack = rc.parse_feed_ack(a.client.recv(rc.K_FEED_ACK))
        check(ack["next"] == 720, "inputs past the room's budget were taken: %r" % ack)
        server.stop()
    finally:
        server.kill()


def test_group_refusals(server):
    salt = os.urandom(16)
    verifier = rc.verifier(salt, "kabuto")
    a = Member(server, "Ran")
    a.say(rc.A_OPEN, name="Locked many", salt=salt, secret=verifier)
    listed = [x for x in list_all(a.client) if x["code"] == a.code][0]
    check(listed["locked"] and listed["group"] and listed["salt"] == salt, "a locked room of several: %r" % listed)
    b = Member(server, "Sora")
    p = b.say(rc.A_ENTER, code=a.code)
    check(p["status"] == rc.S_PASSWORD and p["salt"] == salt and p["challenge"] != bytes(16), "PASSWORD: %r" % p)
    w = b.say(rc.A_ENTER, code=a.code, secret=rc.proof(rc.verifier(salt, "nope"), p["challenge"]))
    check(w["status"] == rc.E_WRONG_PASSWORD, "a wrong password: %r" % w["name"])
    ok = b.say(rc.A_ENTER, code=a.code, secret=rc.proof(verifier, w["challenge"]))
    check(ok["status"] == 1, "the right password: %r" % ok["name"])
    other = Member(server, "Taro")
    other.client.send(rc.room_hello(rc.A_ENTER, code=a.code, player="Taro", setup="P5-0000-0000-0001"))
    inc = rc.parse_roster(other.client.recv(rc.K_ROSTER))
    check(inc["status"] == rc.E_INCOMPATIBLE and inc["setup"] == SETUP, "INCOMPATIBLE: %r" % inc)
    check(other.say(rc.A_ENTER, code="ZZZZZZ")["status"] == rc.E_NO_ROOM, "no such room")
    check(other.say(rc.A_STAY, code=a.code, token=os.urandom(16))["status"] == rc.E_NO_ROOM, "a stranger's token")
    for old in (1, 3):
        other.client.send(rc.room_hello(rc.A_OPEN, name="Old", player="Taro", setup=SETUP, version=old))
        check(rc.parse_roster(other.client.recv(rc.K_ROSTER))["status"] == rc.E_VERSION, "a ROOM of version %d" % old)
    other.client.send(rc.room_hello(rc.A_OPEN, name="Old", player="Taro", setup=SETUP, version=3)[:100])
    check(rc.parse_roster(other.client.recv(rc.K_ROSTER))["status"] == rc.E_VERSION, "a short ROOM of version 3")
    raw = bytearray(rc.room_hello(rc.A_OPEN, name="Odd", player="Taro", setup=SETUP))
    raw[140] |= 0x04
    other.client.send(bytes(raw))
    check(rc.parse_roster(other.client.recv(rc.K_ROSTER))["status"] == rc.E_BAD_REQUEST, "a ROOM's unknown flag")
    other.client.send(rc.room_hello(rc.A_OPEN, name="x")[:100])
    check(rc.parse_roster(other.client.recv(rc.K_ROSTER))["status"] == rc.E_BAD_REQUEST, "a short ROOM")
    many = open_group(server, rc.RULE_OFF, ["P%d" % i for i in range(8)])
    full = Member(server, "Ninth").say(rc.A_ENTER, code=many[0].code)
    check(full["status"] == rc.E_ROOM_FULL, "a ninth member: %r" % full["name"])


def test_group_timeout(server, member_timeout):
    a, b, c = open_group(server, rc.RULE_FIXED, ("Uta", "Waka", "Yui"))
    pair = pair_now(a)
    end = time.monotonic() + member_timeout + 1.5
    while time.monotonic() < end:
        a.stay()
        c.stay()
        time.sleep(0.2)
    r = a.stay()
    check([m["player"] for m in r["members"]] == ["Uta", "Yui"], "a silent member is still in: %r" % r["members"])
    check(pair == ("Uta", "Waka") and r["last"]["winner"] == rc.W_FIRST, "the silent one's match: %r" % r["last"])
    check(pair_now(a) == ("Uta", "Yui") or pair_now(a) == ("Yui", "Uta"), "the next match: %r" % (pair_now(a),))


def test_group_four_fixed(server):
    """A room of several whose rotation makes matches of four: two teams of
    two, a fixed turn, met as a room of four by its ticket."""
    members = open_group(server, rc.RULE_FIXED, ("Ayame", "Bunta", "Chie", "Dai", "Eiko"), four=True)
    a, b, c, d, e = members
    r = a.stay()
    match = r["match"]
    check(r["size"] == 4 and match["number"] == 1, "a rotation of four: %r" % ((r["size"], match),))
    check(a.names(*match["players"]) == ("Ayame", "Bunta", "Chie", "Dai"), "the first four: %r" % match)
    # the ticket to the match's four players and nobody else
    for m in members:
        ticket = m.stay()["match"]["ticket"]
        check((ticket == match["ticket"]) == (m is not e) and (ticket != bytes(16)) == (m is not e),
              "%s's ticket of a match of four" % m.player)
    busy = {x["player"]: bool(x["flags"] & rc.M_BUSY) for x in a.stay()["members"]}
    check(busy == {"Ayame": True, "Bunta": True, "Chie": True, "Dai": True, "Eiko": False}, "busy: %r" % busy)
    # met as a room of four: its first player hosts all three seats
    code, ticket = match["code"], match["ticket"]

    def host(seat):
        return rc.hello(rc.F_HOST | rc.F_TICKET, code=code, player="Ayame", setup=SETUP, secret=ticket, players=4,
                        seat=seat)

    def guest(seat, player, secret=ticket):
        return rc.hello(rc.F_GUEST | rc.F_TICKET, code=code, player=player, setup=SETUP, secret=secret, seat=seat)

    h1, h2, h3 = Client(server), Client(server), Client(server)
    gb, gc, gd = Client(server), Client(server), Client(server)
    check(h2.ask(host(2))["detail"] == rc.E_NO_ROOM, "a match's seat before its first")
    check(gb.ask(guest(1, "Bunta"))["detail"] == rc.S_WAITING, "a match's guest before its host")
    s = h1.ask(host(1))
    check(s["detail"] == rc.S_WAITING and s["code"] == code, "the match's first seat: %r" % s)
    s = h2.ask(host(2))
    check(s["detail"] == rc.S_WAITING and s["code"] == code, "the match's second seat: %r" % s)
    g = gc.ask(guest(2, "Chie"))
    check(g["detail"] == rc.S_PUNCH and g["peer"] == h2.address() and g["code"] == code, "Chie in seat 2: %r" % g)
    check(gd.ask(guest(3, "Dai"))["detail"] == rc.S_WAITING, "Dai before seat 3 is open")
    h3.ask(host(3))
    g = gd.ask(guest(3, "Dai"))
    check(g["detail"] == rc.S_PUNCH and g["peer"] == h3.address(), "Dai in seat 3: %r" % g)
    g = gb.ask(guest(1, "Bunta"))
    check(g["detail"] == rc.S_PUNCH and g["peer"] == h1.address(), "Bunta in seat 1: %r" % g)
    check(Client(server).ask(guest(0, "Eiko", bytes(16)))["detail"] == rc.E_NO_ROOM, "a wrong ticket")
    check(Client(server).ask(guest_hello(code))["detail"] == rc.E_NO_ROOM, "a guest of no ticket")
    check(Client(server).ask(guest(0, "Eiko"))["detail"] == rc.E_ROOM_FULL, "a fifth player")
    check(code not in codes(a.client), "a match of four is listed")
    # a fixed turn: the first team wins; then the second
    turns = []
    for winner in (rc.W_FIRST, rc.W_SECOND, rc.W_FIRST):
        match = a.stay()["match"]
        turns.append(a.names(*match["players"]))
        first = [m for m in members if m.player == turns[-1][0]][0]
        first.say(rc.A_RESULT, number=match["number"], arg=winner)
    check(turns == [("Ayame", "Bunta", "Chie", "Dai"), ("Bunta", "Chie", "Dai", "Eiko"),
                    ("Chie", "Dai", "Eiko", "Ayame")], "a fixed turn of four: %r" % turns)
    wins = {m["player"]: m["wins"] for m in a.stay()["members"]}
    # Ayame and Chie; Chie and Eiko; Chie and Eiko
    check(wins == {"Ayame": 1, "Bunta": 0, "Chie": 3, "Dai": 0, "Eiko": 2}, "both winners' wins: %r" % wins)
    last = a.roster["last"]
    check(last["number"] == 3 and a.names(last["a"], last["b"]) == ("Chie", "Dai") and last["winner"] == rc.W_FIRST,
          "the last result: %r" % last)


def test_group_four_winner(server):
    """The winners staying, a draw, and a player leaving his match of four."""
    members = open_group(server, rc.RULE_WINNER, ("Fumi", "Goro", "Hana", "Isao", "Jun", "Kei"), four=True)
    a = members[0]
    by_name = {m.player: m for m in members}

    def play(winner):
        match = a.stay()["match"]
        names = a.names(*match["players"])
        by_name[names[0]].say(rc.A_RESULT, number=match["number"], arg=winner)
        return names

    first = play(rc.W_SECOND)  # Goro and Isao win
    second = play(rc.W_DRAW)  # the match's four to the end
    third = a.stay()["match"]
    check(first == ("Fumi", "Goro", "Hana", "Isao"), "the first match: %r" % (first,))
    # the winners first, the rest, the losers last: Goro Isao Jun Kei Fumi Hana
    check(second == ("Goro", "Isao", "Jun", "Kei"), "after a team's win: %r" % (second,))
    # a draw: Fumi Hana, then the four: Fumi Hana Goro Isao Jun Kei
    check(a.names(*third["players"]) == ("Fumi", "Hana", "Goro", "Isao"), "after a draw: %r" % third)
    wins = {m["player"]: m["wins"] for m in a.stay()["members"]}
    check(wins["Goro"] == 1 and wins["Isao"] == 1 and sum(wins.values()) == 2, "the wins: %r" % wins)
    # Hana (player 2, the second team) leaves: Fumi and Goro win it
    by_name["Hana"].say(rc.A_LEAVE)
    r = a.stay()
    check(r["last"]["number"] == third["number"] and r["last"]["winner"] == rc.W_FIRST,
          "a player who left his match of four: %r" % r["last"])
    wins = {m["player"]: m["wins"] for m in r["members"]}
    check(wins["Fumi"] == 1 and wins["Goro"] == 2 and wins["Isao"] == 1, "the leaver's team lost: %r" % wins)
    # five left; the next match of four is made at once
    check(len(r["match"]["players"]) == 4 and "Hana" not in a.names(*r["match"]["players"]),
          "the next match: %r" % r["match"])
    # a room of two still makes matches of two
    two = open_group(server, rc.RULE_FIXED, ("Mai", "Nao", "Oto", "Ran"))
    r = two[0].stay()
    check(r["size"] == 2 and len(r["match"]["players"]) == 2, "a room of two: %r" % ((r["size"], r["match"]),))


def test_group_four_feed(server):
    """A match of four's feed: four names, 8-byte inputs over several SCENE
    datagrams, the hashes among them."""
    members = open_group(server, rc.RULE_FIXED, ("Sora", "Taro", "Uta", "Waka", "Yui"), four=True)
    a, spectator = members[0], members[4]
    match = a.stay()["match"]
    code, ticket = match["code"], match["ticket"]
    feeder = a.client
    feeder.drain()
    feeder.send(rc.feed_settings(code, ticket, bytes(64)))
    feeder.recv(rc.K_FEED_ACK)
    start = os.urandom(1500)
    for index in range(2):
        feeder.send(rc.feed_start(code, ticket, 1000, start, index))
        feeder.recv(rc.K_FEED_ACK)
    # 360 frames of four pads, a hash every 30 frames: three FEEDs of 120
    frames = b"".join(bytes((f & 0xFF, f >> 8, 1, 0, 2, 0, 3, 0)) for f in range(360))
    every = [(1000 + f, b"%08d" % f) for f in range(0, 360, 30)]
    for i in range(3):
        part = [(f, h) for f, h in every if 1000 + i * 120 <= f < 1120 + i * 120]
        check(len(part) <= rc.HASHES_A_DATAGRAM, "the test's hashes")
        feeder.send(rc.feed_inputs(code, ticket, 1000 + i * 120, frames[i * 960:(i + 1) * 960], part))
        ack = rc.parse_feed_ack(feeder.recv(rc.K_FEED_ACK))
    check(ack["next"] == 1360, "the feed of four: %r" % ack)
    spectator.stay()
    spectator.client.drain()
    spectator.client.send(rc.watch(spectator.code, spectator.token, code, 1000, 1000, False, {0, 1}))
    scenes = []
    while True:
        reply = spectator.client.recv(rc.K_SCENE, 0.3)
        if reply is None:
            break
        scenes.append(rc.parse_scene(reply))
    settings = [x for x in scenes if x["part"] == rc.P_SETTINGS]
    check(settings and settings[0]["names"] == ["Sora", "Taro", "Uta", "Waka"], "the four names: %r" % settings)
    inputs = [x for x in scenes if x["part"] == rc.P_INPUTS]
    check([x["first"] for x in inputs] == [1000, 1120, 1240] and all(x["count"] == 120 for x in inputs),
          "the inputs in datagrams of 120: %r" % [(x["first"], x["count"]) for x in inputs])
    check(b"".join(x["inputs"] for x in inputs) == frames, "the 8-byte inputs as they were sent")
    check([h for x in inputs for h in x["hashes"]] == every, "every hash among them: %r" %
          [len(x["hashes"]) for x in inputs])


def groups_server():
    member_timeout = 3.0
    server = Server("--verbose", "--rooms-per-ip", "1000", "--creations-per-min", "100000", "--hello-rate", "100000",
                    "--query-rate", "100000", "--watch-rate", "100000", "--wrong-passwords-per-min", "1000",
                    "--member-timeout", str(member_timeout), v6=False)
    try:
        test_group_rotation(server)
        test_group_winner_stays(server)
        test_group_sides(server)
        test_group_feed(server)
        test_group_moved(server)
        test_group_refusals(server)
        test_group_four_fixed(server)
        test_group_four_winner(server)
        test_group_four_feed(server)
        test_group_timeout(server, member_timeout)
        server.stop()
    finally:
        server.kill()


# --- a room of four (four players on four PCs, lobby version 4) -------------


def four_host(code=b"", key=b"", seat=0, flags=0, salt=b"", secret=b"", cands=(), name="Four"):
    """A host's socket of a room of four: its first seat (players 4), or its
    second or third."""
    return rc.hello(rc.F_HOST | flags, code, name if seat <= 1 else "", "Mikado", SETUP, salt, secret, cands,
                    seat_key=key, players=4 if seat <= 1 else 0, seat=seat)


def four_guest(code, seat=0, player="Utsusemi", secret=b"", flags=0, setup=SETUP):
    return rc.hello(rc.F_GUEST | flags, code, b"", player, setup, b"", secret, (), seat=seat)


def listed(client, code):
    rooms = [r for r in list_all(client) if r["code"] == code]
    check(len(rooms) == 1, "the room of four is not listed once: %r" % rooms)
    return rooms[0]


def joined(host, guest, state, what):
    """A guest's STATE of PUNCH (or RELAYED) and its host's, pushed: the
    same token, each the other's peer."""
    check(state and state["detail"] in (rc.S_PUNCH, rc.S_RELAYED) and state["peer"] == host.address(),
          "%s: %r" % (what, state))
    pushed = host.recv(rc.K_STATE)
    check(pushed is not None, "%s: its host was not told" % what)
    h = rc.parse_state(pushed)
    check(h["detail"] == state["detail"] and h["token"] == state["token"] != 0 and h["peer"] == guest.address(),
          "%s: its host's STATE %r" % (what, h))
    return state["token"]


def test_four_room(server, window):
    key = os.urandom(16)
    h1, h2, h3 = Client(server), Client(server), Client(server)
    s = h1.ask(four_host(key=key))
    check(s and s["detail"] == rc.S_WAITING, "a room of four: %r" % s)
    code = s["code"]
    r = listed(h1, code)
    check(r["four"] and not r["group"] and r["players"] == 1 and r["name"] == "Four", "listed: %r" % r)
    # a guest who asks for seat 2 before its socket is open: WAITING
    early = Client(server)
    w = early.ask(four_guest(code, seat=2, player="Bunta"))
    check(w["detail"] == rc.S_WAITING and w["code"] == code and w["player"] == "Mikado", "before seat 2: %r" % w)
    # a wrong seat key, no such room, a seat's socket that is the first's
    check(Client(server).ask(four_host(code, os.urandom(16), 2))["detail"] == rc.E_NO_ROOM, "a wrong seat key")
    check(Client(server).ask(four_host("ZZZZZZ", key, 2))["detail"] == rc.E_NO_ROOM, "a seat of no room")
    check(h1.ask(four_host(code, key, 2))["detail"] == rc.E_BAD_REQUEST, "the first seat's socket as the second")
    # the second and third seats
    for client, seat in ((h2, 2), (h3, 3)):
        s = client.ask(four_host(code, key, seat))
        check(s["detail"] == rc.S_WAITING and s["code"] == code and s["you"] == client.address(),
              "seat %d: %r" % (seat, s))
    check(h2.ask(four_host(code, key, 3))["detail"] == rc.E_BAD_REQUEST, "seat 2's socket as seat 3")
    check(listed(h1, code)["players"] == 1, "the seats are counted as players")
    check(codes(h1).count(code) == 1, "a seat is listed")
    # the guests, in the order they come: the first free seat, or theirs
    g1, g3 = Client(server), Client(server)
    t1 = joined(h1, g1, g1.ask(four_guest(code, player="Ayame")), "the first guest")
    check(listed(h1, code)["players"] == 2, "a room of four with one guest")
    t2 = joined(h2, early, early.ask(four_guest(code, seat=2, player="Bunta")), "the guest of seat 2")
    check(listed(h1, code)["players"] == 3, "a room of four with two guests")
    t3 = joined(h3, g3, g3.ask(four_guest(code, player="Chie")), "the third guest")
    check(len({t1, t2, t3}) == 3, "the seats' tokens: %r" % ((t1, t2, t3),))
    check(listed(h1, code)["players"] == 4, "a room of four full")
    full = Client(server).ask(four_guest(code, player="Dai"))
    check(full["detail"] == rc.E_ROOM_FULL and full["code"] == code, "a fourth guest: %r" % full["name"])
    check(Client(server).ask(four_guest(code, seat=3))["detail"] == rc.E_ROOM_FULL, "a guest asking a full seat")
    check(h2.ask(four_guest(code))["detail"] == rc.E_BAD_REQUEST, "a seat's host as a guest")
    inc = Client(server).ask(four_guest(code, setup="P5-0000-0000-0001"))
    check(inc["detail"] == rc.E_INCOMPATIBLE and inc["setup"] == SETUP, "an incompatible guest: %r" % inc)
    # a guest again: its own seat
    again = g3.ask(four_guest(code, player="Chie"))
    check(again["detail"] == rc.S_PUNCH and again["token"] == t3 and again["peer"] == h3.address(),
          "a guest's hello again: %r" % again)
    # each pair decided alone: seat 1 IPv6, seat 2 IPv4, seat 3 relayed
    f6 = rc.F_PUNCHED4 | rc.F_PUNCHED6
    until_both(h2, four_host(code, key, 2, rc.F_PUNCHED4), early, four_guest(code, 2, "Bunta", flags=rc.F_PUNCHED4),
               rc.S_DIRECT4, 1.0)
    check(h1.ask(four_host(code, key))["detail"] == rc.S_PUNCH, "seat 1 decided with seat 2")
    check(h3.ask(four_host(code, key, 3))["detail"] == rc.S_PUNCH, "seat 3 decided with seat 2")
    until_both(h1, four_host(code, key, flags=f6), g1, four_guest(code, player="Ayame", flags=f6), rc.S_DIRECT6, 1.0)
    until_both(h3, four_host(code, key, 3), g3, four_guest(code, player="Chie"), rc.S_RELAYED, window + 2.0)
    forwarding(h3, g3)
    # the relayed pair's datagrams go to it alone; the others' are not relayed
    g1.send(rc.header(1) + b"seat 1 is direct")
    early.send(rc.header(1) + b"seat 2 is direct")
    check(all(c.recv(None, 0.2) is None for c in (h1, h2, h3, g3)), "a direct seat's datagram was relayed")
    # a seat's reset lets its guest go alone
    s = h3.ask(four_host(code, key, 3, rc.F_RESET))
    check(s["detail"] == rc.S_WAITING and s["token"] == 0, "seat 3 reset: %r" % s["name"])
    g3.send(rc.header(1) + b"after the reset")
    check(h3.recv(None, 0.2) is None, "a seat reset still relays")
    check(listed(h1, code)["players"] == 3, "the reset seat's guest is counted")
    check(h1.ask(four_host(code, key))["detail"] == rc.S_DIRECT6, "a seat's reset reached the first")
    joined(h3, g3, g3.ask(four_guest(code, player="Chie")), "a guest after its seat's reset")
    return h1, h2, h3, code


def test_four_given_seat(server):
    """A guest asking for a given seat; the first free seat of those open."""
    key = os.urandom(16)
    h1, h3 = Client(server), Client(server)
    code = h1.ask(four_host(key=key))["code"]
    h3.ask(four_host(code, key, 3))
    g = Client(server)
    joined(h3, g, g.ask(four_guest(code, seat=3)), "a guest asking for seat 3")
    g1 = Client(server)
    joined(h1, g1, g1.ask(four_guest(code)), "a guest of any seat")
    # seats 1 and 3 taken, seat 2 not open: wait
    late = Client(server)
    check(late.ask(four_guest(code))["detail"] == rc.S_WAITING, "no free seat of those open")
    check(late.ask(four_guest(code, seat=1))["detail"] == rc.E_ROOM_FULL, "a guest asking a seat taken")
    h2 = Client(server)
    h2.ask(four_host(code, key, 2))
    joined(h2, late, late.ask(four_guest(code)), "a guest once seat 2 opened")


def test_four_locked(server):
    """A locked room of four: each guest proves the password once, then may
    wait for its seat."""
    salt = os.urandom(16)
    verifier = rc.verifier(salt, "kabuto")
    key = os.urandom(16)
    h1 = Client(server)
    code = h1.ask(four_host(key=key, salt=salt, secret=verifier))["code"]
    r = listed(h1, code)
    check(r["locked"] and r["four"] and r["salt"] == salt, "a locked room of four listed: %r" % r)
    a = Client(server)
    p = a.ask(four_guest(code, player="Ayame"))
    check(p["detail"] == rc.S_PASSWORD and p["salt"] == salt, "PASSWORD: %r" % p)
    joined(h1, a, a.ask(four_guest(code, player="Ayame", secret=rc.proof(verifier, p["challenge"]))), "a proved guest")
    b = Client(server)
    p = b.ask(four_guest(code, seat=2, player="Bunta"))
    w = b.ask(four_guest(code, seat=2, player="Bunta", secret=rc.proof(rc.verifier(salt, "nope"), p["challenge"])))
    check(w["detail"] == rc.E_WRONG_PASSWORD, "a wrong password: %r" % w["name"])
    w = b.ask(four_guest(code, seat=2, player="Bunta", secret=rc.proof(verifier, w["challenge"])))
    check(w["detail"] == rc.S_WAITING, "proved, before seat 2: %r" % w["name"])
    check(b.ask(four_guest(code, seat=2, player="Bunta"))["detail"] == rc.S_WAITING, "a proved guest asked again")
    h2 = Client(server)
    s = h2.ask(four_host(code, key, 2))
    check(s["detail"] == rc.S_WAITING, "a locked room's second seat: %r" % s)
    joined(h2, b, b.ask(four_guest(code, seat=2, player="Bunta")), "a guest proved once, its seat open")
    c = Client(server)
    check(c.ask(four_guest(code, player="Chie"))["detail"] == rc.S_PASSWORD, "another guest proves too")


def test_four_expiry(server, waiting):
    """A seat goes with its own host's silence; the room is kept while the
    host of one of its seats still says hello (the host meets its guests a
    seat at a time, its first seat quiet once its guest is in), and goes
    with its seats once all are quiet."""
    key = os.urandom(16)
    h1, h2, h3 = Client(server), Client(server), Client(server)
    code = h1.ask(four_host(key=key))["code"]
    h2.ask(four_host(code, key, 2))
    h3.ask(four_host(code, key, 3))
    g2 = Client(server)
    joined(h2, g2, g2.ask(four_guest(code, seat=2)), "seat 2's guest")
    end = time.monotonic() + waiting + 1.0
    while time.monotonic() < end:
        h1.ask(four_host(code, key), 0.1)
        h2.ask(four_host(code, key, 2), 0.1)
        time.sleep(0.2)
    check(Client(server).ask(four_guest(code, seat=3))["detail"] == rc.S_WAITING, "seat 3 outlived its host")
    check(h2.ask(four_host(code, key, 2))["detail"] in (rc.S_PUNCH, rc.S_RELAYED), "seat 2 went with seat 3")
    check(listed(h1, code)["players"] == 2, "the room after seat 3 went")
    # the first seat quiet, the second saying hello: the room is kept
    end = time.monotonic() + waiting + 1.0
    while time.monotonic() < end:
        h2.ask(four_host(code, key, 2), 0.1)
        time.sleep(0.2)
    check(code in codes(h2), "the room of four went while a seat's host still said hello")
    # all quiet: the room goes, and its seats with it, once the last seat's
    # way is idle (seat 2's relay, --relayed-timeout)
    end = time.monotonic() + 10.0 + 2 * waiting + 3.0
    while time.monotonic() < end and code in codes(Client(server)):
        time.sleep(0.2)
    check(code not in codes(Client(server)), "the room of four outlived its seats' hosts")
    check(h2.ask(four_host(code, key, 2))["detail"] == rc.E_NO_ROOM, "a seat of a room gone")
    check(g2.ask(four_guest(code, seat=2))["detail"] == rc.E_NO_ROOM, "a guest of a seat of a room gone")
    time.sleep(0.3)  # the server's log, read beside
    check(any("its room of four closed" in line for line in server.lines), "the seats not closed with their room")


def fours_server():
    window, waiting = 2.0, 1.5
    server = Server("--verbose", "--punch-window", str(window), "--v6-grace", "0.3", "--waiting-timeout", str(waiting),
                    "--direct-timeout", "10", "--relayed-timeout", "10", "--rooms-per-ip", "1000",
                    "--creations-per-min", "100000", "--hello-rate", "100000", "--query-rate", "100000",
                    "--wrong-passwords-per-min", "1000", v6=False)
    try:
        test_four_room(server, window)
        test_four_given_seat(server)
        test_four_locked(server)
        test_four_expiry(server, waiting)
        server.stop()
    finally:
        server.kill()


# --- the ranked ladder (ladder.py; docs/NETPLAY.md, section 17) ------------

RANKED_SETUP = "P12-7Q2K-M9XD-0000"


class Player:
    """A ranked player: its identity, its client, the server's last words."""

    def __init__(self, server, name, seed=None, rtt=20):
        self.client = Client(server)
        self.me = rc.Identity(seed)
        self.name = name
        self.rtt = rtt
        self.nonce = bytes(16)
        self.token = bytes(16)
        self.last = None

    def say(self, action, timeout=1.5, **fields):
        """A RANK sent, the RANKED that answers it (parsed); a signed one
        signed again once with the fresh nonce of a STALE."""
        fields.setdefault("name", self.name)
        fields.setdefault("setup", RANKED_SETUP)
        fields.setdefault("rtt", self.rtt)
        for _ in range(2):
            self.client.drain()
            self.client.send(rc.rank(action, self.me, nonce=self.nonce, **fields))
            reply = self.client.recv(ladder.K_RANKED, timeout)
            check(reply is not None, "%s: no RANKED to action %d" % (self.name, action))
            self.last = rc.parse_ranked(reply)
            self.nonce = self.last["nonce"]
            if self.last["status"] != ladder.E_STALE:
                break
        if self.last["token"] != bytes(16):
            self.token = self.last["token"]
        return self.last

    def hello(self):
        return self.say(ladder.A_HELLO)

    def queue(self):
        return self.say(ladder.A_QUEUE)

    def stay(self, match=0):
        return self.say(ladder.A_STAY, token=self.token, match=match)

    def wait_match(self, seconds=4.0):
        """STAYs until the server gives a match: the MATCHED (parsed)."""
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            r = self.stay()
            if r["what"] == ladder.W_MATCHED:
                return r
            time.sleep(0.2)
        return None

    def report(self, match, winner, reason=ladder.R_DECIDED, digest=b"D" * 32, frames=4000, **fields):
        fields.setdefault("rule", ladder.RULE_FIRST_TO)
        fields.setdefault("count", 3)
        return self.say(ladder.A_REPORT, match=match, winner=winner, reason=reason, digest=digest, frames=frames,
                        **fields)

    def outcome(self, match, seconds=5.0):
        """STAYs (match `match`) until it is decided: the REPORTED."""
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            r = self.stay(match)
            if r["what"] == ladder.W_REPORTED and r["state"] != ladder.M_PLAYING:
                return r
            time.sleep(0.2)
        return None


def ranked_server(state, *more):
    return Server("--verbose", "--state", state, "--ranked-same-address", "--identities-per-day", "1000",
                  "--ranked-rate", "100000", "--signed-rate", "100000", "--query-rate", "100000",
                  "--hello-rate", "100000", "--watch-rate", "100000", "--ranked-widen", "0", "--ranked-ping-widen",
                  "0", "--gone-timeout", "1.5", "--report-wait", "0.5", "--report-timeout", "3",
                  "--ranked-pair-per-day", "2", "--backup-every", "1", "--backups-keep", "2",
                  "--lone-wins-per-day", "1", *more, v6=False)


def set_rating(state, player, rating, rd=60.0):
    db = sqlite3.connect(os.path.join(state, "ladder.sqlite"), timeout=5)
    db.execute("UPDATE players SET rating = ?, rd = ? WHERE key = ?", (rating, rd, player.me.public))
    db.commit()
    db.close()


def matched_pair(a, b):
    """a and b queued at once: both MATCHED to one match, a its host."""
    for p in (a, b):
        r = p.queue()
        check(r["status"] == 1 and r["what"] == ladder.W_QUEUED, "%s queues: %r" % (p.name, r["name"]))
    ma, mb = a.wait_match(), b.wait_match()
    check(ma is not None and mb is not None, "%s and %s were not paired" % (a.name, b.name))
    check(ma["match"] == mb["match"] and ma["code"] == mb["code"] and ma["ticket"] == mb["ticket"],
          "the two were given different matches")
    check({ma["role"], mb["role"]} == {1, 2}, "the roles: %r and %r" % (ma["role"], mb["role"]))
    return (ma, mb) if ma["role"] == 1 else (mb, ma)


def test_ranked_identity(server, state):
    """A key, its name, every request of it signed; a forged one refused."""
    ayame = Player(server, "Ayame")
    h = ayame.hello()
    check(h["status"] == 1 and not h["flags"] & ladder.F_REGISTERED and h["nonce"] != bytes(16),
          "HELLO of a new key: %r" % h)
    check(h["first_to"] == 3, "the ladder's rule: first to %d" % h["first_to"])
    n = ayame.say(ladder.A_NAME)
    check(n["status"] == 1 and n["flags"] & ladder.F_REGISTERED and n["player"] == "Ayame" and
          n["rating"] == 1500 and n["rd"] == 350 and n["flags"] & ladder.F_PROVISIONAL, "NAME: %r" % n)
    # a forgery: Ayame's key, signed by another's
    mallory = rc.Identity()
    ayame.client.drain()
    ayame.client.send(rc.rank(ladder.A_NAME, ayame.me, nonce=ayame.nonce, name="Mallory", setup=RANKED_SETUP,
                              sign_with=mallory))
    f = rc.parse_ranked(ayame.client.recv(ladder.K_RANKED))
    check(f["status"] == ladder.E_BAD_SIGNATURE, "a forged NAME: %r" % f["name"])
    # a signature of the right key over other bytes (one changed after)
    raw = bytearray(rc.rank(ladder.A_NAME, ayame.me, nonce=ayame.nonce, name="Ayame2", setup=RANKED_SETUP))
    raw[60] ^= 1
    ayame.client.send(bytes(raw))
    f = rc.parse_ranked(ayame.client.recv(ladder.K_RANKED))
    check(f["status"] == ladder.E_BAD_SIGNATURE, "a changed NAME: %r" % f["name"])
    check(ayame.hello()["player"] == "Ayame", "a forged NAME changed the name")
    # an old nonce: STALE, with a fresh one
    ayame.client.send(rc.rank(ladder.A_NAME, ayame.me, nonce=bytes(16), name="Ayame", setup=RANKED_SETUP))
    s = rc.parse_ranked(ayame.client.recv(ladder.K_RANKED))
    check(s["status"] == ladder.E_STALE and s["nonce"] == ayame.nonce, "an old nonce: %r" % s["name"])
    # clients of versions 2 and 3 (and a malformed one of 3: VERSION still)
    for old in (2, 3):
        ayame.client.send(rc.rank(ladder.A_HELLO, ayame.me, version=old))
        v = rc.parse_ranked(ayame.client.recv(ladder.K_RANKED))
        check(v["status"] == ladder.E_VERSION, "a RANK of version %d: %r" % (old, v["name"]))
    ayame.client.send(rc.rank(ladder.A_HELLO, ayame.me, version=3)[:200])
    v = rc.parse_ranked(ayame.client.recv(ladder.K_RANKED))
    check(v["status"] == ladder.E_VERSION, "a short RANK of version 3: %r" % v["name"])
    # an unsigned QUEUE (no signature at all)
    ayame.client.send(rc.rank(ladder.A_QUEUE, None, key=ayame.me.public, nonce=ayame.nonce, name="Ayame",
                              setup=RANKED_SETUP))
    u = rc.parse_ranked(ayame.client.recv(ladder.K_RANKED))
    check(u["status"] == ladder.E_BAD_SIGNATURE, "an unsigned QUEUE: %r" % u["name"])
    check(any("signature is not its key's" in line for line in server.lines), "a forgery not logged")
    return ayame


def test_ranked_names(server, ayame):
    """The rules of a name, and none taken that looks like another's."""
    other = Player(server, "x")
    for bad, why in (("Al", "too short"), ("A" * 16, "too long"), ("Ay@me", "a character"), (" Ayame", "a space"),
                     ("Ay  ame", "two spaces"), ("_Kei", "a separator first"), ("Admin", "a kept name"),
                     ("ReBushido", "a kept name")):
        r = other.say(ladder.A_NAME, name=bad)
        check(r["status"] == ladder.E_NAME_BAD, "the name %r (%s): %r" % (bad, why, r["name"]))
    for alike in ("Ayame", "AYAME", "ayame", "Ay_ame", "4yame", "Ay.a.me", "Ayarne"):
        r = other.say(ladder.A_NAME, name=alike)
        check(r["status"] == ladder.E_NAME_TAKEN, "%r beside Ayame's: %r" % (alike, r["name"]))
    check(other.say(ladder.A_NAME, name="Utsusemi")["status"] == 1, "a name of its own")
    # a rename frees the old name; the key keeps its rating
    check(other.say(ladder.A_NAME, name="Utsu")["player"] == "Utsu", "a rename")
    third = Player(server, "Utsusemi")
    check(third.say(ladder.A_NAME)["status"] == 1, "a name given up is free")
    check(ayame.say(ladder.A_NAME, name="ayame")["status"] == 1, "a player's own name in other letters")
    check(ayame.say(ladder.A_NAME, name="Ayame")["player"] == "Ayame", "and back")


def test_ranked_queue(server, state):
    """Pairing by rating and by round trip; never one's self; the meeting."""
    a, b, c = Player(server, "Bunta"), Player(server, "Chie"), Player(server, "Dai")
    for p in (a, b, c):
        check(p.say(ladder.A_NAME)["status"] == 1, "%s's name" % p.name)
    set_rating(state, a, 1500)
    set_rating(state, b, 1900)
    set_rating(state, c, 1560)
    for p in (a, b, c):
        check(p.queue()["what"] == ladder.W_QUEUED, "%s queues" % p.name)
    ma, mc = a.wait_match(), c.wait_match()
    check(ma is not None and mc is not None and ma["match"] == mc["match"], "Bunta (1500) and Dai (1560) paired")
    check(ma["role"] == 1 and mc["role"] == 2, "the one who waited longer hosts")
    check(ma["opponent"] == "Dai" and mc["opponent"] == "Bunta" and mc["opponent_rating"] == 1500,
          "each told the other's name and rating: %r" % ((ma["opponent"], mc["opponent"]),))
    check(ma["count"] == 3 and 0 <= ma["stage"] < ladder.STAGE_PLACES and ma["stage"] == mc["stage"],
          "the rule and the stage: %r" % ((ma["count"], ma["stage"], mc["stage"]),))
    time.sleep(1.0)
    check(b.stay()["what"] == ladder.W_QUEUED, "Chie (1900) paired at 340 apart")
    # far in round trips: not paired
    far = Player(server, "Eiko", rtt=400)
    check(far.say(ladder.A_NAME)["status"] == 1, "Eiko's name")
    set_rating(state, far, 1900)
    far.queue()
    time.sleep(1.2)
    check(far.stay()["what"] == ladder.W_QUEUED and b.stay()["what"] == ladder.W_QUEUED,
          "Eiko (400 ms) paired with Chie (20 ms)")
    check(b.say(ladder.A_LEAVE, token=b.token)["flags"] & ladder.F_QUEUED == 0, "LEAVE")
    far.say(ladder.A_LEAVE, token=far.token)
    # the match is met through the lobby by its ticket, as a room's
    host = Client(server)
    s = host.ask(rc.hello(rc.F_HOST | rc.F_TICKET, code=ma["code"], player="Bunta", setup=RANKED_SETUP,
                          secret=ma["ticket"]))
    check(s["detail"] == rc.S_WAITING and s["code"] == ma["code"], "the ranked match's host: %r" % s)
    wrong = Client(server).ask(rc.hello(rc.F_GUEST | rc.F_TICKET, code=ma["code"], setup=RANKED_SETUP,
                                        secret=bytes(16)))
    check(wrong["detail"] == rc.E_NO_ROOM, "a wrong ticket: %r" % wrong["name"])
    guest = Client(server)
    g = guest.ask(rc.hello(rc.F_GUEST | rc.F_TICKET, code=ma["code"], player="Dai", setup=RANKED_SETUP,
                           secret=mc["ticket"]))
    check(g["detail"] == rc.S_PUNCH and g["peer"] == host.address(), "the ranked match's guest: %r" % g["name"])
    return a, c, ma, mc


def expected(rating_a, rd_a, rating_b, rd_b, score_a):
    first = ladder.glicko2(rating_a, rd_a, ladder.START_VOLATILITY, [(rating_b, rd_b, score_a)], periods=0.0)
    second = ladder.glicko2(rating_b, rd_b, ladder.START_VOLATILITY, [(rating_a, rd_a, 1.0 - score_a)], periods=0.0)
    return round(first[0]), round(second[0])


def test_ranked_agree(server, state, a, c, ma, mc):
    """Two reports that agree: the match rated, by Glicko-2's numbers."""
    r = a.report(ma["match"], ladder.WON_FIRST)
    check(r["status"] == 1 and r["what"] == ladder.W_REPORTED and r["state"] == ladder.M_PLAYING,
          "the first report waits for the other: %r" % r)
    r2 = c.report(mc["match"], ladder.WON_FIRST)
    check(r2["state"] == ladder.M_RATED, "two reports alike: %r" % ladder.STATE_NAMES.get(r2["state"]))
    want = expected(1500, 60, 1560, 60, 1.0)
    got = a.outcome(ma["match"])
    check(got["before"] == 1500 and got["after"] == want[0] and r2["before"] == 1560 and r2["after"] == want[1],
          "the ratings: %r and %r, not %r" % ((got["before"], got["after"]), (r2["before"], r2["after"]), want))
    check(a.hello()["wins"] == 1 and c.hello()["losses"] == 1, "the win and the loss counted")
    # told again: the same answer, nothing rated twice
    again = c.report(mc["match"], ladder.WON_FIRST)
    check(again["state"] == ladder.M_RATED and again["after"] == want[1], "a report told twice")
    check(c.hello()["losses"] == 1, "a report told twice was counted twice")
    # a report of one not in the match
    stranger = Player(server, "Fumi")
    stranger.say(ladder.A_NAME)
    s = stranger.report(ma["match"], ladder.WON_SECOND)
    check(s["status"] == ladder.E_NO_MATCH, "a stranger's report: %r" % s["name"])
    return want


def test_ranked_dispute(server, state, a, c):
    """Reports that differ: held as disputed, unrated; the replays kept."""
    ma, mc = matched_pair(a, c)
    before = (a.hello()["rating"], c.hello()["rating"])
    a.report(ma["match"], ladder.WON_FIRST, digest=b"A" * 32)
    r = c.report(mc["match"], ladder.WON_FIRST, digest=b"C" * 32)
    check(r["state"] == ladder.M_DISPUTED and r["upload"] == 1, "digests that differ: %r" % r)
    check((a.hello()["rating"], c.hello()["rating"]) == before, "a disputed match was rated")
    # the replays, uploaded in chunks
    files = [("fight-1.rbr", os.urandom(2500)), ("fight-2.rbr", b"RBREPLAY" + bytes(900))]
    blob = rc.upload_blob(files)
    have = 0
    for _ in range(20):
        c.client.drain()
        c.client.send(rc.upload(c.me, c.token, mc["match"], have, len(blob), blob[have:have + ladder.UPLOAD_CHUNK]))
        u = rc.parse_ranked(c.client.recv(ladder.K_RANKED))
        check(u["status"] == 1, "UPLOAD: %r" % u["name"])
        have = u["have"]
        if have >= len(blob):
            break
    check(have == len(blob), "the upload stopped at %d of %d" % (have, len(blob)))
    path = os.path.join(state, "disputes", "match-%d-b.rbu" % mc["match"])
    check(os.path.isfile(path) and open(path, "rb").read() == blob, "the dispute's replays are not kept whole")
    out = os.path.join(state, "unpacked")
    made = ladder.unpack(path, out)
    check([open(p, "rb").read() for p in made] == [d for _, d in files], "the upload's files unpacked")
    shutil.rmtree(out)
    check(c.stay(mc["match"])["upload"] == 0, "an upload asked for again once kept")
    # too large a side
    big = a.stay(ma["match"])
    check(big["upload"] == 1, "the other side's upload is not asked for")
    a.client.send(rc.upload(a.me, a.token, ma["match"], 0, (4 << 20) + 1, b"RBRANKUP"))
    u = rc.parse_ranked(a.client.recv(ladder.K_RANKED))
    check(u["status"] == ladder.E_FULL, "an upload over its size: %r" % u["name"])
    return path


def test_ranked_pair_limit(server, a, c):
    """The same two, already twice today: not paired again."""
    for p in (a, c):
        p.queue()
    time.sleep(1.5)
    check(a.stay()["what"] == ladder.W_QUEUED and c.stay()["what"] == ladder.W_QUEUED,
          "the same pair paired a third time in a day")
    for p in (a, c):
        p.say(ladder.A_LEAVE, token=p.token)


def test_ranked_leaver(server, state):
    """A player who leaves mid-match loses it: said by both, or by one with
    the other gone; a quiet stayer's match disputed."""
    g, h = Player(server, "Goro"), Player(server, "Hana")
    for p in (g, h):
        p.say(ladder.A_NAME)
    mg, mh = matched_pair(g, h)
    g.report(mg["match"], ladder.WON_SECOND, reason=ladder.R_I_LEFT)
    r = h.report(mh["match"], ladder.WON_SECOND, reason=ladder.R_OTHER_LEFT)
    check(r["state"] == ladder.M_RATED and r["winner"] == ladder.WON_SECOND, "a leave both said: %r" % r)
    check(g.hello()["losses"] == 1 and h.hello()["wins"] == 1, "the leaver did not lose")
    # a leave in the last frames: the other's program saw the match decided
    # (whoever it says won), the leaver's own report concedes
    for leaver_first in (True, False):
        g2, h2 = Player(server, "Goro%d" % leaver_first), Player(server, "Hana%d" % leaver_first)
        for p in (g2, h2):
            p.say(ladder.A_NAME)
        m1, m2 = matched_pair(g2, h2)
        leaver, stayer = (g2, h2) if leaver_first else (h2, g2)
        number = m1["match"]
        conceded = ladder.WON_SECOND if leaver_first else ladder.WON_FIRST
        leaver.report(number, conceded, reason=ladder.R_I_LEFT)
        r = stayer.report(number, ladder.WON_FIRST if leaver_first else ladder.WON_SECOND)
        check(r["state"] == ladder.M_RATED and r["winner"] == conceded,
              "a leave as the match was decided: %r" % ladder.STATE_NAMES.get(r["state"]))
    # one report; the other never heard from again
    i, j = Player(server, "Isao"), Player(server, "Jun")
    for p in (i, j):
        p.say(ladder.A_NAME)
    mi, mj = matched_pair(i, j)
    i.report(mi["match"], ladder.WON_FIRST, reason=ladder.R_OTHER_LEFT)
    out = i.outcome(mi["match"], 6.0)
    check(out is not None and out["state"] == ladder.M_RATED and out["winner"] == ladder.WON_FIRST,
          "the gone player's match: %r" % (out and ladder.STATE_NAMES.get(out["state"])))
    # ... and again, with another who goes quiet: past --lone-wins-per-day
    # (1 here) a win on one report alone is disputed, not rated
    i2 = Player(server, "Jiro")
    i2.say(ladder.A_NAME)
    set_rating(state, i2, i.hello()["rating"])
    mi, _ = matched_pair(i, i2)
    i.report(mi["match"], ladder.WON_FIRST if i.last["role"] == 1 else ladder.WON_SECOND,
             reason=ladder.R_OTHER_LEFT)
    out = i.outcome(mi["match"], 6.0)
    check(out is not None and out["state"] == ladder.M_DISPUTED,
          "a second lone win in a day: %r" % (out and ladder.STATE_NAMES.get(out["state"])))
    # one report; the other still there and saying nothing of it
    k, m = Player(server, "Kei"), Player(server, "Mai")
    for p in (k, m):
        p.say(ladder.A_NAME)
    mk, mm = matched_pair(k, m)
    k.report(mk["match"], ladder.WON_FIRST)
    end = time.monotonic() + 6.0
    state_now = ladder.M_PLAYING
    while time.monotonic() < end and state_now == ladder.M_PLAYING:
        m.stay()
        state_now = k.stay(mk["match"])["state"]
        time.sleep(0.3)
    check(state_now == ladder.M_DISPUTED, "a report the other never made: %r" % ladder.STATE_NAMES.get(state_now))
    # both say the other left: disputed
    n, o = Player(server, "Nao"), Player(server, "Oto")
    for p in (n, o):
        p.say(ladder.A_NAME)
    mn, mo = matched_pair(n, o)
    n.report(mn["match"], ladder.WON_FIRST, reason=ladder.R_OTHER_LEFT)
    r = o.report(mo["match"], ladder.WON_SECOND, reason=ladder.R_OTHER_LEFT)
    check(r["state"] == ladder.M_DISPUTED, "each saying the other left: %r" % ladder.STATE_NAMES.get(r["state"]))
    # neither met: void
    p_, q = Player(server, "Ryo"), Player(server, "Sora")
    for p in (p_, q):
        p.say(ladder.A_NAME)
    mp, mq = matched_pair(p_, q)
    p_.report(mp["match"], ladder.WON_NONE, reason=ladder.R_NOT_MET)
    r = q.report(mq["match"], ladder.WON_NONE, reason=ladder.R_NOT_MET)
    check(r["state"] == ladder.M_VOID, "a match never met: %r" % ladder.STATE_NAMES.get(r["state"]))
    # a report of another rule than the ladder's
    t, u = Player(server, "Taro"), Player(server, "Uta")
    for p in (t, u):
        p.say(ladder.A_NAME)
    mt, mu = matched_pair(t, u)
    t.report(mt["match"], ladder.WON_FIRST, count=1)
    r = u.report(mu["match"], ladder.WON_FIRST, count=1)
    check(r["state"] == ladder.M_DISPUTED, "a match of another rule: %r" % ladder.STATE_NAMES.get(r["state"]))


def test_ranked_ladder_pages(server, ayame):
    top = ayame.say(ladder.A_LADDER, arg=1, arg2=ladder.L_TOP)
    names = [e["player"] for e in top["entries"]]
    check(top["what"] == ladder.W_LADDER and "Bunta" in names and "Dai" in names and "Ayame" not in names,
          "the ladder's top: %r" % names)
    ratings = [e["rating"] for e in top["entries"]]
    check(ratings == sorted(ratings, reverse=True) and [e["rank"] for e in top["entries"]] ==
          list(range(1, len(names) + 1)), "the ladder's order: %r" % top["entries"])
    recent = ayame.say(ladder.A_LADDER, arg2=ladder.L_RECENT)
    entries = recent["entries"]
    check(len(entries) == 8 and all(e["state"] != ladder.M_PLAYING for e in entries) and
          [e["when"] for e in entries] == sorted((e["when"] for e in entries), reverse=True) and
          any(e["state"] == ladder.M_RATED and e["delta_a"] == -e["delta_b"] != 0 for e in entries) and
          any(e["state"] == ladder.M_DISPUTED for e in entries),
          "the recent matches: %r" % entries)


def test_ranked_restart(state):
    """What is kept survives the server's end and start: the names, the
    ratings, a match being played, which is reported after the start."""
    server = ranked_server(state)
    try:
        a, b = Player(server, "Vic"), Player(server, "Wen")
        for p in (a, b):
            p.say(ladder.A_NAME)
        ma, mb = matched_pair(a, b)
        a.report(ma["match"], ladder.WON_SECOND)
        server.stop()
    finally:
        server.kill()
    server = ranked_server(state)
    try:
        check(any("ladder is" in line for line in server.lines), "no ladder line at the start")
        again = Player(server, "Vic", seed=a.me.seed)
        h = again.hello()
        check(h["flags"] & ladder.F_REGISTERED and h["player"] == "Vic", "the name after a restart: %r" % h)
        other = Player(server, "Wen", seed=b.me.seed)
        r = other.report(mb["match"], ladder.WON_SECOND)
        check(r["state"] == ladder.M_RATED, "a match reported across a restart: %r" %
              ladder.STATE_NAMES.get(r["state"]))
        taken = Player(server, "Vic")
        check(taken.say(ladder.A_NAME)["status"] == ladder.E_NAME_TAKEN, "a name held across a restart")
        server.stop()
    finally:
        server.kill()


def test_ranked_backup(state):
    folder = os.path.join(state, "backups")
    made = sorted(n for n in os.listdir(folder) if n.endswith(".sqlite"))
    check(made, "no backup in %s" % folder)
    check(len(made) <= 2, "more backups kept than asked: %r" % made)
    copy = sqlite3.connect(os.path.join(folder, made[-1]))
    try:
        names = {row[0] for row in copy.execute("SELECT name FROM players")}
        mode = copy.execute("PRAGMA integrity_check").fetchone()[0]
    finally:
        copy.close()
    check(mode == "ok" and "Bunta" in names and "Dai" in names, "the backup holds %r (%s)" % (sorted(names), mode))
    check(not any(n.endswith(".part") for n in os.listdir(folder)), "a backup half made is left")


def test_ranked_limits(state):
    """New identities a day, the requests' rate, the signed requests' rate,
    and two of one address never paired."""
    server = Server("--state", state, "--identities-per-day", "2", "--ranked-rate", "20", "--signed-rate", "2",
                    v6=False)
    try:
        made = []
        for name in ("Lim1", "Lim2", "Lim3"):
            p = Player(server, name)
            made.append(p.say(ladder.A_NAME)["status"])
            time.sleep(0.6)
        check(made[:2] == [1, 1] and made[2] == ladder.E_TOO_MANY, "new identities from one address: %r" % made)
        flood = Player(server, "Flood")
        got = []
        for _ in range(60):
            flood.client.send(rc.rank(ladder.A_HELLO, flood.me))
        while True:
            reply = flood.client.recv(ladder.K_RANKED, 0.3)
            if reply is None:
                break
            got.append(rc.parse_ranked(reply)["status"])
        check(got.count(1) <= 45 and ladder.E_RATE_LIMITED in got and got.count(ladder.E_RATE_LIMITED) <= 2,
              "60 HELLOs at once: %d answered, %d refused" % (got.count(1), got.count(ladder.E_RATE_LIMITED)))
        time.sleep(2.5)
        signed = []
        for _ in range(12):
            flood.client.send(rc.rank(ladder.A_NAME, flood.me, nonce=flood.hello()["nonce"], name="Flood",
                                      setup=RANKED_SETUP))
            reply = flood.client.recv(ladder.K_RANKED, 0.3)
            signed.append(rc.parse_ranked(reply)["status"] if reply else None)
        check(signed.count(ladder.E_RATE_LIMITED) + signed.count(None) >= 3, "12 signed at once: %r" % signed)
        # a nonce given to one address, used from another (a forged
        # source): STALE before its signature is checked
        time.sleep(2.5)
        nonce = flood.hello()["nonce"]
        forger = Client(server)
        forger.send(rc.rank(ladder.A_NAME, flood.me, nonce=nonce, name="Flood", setup=RANKED_SETUP))
        reply = forger.recv(ladder.K_RANKED)
        check(reply is not None and rc.parse_ranked(reply)["status"] == ladder.E_STALE,
              "a nonce from another address: %r" % (reply and rc.parse_ranked(reply)["name"]))
        check(rc.parse_ranked(reply)["nonce"] != nonce, "the forger's address was given the other's nonce")
        server.stop()
    finally:
        server.kill()
    # the server's own budget of signatures checked, whatever the keys
    # and addresses: many keys, each with its own nonce, at once
    budget_state = state + "-budget"
    server = Server("--state", budget_state, "--identities-per-day", "1000", "--ranked-rate", "100000",
                    "--signed-rate", "100000", "--verify-rate", "5", v6=False)
    try:
        keys = [Player(server, "Many%d" % i) for i in range(30)]
        for k in keys:
            k.nonce = k.hello()["nonce"]
        for k in keys:
            k.client.send(rc.rank(ladder.A_NAME, k.me, nonce=k.nonce, name=k.name, setup=RANKED_SETUP))
        answers = []
        for k in keys:
            reply = k.client.recv(ladder.K_RANKED, 0.5)
            answers.append(rc.parse_ranked(reply)["status"] if reply else None)
        refused = answers.count(ladder.E_RATE_LIMITED) + answers.count(None)
        check(refused >= 18 and answers.count(1) >= 5,
              "30 keys' signed requests at once with --verify-rate 5: %r" % answers)
        server.stop()
    finally:
        server.kill()
        shutil.rmtree(budget_state, ignore_errors=True)
    # the same address: not paired, where the server is a public one's
    other_state = state + "-one-address"
    server = Server("--state", other_state, "--identities-per-day", "10", v6=False)
    try:
        x, y = Player(server, "Xan"), Player(server, "Yui")
        for p in (x, y):
            p.say(ladder.A_NAME)
            time.sleep(0.6)
            p.queue()
        time.sleep(1.5)
        check(x.stay()["what"] == ladder.W_QUEUED and y.stay()["what"] == ladder.W_QUEUED,
              "two of one address paired")
        server.stop()
    finally:
        server.kill()
        shutil.rmtree(other_state, ignore_errors=True)


# --- the owner's disputes.py -------------------------------------------------

DISPUTES = os.path.join(HERE, "disputes.py")

# The port's --replay-check as disputes.py runs it, for a test with no disc:
# it reads the replay's META and says what the port says, the winner "by its
# state" being META's `truth` (a test's own key; the port's is its playback),
# and a DESYNC where META says `broken 1`.
FAKE_PORT = r'''
import struct, sys
path = sys.argv[sys.argv.index("--replay-check") + 1]
data = open(path, "rb").read()
meta, at = {}, 12
while at + 8 <= len(data):
    tag, size = data[at:at + 4], struct.unpack_from("<I", data, at + 4)[0]
    if tag == b"META":
        for line in data[at + 8:at + 8 + size].decode().splitlines():
            meta[line.split(" ", 1)[0]] = line.split(" ", 1)[1]
    at += 8 + size
if meta.get("broken") == "1":
    sys.stderr.write("replay: %s: DESYNC at frame 30: the state's hash is 1, recorded 2\n" % path)
    sys.exit(1)
sys.stderr.write("replay: %s: %s frames played, %d hashes the same as recorded, the winner by its state %s\n"
                 % (path, meta["frames"], int(meta["frames"]) // 30 + 1, meta.get("truth", meta["winner"])))
'''


def replay_file(fight, winner, truth=None, broken=False, start=None):
    """A replay as the port writes one (RBREPLAY, META, HASH, END), with
    the test's own keys for FAKE_PORT."""
    meta = "date 2026-11-25 20:%02d:00\nwinner %d\nframes 900\nstart_count %d\nstart_hash %s\nonline 2\n" \
           "unfinished 0\n" % (fight, winner, 1000 * fight, start or "%016X" % (0xABC000 + fight))
    if truth is not None:
        meta += "truth %d\n" % truth
    if broken:
        meta += "broken 1\n"
    hashes = struct.pack("<II", 31, 30) + struct.pack("<Q", 0x5EED + fight) * 31

    def chunk(tag, data):
        return tag + struct.pack("<I", len(data)) + data

    return b"RBREPLAY" + struct.pack("<I", 2) + chunk(b"META", meta.encode()) + chunk(b"HASH", hashes) + \
        chunk(b"END ", b"")


def upload_all(player, match, files):
    """A side's replays uploaded whole, in chunks."""
    blob = rc.upload_blob(files)
    have = 0
    for _ in range(len(blob) // ladder.UPLOAD_CHUNK + 5):
        player.client.drain()
        player.client.send(rc.upload(player.me, player.token, match, have, len(blob),
                                     blob[have:have + ladder.UPLOAD_CHUNK]))
        u = rc.parse_ranked(player.client.recv(ladder.K_RANKED))
        check(u["status"] == 1, "%s's UPLOAD: %r" % (player.name, u["name"]))
        have = u["have"]
        if have >= len(blob):
            return
    raise Failure("%s's upload stopped at %d of %d" % (player.name, have, len(blob)))


def disputes(state, *words, ok=True):
    """disputes.py run as the owner runs it: its output."""
    done = subprocess.run([sys.executable, DISPUTES, "--state", state] + list(words), stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, timeout=120)
    text = done.stdout.decode("utf-8", "replace")
    check((done.returncode == 0) == ok, "disputes.py %s ended %d: %s" % (" ".join(words), done.returncode, text))
    return text


def disputed_match(server, first, second, winners):
    """Two new players, a match between them reported with different
    winners: disputed, its number and their Players."""
    a, b = Player(server, first), Player(server, second)
    for p in (a, b):
        r = p.say(ladder.A_NAME)
        check(r["status"] == 1, "%s's name: %s" % (p.name, ladder.ERROR_NAMES.get(r["status"], r["status"])))
    ma, mb = matched_pair(a, b)
    a.report(ma["match"], winners[0])
    r = b.report(mb["match"], winners[1])
    check(r["state"] == ladder.M_DISPUTED, "%s and %s's reports: %r" % (first, second, r))
    return ma["match"], a, b


def test_disputes(server, state):
    """disputes.py beside the running server: a dispute listed, both sides'
    replays checked (the port stood in for), settled as the replays show
    (rated, the server telling the players so) and another settled void
    from an export's folder; neither settled twice."""
    work = os.path.join(state, "disputes-test")
    os.makedirs(work)
    port = os.path.join(work, "fake_port.py")
    with open(port, "w") as f:
        f.write(FAKE_PORT)
    image = os.path.join(work, "disc.cue")
    with open(image, "w") as f:
        f.write("a disc's stand-in\n")
    # Ivo (the first) won 3 to 1 by the game's state; Ryu's report says he
    # won, his files' META says so too, but their playback does not
    number, ivo, ryu = disputed_match(server, "Ivo", "Ryu", (ladder.WON_FIRST, ladder.WON_SECOND))
    states = [0, 1, 0, 0]
    upload_all(ivo, number, [("fight-%d.rbr" % (i + 1), replay_file(i + 1, w)) for i, w in enumerate(states)])
    upload_all(ryu, number, [("fight-%d.rbr" % (i + 1), replay_file(i + 1, 1, truth=w)) for i, w in
                             enumerate(states)])
    listed = disputes(state, "list")
    check("match %d" % number in listed and "Ivo's replays: match-%d-a.rbu" % number in listed and
          "the reports name different winners" in listed, "list: %s" % listed)
    before = (ivo.hello()["rating"], ryu.hello()["rating"])
    verdict_path = os.path.join(work, "verdict.json")
    said = disputes(state, "check", str(number), "--image", image, "--program", port, "--save", verdict_path)
    verdict = json.load(open(verdict_path))
    check(verdict["sides"]["a"]["wins"] == [3, 1] and verdict["sides"]["b"]["wins"] == [3, 1] and
          verdict["suggest"]["winner"] == "first" and verdict["reports"]["a"]["borne_out"] is True and
          verdict["reports"]["b"]["borne_out"] is False and verdict["same_fights"]["alike"] == 4,
          "the check of match %d: %s" % (number, said))
    check("Ryu's report (decided, winner second): NOT borne out" in said and "the file says 1" in said,
          "the check's words: %s" % said)
    # settled as the replays show, while the server runs
    done = disputes(state, "resolve", str(number), "--winner", "replays", "--verdict", verdict_path, "--reason",
                    "both sides' replays show Ivo winning 3 to 1", "--yes")
    want = expected(before[0], 350, before[1], 350, 1.0)
    got = ivo.outcome(number)
    check(got is not None and got["state"] == ladder.M_RATED and got["winner"] == ladder.WON_FIRST and
          got["after"] == want[0], "the server's word on settled match %d: %r (%s)" % (number, got, done))
    check(ryu.hello()["rating"] == want[1] and ivo.hello()["wins"] == 1 and ryu.hello()["losses"] == 1,
          "the ratings after settling: %r, not %r" % ((ivo.hello()["rating"], ryu.hello()["rating"]), want))
    shown = disputes(state, "show", str(number))
    check("settled" in shown and "both sides' replays show Ivo" in shown and "Ivo's replays show: 3 to 1" in shown,
          "show: %s" % shown)
    disputes(state, "resolve", str(number), "--void", "--reason", "again", "--yes", ok=False)
    # another, void: Sen uploaded nothing, Tae's replays do not hold
    number2, sen, tae = disputed_match(server, "Sen", "Tae", (ladder.WON_SECOND, ladder.WON_FIRST))
    upload_all(tae, number2, [("fight-1.rbr", replay_file(1, 1)), ("fight-2.rbr", replay_file(2, 1, broken=True))])
    out = os.path.join(work, "export-%d" % number2)
    disputes(state, "export", str(number2), "--out", out)
    check(sorted(os.listdir(out)) == ["b.rbu", "match.json"], "the export: %r" % os.listdir(out))
    said = disputes(state, "check", "--from", out, "--image", image, "--program", port)
    check("DOES NOT HOLD: DESYNC" in said and "Sen's replays: none uploaded" in said and "void" in said,
          "the check of an export: %s" % said)
    disputes(state, "resolve", str(number2), "--winner", "replays", "--image", image, "--program", port, "--reason",
             "x", "--yes", ok=False)
    disputes(state, "resolve", str(number2), "--void", "--reason", "Sen sent nothing, Tae's replays desync",
             "--yes")
    got = sen.outcome(number2)
    check(got is not None and got["state"] == ladder.M_VOID, "settled void: %r" % got)
    check(sen.hello()["rating"] == 1500 and tae.hello()["rating"] == 1500, "a void match rated")
    db = sqlite3.connect(os.path.join(state, "ladder.sqlite"), timeout=5)
    try:
        rows = db.execute("SELECT match, state, winner, reason, was FROM settled ORDER BY match").fetchall()
    finally:
        db.close()
    check([(r[0], r[1], r[2]) for r in rows] == [(number, ladder.M_RATED, ladder.WON_FIRST),
                                                 (number2, ladder.M_VOID, ladder.WON_NONE)] and
          rows[1][3].startswith("Sen sent nothing") and rows[0][4] == "the reports name different winners",
          "the store's settlings: %r" % rows)
    listed = disputes(state, "list", "--all")
    check("match %d" % number not in listed.split("settled")[0] and "2 settled" in listed, "list --all: %s" % listed)
    shutil.rmtree(work)


def schema_one_store(folder):
    """A store as the server of schema 1 made it: its tables, a player each
    side of a disputed match with its replays' row."""
    os.makedirs(os.path.join(folder, "disputes"))
    db = sqlite3.connect(os.path.join(folder, "ladder.sqlite"))
    db.executescript(ladder.TABLES)
    db.execute("INSERT INTO meta VALUES ('schema', '1')")
    db.execute("INSERT INTO meta VALUES ('nonce_secret', ?)", ("ab" * 32,))
    now = int(time.time()) - 3600
    a, b = rc.Identity(), rc.Identity()
    for key, name in ((a.public, "Old"), (b.public, "Older")):
        db.execute("INSERT INTO players (key, name, folded, rating, rd, volatility, created, seen) "
                   "VALUES (?, ?, ?, 1500, 350, 0.06, ?, ?)", (key, name, ladder.fold(name), now, now))
    db.execute("INSERT INTO matches (id, a, b, created, state, why, rule, count, stage) VALUES (5, ?, ?, ?, ?, "
               "'the reports name different winners', ?, 3, 4)", (a.public, b.public, now, ladder.M_DISPUTED,
                                                                  ladder.RULE_FIRST_TO))
    db.commit()
    db.close()


def test_schema_migration():
    """A store of schema 1 (the server of lobby 4's): disputes.py will not
    touch it; the server migrates it as it starts, a copy kept before, every
    row kept; disputes.py then settles its dispute; a store of a newer
    schema is refused."""
    state = tempfile.mkdtemp(prefix="rebushido-schema-")
    try:
        schema_one_store(state)
        said = disputes(state, "list", ok=False)
        check("schema 1" in said and "migrates it" in said, "disputes.py on a store of schema 1: %s" % said)
        server = ranked_server(state)
        try:
            check(any("migrated from schema 1 to 2" in line for line in server.lines),
                  "no migration line: %r" % server.lines[:4])
            p = Player(server, "Old")
            check(p.hello()["status"] == 1, "the server on a migrated store")
            server.stop()
        finally:
            server.kill()
        db = sqlite3.connect(os.path.join(state, "ladder.sqlite"))
        try:
            schema = db.execute("SELECT value FROM meta WHERE key = 'schema'").fetchone()[0]
            players = db.execute("SELECT COUNT(*) FROM players").fetchone()[0]
            match = db.execute("SELECT state, why FROM matches WHERE id = 5").fetchone()
            secret = db.execute("SELECT value FROM meta WHERE key = 'nonce_secret'").fetchone()[0]
        finally:
            db.close()
        check(schema == "2" and players == 2 and match == (ladder.M_DISPUTED, "the reports name different winners")
              and secret == "ab" * 32, "the store after migrating: %r" % ((schema, players, match, secret),))
        copies = [n for n in os.listdir(os.path.join(state, "backups")) if n.startswith("before-schema-2-from-1-")]
        check(len(copies) == 1, "the copy before migrating: %r" % os.listdir(os.path.join(state, "backups")))
        db = sqlite3.connect(os.path.join(state, "backups", copies[0]))
        try:
            check(db.execute("SELECT value FROM meta WHERE key = 'schema'").fetchone()[0] == "1" and
                  db.execute("SELECT COUNT(*) FROM matches").fetchone()[0] == 1, "the copy is not the store before")
        finally:
            db.close()
        said = disputes(state, "resolve", "5", "--winner", "second", "--reason", "by hand, after migrating", "--yes")
        check("Older won" in said and "settled: rated" in said, "settling on a migrated store: %s" % said)
        store = ladder.Store(state, server=False)
        try:
            check(store.match(5)["state"] == ladder.M_RATED and store.settled(5)["reason"] ==
                  "by hand, after migrating", "the settling on a migrated store")
            store.db.execute("UPDATE meta SET value = '3' WHERE key = 'schema'")
        finally:
            store.close()
        try:
            ladder.Store(state).close()
            raise Failure("a store of a newer schema was opened")
        except SystemExit as refused:
            check("newer schema (3)" in str(refused), "the refusal: %s" % refused)
    finally:
        shutil.rmtree(state, ignore_errors=True)


def test_ranked_off():
    """No --state: ranked play is off, and says so."""
    server = Server(v6=False)
    try:
        p = Player(server, "Zen")
        check(p.hello()["status"] == ladder.E_DISABLED, "a server with no store")
        server.stop()
    finally:
        server.kill()


def ranked_server_tests():
    check(not ladder.self_test(), "ladder.py's self-test: %r" % ladder.self_test())
    (r, rd, vol, games), want = ladder.GLICKO_EXAMPLE
    got = ladder.glicko2(r, rd, vol, games)
    check(abs(got[0] - 1464.06) < 0.01 and abs(got[1] - 151.52) < 0.01 and abs(got[2] - 0.05999) < 0.00001,
          "Glicko-2's worked example: %r" % (got,))
    state = tempfile.mkdtemp(prefix="rebushido-ladder-")
    try:
        server = ranked_server(state)
        try:
            ayame = test_ranked_identity(server, state)
            test_ranked_names(server, ayame)
            a, c, ma, mc = test_ranked_queue(server, state)
            test_ranked_agree(server, state, a, c, ma, mc)
            test_ranked_dispute(server, state, a, c)
            test_ranked_pair_limit(server, a, c)
            test_ranked_leaver(server, state)
            test_ranked_ladder_pages(server, ayame)
            test_disputes(server, state)
            time.sleep(1.2)
            server.stop()
        finally:
            server.kill()
        test_ranked_backup(state)
        test_ranked_restart(state)
        test_ranked_limits(state)
        test_ranked_off()
        test_schema_migration()
    finally:
        shutil.rmtree(state, ignore_errors=True)


# --- the limits --------------------------------------------------------------


def limits_default():
    """Rooms per IP, HELLO and LIST rates; and the log holds counts only."""
    server = Server("--stats-interval", "0.3", v6=False)
    try:
        hosts = [Client(server) for _ in range(4)]
        made = []
        for h in hosts[:3]:
            s = h.ask(host_hello())
            check(s["detail"] == rc.S_WAITING, "rooms per IP: one of the first three refused")
            made.append(s["code"])
        s = hosts[3].ask(host_hello())
        check(s and s["detail"] == rc.E_RATE_LIMITED, "a 4th room from one IP: %r" % (s and s["name"]))
        time.sleep(1.1)
        # HELLO: 30 a second, then dropped but for one RATE_LIMITED a second.
        blaster = hosts[0]
        blaster.drain()
        for _ in range(100):
            blaster.send(host_hello())
        answers = []
        while True:
            got = blaster.recv(rc.K_STATE, 0.3)
            if got is None:
                break
            answers.append(rc.parse_state(got)["detail"])
        waiting = answers.count(rc.S_WAITING)
        limited = answers.count(rc.E_RATE_LIMITED)
        check(20 <= waiting <= 33 and 1 <= limited <= 2, "HELLO limit: %d answered, %d RATE_LIMITED" % (waiting, limited))
        # LIST: 10 a second, the rest dropped.
        time.sleep(1.1)
        lister = Client(server)
        for _ in range(50):
            lister.send(rc.list_rooms(0))
        n = 0
        while lister.recv(rc.K_ROOMS, 0.3) is not None:
            n += 1
        check(5 <= n <= 12, "LIST limit: %d answered" % n)
        time.sleep(0.5)
        server.stop()
        quiet = [line for line in server.lines if "listening on" not in line]
        check(any(line.startswith("rooms 3,") for line in quiet), "no count line with the rooms: %r" % quiet)
        for line in quiet:
            check("127.0.0.1" not in line and not any(code in line for code in made), "the log names an address or code: %r" % line)
    finally:
        server.kill()


def limits_creations():
    server = Server("--rooms-per-ip", "100", "--creations-per-min", "6", v6=False)
    try:
        for i in range(6):
            s = Client(server).ask(host_hello())
            check(s["detail"] == rc.S_WAITING, "creation %d refused" % (i + 1))
        s = Client(server).ask(host_hello())
        check(s["detail"] == rc.E_RATE_LIMITED, "a 7th creation in a minute: %r" % s["name"])
        server.stop()
    finally:
        server.kill()


def limits_server_full():
    server = Server("--max-rooms", "2", "--rooms-per-ip", "10", v6=False)
    try:
        for _ in range(2):
            check(Client(server).ask(host_hello())["detail"] == rc.S_WAITING, "a room under the limit")
        s = Client(server).ask(host_hello())
        check(s["detail"] == rc.E_SERVER_FULL, "a room over --max-rooms: %r" % s["name"])
        server.stop()
    finally:
        server.kill()


def limits_wrong_passwords():
    block = 1.0
    server = Server("--wrong-password-block", str(block), v6=False)
    try:
        salt = os.urandom(16)
        verifier = rc.verifier(salt, "kabuto")
        host = Client(server)
        code = host.ask(host_hello(salt=salt, secret=verifier))["code"]
        guest = Client(server)
        challenge = guest.ask(guest_hello(code))["challenge"]
        bad = rc.proof(rc.verifier(salt, "nope"), challenge)
        for i in range(5):
            s = guest.ask(guest_hello(code, secret=bad))
            check(s["detail"] == rc.E_WRONG_PASSWORD, "wrong password %d: %r" % (i + 1, s["name"]))
        s = guest.ask(guest_hello(code, secret=rc.proof(verifier, challenge)))
        check(s and s["detail"] == rc.E_RATE_LIMITED, "after 5 wrong passwords: %r" % (s and s["name"]))
        s = guest.ask(guest_hello(code), 0.3)
        check(s is None, "RATE_LIMITED more than once a second")
        time.sleep(block + 0.2)
        s = guest.ask(guest_hello(code))
        check(s["detail"] == rc.S_PASSWORD, "after the block: %r" % s["name"])
        s = guest.ask(guest_hello(code, secret=rc.proof(verifier, s["challenge"])))
        check(s["detail"] == rc.S_PUNCH, "the right password after the block: %r" % s["name"])
        server.stop()
    finally:
        server.kill()


def limits_relay():
    server = Server("--relay-only", "--relay-datagram-rate", "50", "--relay-byte-rate", "20000", v6=False)
    try:
        host, guest, code, _ = pair(server, want=rc.S_RELAYED)
        for _ in range(200):
            host.send(rc.header(5) + bytes(8))
        n = 0
        while guest.recv(None, 0.3) is not None:
            n += 1
        check(30 <= n <= 60, "datagram limit: %d of 200 relayed" % n)
        time.sleep(1.2)
        for _ in range(40):
            host.send(rc.header(5) + bytes(992))
            time.sleep(0.002)
        n = 0
        while guest.recv(None, 0.3) is not None:
            n += 1
        check(10 <= n <= 24, "byte limit: %d of 40 KB-sized datagrams relayed" % n)
        server.stop()
    finally:
        server.kill()


def main():
    start = time.monotonic()
    tests = [main_server, groups_server, fours_server, limits_default, limits_creations, limits_server_full,
             limits_wrong_passwords, limits_relay, test_feed_budget, ranked_server_tests]
    for test in tests:
        try:
            test()
        except Failure as failure:
            print("FAILED in %s: %s" % (test.__name__, failure))
            return 1
        print("  %s ok" % test.__name__)
    print("OK (%.1f s%s)" % (time.monotonic() - start, "" if IPV6 else ", IPv6 skipped: none here"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
