#!/usr/bin/env python3
"""A pretend FM-1 for QEMU: a class-compliant USB MIDI device over the usbredir protocol.
   usb_fm1.py PORT KIND command...   KIND is C or I. The command takes the MIDI bytes sent to the FM-1 on
   stdin and writes what it sends back on stdout, a length byte before each message.
   Its sound, stereo in 24 bits at 44.1 kHz as the FM-1 sends it, is a tone left and another right with a click every
   second; PPM=100 runs its clock that much fast."""
import math, os, select, socket, struct, subprocess, sys, time
port, kind, cmd = int(sys.argv[1]), sys.argv[2].encode(), sys.argv[3:]
L = lambda *b: bytes([len(b) + 1, *b])
EP = lambda a: L(5, a, 2, 64, 0, 0, 0, 0) + L(0x25, 1, 1, 1 if a < 128 else 3)
ms = L(0x24, 1, 0, 1, 7 + 6 + 6 + 9 + 9, 0) + L(0x24, 2, 1, 1, 0) + L(0x24, 2, 2, 2, 0) + L(0x24, 3, 1, 3, 1, 2, 1, 0) + L(0x24, 3, 2, 4, 1, 1, 1, 0)
ac = L(0x24, 2, 4, 1, 2, 0, 2, 3, 0, 0, 0) + L(0x24, 6, 5, 4, 1, 3, 0, 0, 0) + L(0x24, 3, 6, 1, 1, 0, 5, 0)     # the FM-1's own: what it plays, its volume, USB
body = (L(4, 0, 0, 0, 1, 1, 0, 0) + L(0x24, 1, 0, 1, 10 + len(ac), 0, 2, 1, 2) + ac + L(4, 1, 0, 2, 1, 3, 0, 0) + ms + EP(1) + EP(0x81)
        + L(4, 2, 0, 0, 1, 2, 0, 0) + L(4, 2, 1, 1, 1, 2, 0, 0) + L(0x24, 1, 6, 1, 1, 0) + L(0x24, 2, 1, 2, 3, 24, 1, 0x44, 0xac, 0)
        + L(5, 0x83, 5, 14, 1, 1, 0, 0) + L(0x25, 1, 0, 0, 0, 0))
CONF = L(2, *struct.pack('<H', 9 + len(body)), 3, 1, 0, 0x80, 50) + body
DEV = L(1, 0, 2, 0, 0, 0, 64, 0x34, 0x12, 0x01, 0xf1, 0, 1, 1, 2, 0, 1)
STR = {0: b'\x09\x04', 1: 'M-VAVE'.encode('utf-16le'), 2: 'FM1 Community'.encode('utf-16le')}

sk = socket.create_connection(("127.0.0.1", port))
sk.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
def send(t, i, data): sk.sendall(struct.pack('<IIQ' if t else '<III', t, len(data), i) + data)     # the hello has short ids
send(0, 0, b'pretend FM-1'.ljust(64, b'\0') + struct.pack('<I', 1 << 1 | 1 << 4 | 1 << 5 | 1 << 6))
idx = lambda a: (a & 0x80) >> 3 | a & 15
types = [255] * 32; types[0] = types[16] = 0; types[idx(1)] = types[idx(0x81)] = 2
ifn = [0] * 32; ifn[1] = ifn[17] = 1; mps = [0] * 32; mps[0] = mps[16] = mps[1] = mps[17] = 64
alts = [0] * 32
def layout():
    a = alts[2]
    send(4, 0, struct.pack('<I', 3) + bytes([0, 1, 2] + [0] * 29) + bytes([1, 1, 1] + [0] * 29) + bytes([1, 3, 2] + [0] * 29) + bytes(32))
    types[idx(0x83)] = 1 if a else 255; mps[idx(0x83)] = 270 if a else 0; ifn[idx(0x83)] = 2 if a else 0
    send(5, 0, bytes(types) + bytes([1 if k == idx(0x83) and a else 0 for k in range(32)]) + bytes(ifn) + struct.pack('<32H', *mps))
layout()
send(1, 0, struct.pack('<BBBBHHH', 1, 0, 0, 0, 0x1234, 0xf101, 0x100))
fm1 = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE)
fo = fm1.stdout.fileno(); os.set_blocking(fo, False)
rx, raw, out, wait, hs = b'', b'', bytearray(), [], 12
def pack(m):                              # MIDI bytes to 4-byte USB events
    r = b''
    while len(m) > 3: r += b'\x04' + m[:3]; m = m[3:]
    return r + bytes([4 + len(m)]) + m.ljust(3, b'\0')
def pump():
    while wait and out:
        i, n = wait.pop(0); d = bytes(out[:min(n, 64)]); del out[:len(d)]
        send(101, i, struct.pack('<BBHIH', 0x81, 0, len(d), 0, 0) + d)
        if os.environ.get('CLOCK') and b'\x0f\xf8' in d: print('%.4f f8 sent' % time.monotonic(), d.count(b'\x0f\xf8'), flush=True)
vol = 127                                 # as the FM-1's: 0 to 127, and 0 is silence, though USB calls that 0 to 0.5 dB
iso_t0, iso_n, iso_f, HZ = None, 0, 0, 44100 * (1 + float(os.environ.get('PPM', 0)) * 1e-6)
TONE = (440, 550) if kind == b'C' else (660, 880)
def frames(at, n):
    r = bytearray()
    for k in range(at, at + n):
        x = k % 44100
        for f in TONE: r += int(8388607 * (.8 if x < 8 else .2 * math.sin(2 * math.pi * f * x / 44100))).to_bytes(3, 'little', signed=True)
    return bytes(r)
TABLE = frames(0, 44100) * 2
def sound():                              # a packet a millisecond, as many frames as its clock has made
    global iso_n, iso_f
    while iso_t0 is not None and iso_n < (time.monotonic() - iso_t0) * 1000:
        iso_n += 1; n = int(iso_n * HZ / 1000) - iso_f; at = iso_f % 44100; iso_f += n
        send(102, iso_n, struct.pack('<BBH', 0x83, 0, n * 6) + (TABLE[at * 6:(at + n) * 6] if vol else bytes(n * 6)))
CLOCK, linked, beat, n_clk = os.environ.get('CLOCK'), 0, 0, 0
while True:
    sound()
    rd = [sk] + ([fo] if len(out) < 4096 else [])
    # with CLOCK=fake: CUdGEL's side of the link, a clock every 17 ms and a kick a beat. With CLOCK set, IKLwA's side prints what came, and when
    if CLOCK == 'fake' and kind == b'C' and time.monotonic() < linked:
        if beat < time.monotonic() - 1: beat = time.monotonic(); n_clk = 0; out.extend(b'\x0f\xfa\0\0')
        while beat <= time.monotonic():
            out.extend(b'\x0f\xf8\0\0')
            if n_clk % 24 == 0: out.extend(b'\x09\x99\x24\x64')
            n_clk += 1; beat += .017
        pump()
    for f in select.select(rd, [], [], .001 if iso_t0 is not None else .002 if CLOCK else None)[0]:
        if f is sk:
            d = sk.recv(65536)
            if not d: fm1.kill(); sys.exit()
            rx += d
            while len(rx) >= hs:
                t, n, i = struct.unpack('<III' if hs == 12 else '<IIQ', rx[:hs])
                if len(rx) < hs + n: break
                p, rx, hs = rx[hs:hs + n], rx[hs + n:], 16
                if t == 6: send(8, i, bytes([0, p[0]]))
                elif t == 7: send(8, i, bytes([0, 1]))
                elif t == 9: alts[p[0]] = p[1]; layout(); send(11, i, bytes([0, p[0], p[1]]))
                elif t == 10: send(11, i, bytes([0, p[0], alts[p[0]]]))
                elif t == 12: iso_t0 = time.monotonic(); iso_n = iso_f = 0; send(14, i, bytes([0, p[0]])); print('sound on', flush=True)
                elif t == 13: iso_t0 = None; send(14, i, bytes([0, p[0]])); print('sound off', flush=True)
                elif t == 21:
                    for w in [w for w in wait if w[0] == i]: wait.remove(w); send(101, i, struct.pack('<BBHIH', 0x81, 1, 0, 0, 0))
                elif t == 100:
                    ep, req, rt, _, val, ix, ln = struct.unpack('<BBBBHHH', p[:10]); r = None
                    if rt == 0x80 and req == 6:
                        r = {1: DEV, 2: CONF}.get(val >> 8)
                        if val >> 8 == 3 and val & 255 in STR: s = STR[val & 255]; r = bytes([len(s) + 2, 3]) + s
                    elif rt == 0xa1: r = {0x81: bytes([vol, 0]), 0x82: b'\0\0', 0x83: b'\x7f\0', 0x84: b'\1\0'}.get(req) if val >> 8 == 2 else b'\0'
                    elif rt == 0x21 and req == 1 and val >> 8 == 2: vol = p[10]; print('recording level', vol, 'of 127', flush=True); r = b''
                    elif rt & 0x80 and req == 0: r = b'\0\0'
                    elif not rt & 0x80: r = b''
                    st = 0 if r is not None else 3; r = (r or b'')[:ln]
                    send(100, i, struct.pack('<BBBBHHH', ep, req, rt, st, val, ix, len(r) if rt & 128 else ln) + (r if rt & 128 else b''))
                elif t == 101:
                    ep, _, ln, _, _ = struct.unpack('<BBHIH', p[:10])
                    if ep & 0x80: wait.append((i, ln))
                    else:
                        for k in range(10, 10 + ln, 4):
                            if CLOCK and p[k + 1:k + 3] == b'\xb9\x6e': linked = time.monotonic() + 3 if p[k + 3] else 0; print('link', p[k + 3], flush=True)
                            elif CLOCK and p[k + 1:k + 3] != b'\xb9\x6d': print('%.4f' % time.monotonic(), p[k + 1:k + 4].hex(), flush=True)
                            if p[k] & 15 == 0xb: fm1.stdin.write(p[k + 1:k + 4]); fm1.stdin.flush()
                        send(101, i, struct.pack('<BBHIH', ep, 0, ln, 0, 0))
            pump()
        else:
            d = os.read(fo, 4096)
            if not d: sys.exit('the FM-1 stopped')
            raw += d
            while raw and len(raw) > raw[0]:
                m = raw[1:1 + raw[0]]; raw = raw[1 + raw[0]:]
                if m[1:4] == b'\x7dVM': m = m[:4] + kind + m[5:]
                out.extend(pack(m))
            pump()
