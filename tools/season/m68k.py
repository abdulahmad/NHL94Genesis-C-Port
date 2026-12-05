"""A 68000 decoder for the instructions the season code uses. decode(rom, pc) -> Ins."""
import struct

class EA:
    """mode: 'd' Dn, 'a' An, 'ind' (An), 'post' (An)+, 'pre' -(An), 'disp' d16(An), 'idx' d8(An,Xi),
    'absw', 'absl', 'pcd' d16(pc), 'pcx' d8(pc,Xi), 'imm', 'sr', 'ccr'. ext_at: address of its first
    extension word (for relocation)."""
    def __init__(self, mode, reg=0, val=0, xreg=None, xlong=False, ext_at=None):
        self.mode, self.reg, self.val, self.xreg, self.xlong, self.ext_at = mode, reg, val, xreg, xlong, ext_at
    def __repr__(self):
        return '%s%d:%x' % (self.mode, self.reg, self.val)

class Ins:
    def __init__(self, pc, op, size=None, ops=(), length=2, **kw):
        self.pc, self.op, self.size, self.ops, self.length = pc, op, size, list(ops), length
        self.__dict__.update(kw)
    def __repr__(self):
        return '%06X %s.%s %s' % (self.pc, self.op, self.size, self.ops)

def s8(v): return v - 0x100 if v & 0x80 else v
def s16(v): return v - 0x10000 if v & 0x8000 else v

class Dec:
    def __init__(self, rom, pc):
        self.rom, self.pc0, self.p = rom, pc, pc + 2
        self.w = self.word(pc)
    def word(self, a): return struct.unpack('>H', self.rom[a:a + 2])[0]
    def next_w(self):
        v = self.word(self.p); self.p += 2; return v
    def ea(self, mode, reg, size):
        at = self.p
        if mode == 0: return EA('d', reg)
        if mode == 1: return EA('a', reg)
        if mode == 2: return EA('ind', reg)
        if mode == 3: return EA('post', reg)
        if mode == 4: return EA('pre', reg)
        if mode == 5: return EA('disp', reg, s16(self.next_w()), ext_at=at)
        if mode == 6:
            e = self.next_w()
            return EA('idx', reg, s8(e & 0xFF), xreg=(('a' if e & 0x8000 else 'd'), (e >> 12) & 7), xlong=bool(e & 0x800), ext_at=at)
        if reg == 0: return EA('absw', 0, s16(self.next_w()) & 0xFFFFFFFF, ext_at=at)
        if reg == 1:
            hi = self.next_w(); lo = self.next_w()
            return EA('absl', 0, hi << 16 | lo, ext_at=at)
        if reg == 2:
            base = self.p
            return EA('pcd', 0, (base + s16(self.next_w())) & 0xFFFFFFFF, ext_at=at)
        if reg == 3:
            base = self.p
            e = self.next_w()
            return EA('pcx', 0, (base + s8(e & 0xFF)) & 0xFFFFFFFF, xreg=(('a' if e & 0x8000 else 'd'), (e >> 12) & 7), xlong=bool(e & 0x800), ext_at=at)
        if reg == 4:
            if size == 4:
                hi = self.next_w(); lo = self.next_w()
                return EA('imm', 0, hi << 16 | lo, ext_at=at)
            v = self.next_w()
            return EA('imm', 0, v & 0xFF if size == 1 else v, ext_at=at)
        raise ValueError('bad ea %d %d at %X' % (mode, reg, self.pc0))

SZ2 = {0: 1, 1: 2, 2: 4}            # (bits 6-7 sizes)
MOVESZ = {1: 1, 3: 2, 2: 4}
CC = ['t', 'f', 'hi', 'ls', 'cc', 'cs', 'ne', 'eq', 'vc', 'vs', 'pl', 'mi', 'ge', 'lt', 'gt', 'le']

def decode(rom, pc):
    d = Dec(rom, pc)
    w = d.w
    hi4 = w >> 12
    mode, reg = (w >> 3) & 7, w & 7
    rn = (w >> 9) & 7
    def done(op, size=None, ops=(), **kw):
        return Ins(pc, op, size, ops, d.p - pc, **kw)
    if hi4 == 0:
        if w in (0x003C, 0x023C, 0x0A3C, 0x007C, 0x027C, 0x0A7C):
            v = d.next_w()
            name = {0x00: 'ori', 0x02: 'andi', 0x0A: 'eori'}[w >> 8]
            return done(name, 1 if w & 0x40 == 0 else 2, [EA('imm', 0, v), EA('ccr' if w & 0x40 == 0 else 'sr')])
        if w & 0x0100:                         # dynamic bit op
            t = (w >> 6) & 3
            dst = d.ea(mode, reg, 1)
            return done(['btst', 'bchg', 'bclr', 'bset'][t], 4 if mode == 0 else 1, [EA('d', rn), dst])
        if (w >> 8) & 0xF == 8:                 # static bit op
            t = (w >> 6) & 3
            b = d.next_w() & 0xFF
            dst = d.ea(mode, reg, 1)
            return done(['btst', 'bchg', 'bclr', 'bset'][t], 4 if mode == 0 else 1, [EA('imm', 0, b), dst])
        kind = (w >> 9) & 7
        names = {0: 'ori', 1: 'andi', 2: 'subi', 3: 'addi', 5: 'eori', 6: 'cmpi'}
        sz = SZ2[(w >> 6) & 3]
        imm = d.ea(7, 4, sz)
        dst = d.ea(mode, reg, sz)
        return done(names[kind], sz, [imm, dst])
    if hi4 in (1, 2, 3):
        sz = MOVESZ[hi4]
        src = d.ea(mode, reg, sz)
        dmode, dreg = (w >> 6) & 7, rn
        if dmode == 1:
            return done('movea', sz, [src, EA('a', dreg)])
        dst = d.ea(dmode, dreg, sz)
        return done('move', sz, [src, dst])
    if hi4 == 4:
        if w == 0x4E75: return done('rts')
        if w == 0x4E73: return done('rte')
        if w == 0x4E71: return done('nop')
        if w & 0xFFC0 == 0x4E80: return done('jsr', None, [d.ea(mode, reg, 4)])
        if w & 0xFFC0 == 0x4EC0: return done('jmp', None, [d.ea(mode, reg, 4)])
        if w & 0xF1C0 == 0x41C0: return done('lea', 4, [d.ea(mode, reg, 4), EA('a', rn)])
        if w & 0xFFC0 == 0x4840 and mode != 0: return done('pea', 4, [d.ea(mode, reg, 4)])
        if w & 0xFFF8 == 0x4840: return done('swap', 4, [EA('d', reg)])
        if w & 0xFFF8 == 0x4880: return done('ext', 2, [EA('d', reg)])
        if w & 0xFFF8 == 0x48C0: return done('ext', 4, [EA('d', reg)])
        if w & 0xFB80 == 0x4880:
            sz = 4 if w & 0x40 else 2
            mask = d.next_w()
            e = d.ea(mode, reg, sz)
            return done('movem', sz, [e], mask=mask, tomem=not (w & 0x400))
        if w & 0xFFC0 == 0x46C0: return done('movetosr', 2, [d.ea(mode, reg, 2)])
        if w & 0xFFC0 == 0x44C0: return done('movetoccr', 2, [d.ea(mode, reg, 2)])
        if w & 0xFFC0 == 0x40C0: return done('movefromsr', 2, [d.ea(mode, reg, 2)])
        sub = (w >> 8) & 0xF
        szb = (w >> 6) & 3
        if szb != 3 and sub in (0x2, 0x4, 0x6, 0xA, 0x0):
            sz = SZ2[szb]
            return done({0x2: 'clr', 0x4: 'neg', 0x6: 'not', 0xA: 'tst', 0x0: 'negx'}[sub], sz, [d.ea(mode, reg, sz)])
        raise ValueError('op %04X at %X' % (w, pc))
    if hi4 == 5:
        if (w >> 6) & 3 == 3:
            c = (w >> 8) & 0xF
            if mode == 1:
                disp = s16(d.next_w())
                return done('db' + CC[c], 2, [EA('d', reg)], target=(pc + 2 + disp) & 0xFFFFFFFF)
            return done('s' + CC[c], 1, [d.ea(mode, reg, 1)])
        sz = SZ2[(w >> 6) & 3]
        q = rn or 8
        return done('subq' if w & 0x100 else 'addq', sz, [EA('imm', 0, q), d.ea(mode, reg, sz)])
    if hi4 == 6:
        c = (w >> 8) & 0xF
        disp = s8(w & 0xFF)
        if disp == 0:
            disp = s16(d.next_w())
        t = (pc + 2 + disp) & 0xFFFFFFFF
        name = 'bra' if c == 0 else 'bsr' if c == 1 else 'b' + CC[c]
        return done(name, None, [], target=t)
    if hi4 == 7:
        return done('moveq', 4, [EA('imm', 0, s8(w & 0xFF) & 0xFFFFFFFF), EA('d', rn)])
    if hi4 in (8, 9, 0xB, 0xC, 0xD):
        opm = (w >> 6) & 7
        if hi4 == 8 and opm == 3: return done('divu', 2, [d.ea(mode, reg, 2), EA('d', rn)])
        if hi4 == 8 and opm == 7: return done('divs', 2, [d.ea(mode, reg, 2), EA('d', rn)])
        if hi4 == 0xC and opm == 3: return done('mulu', 2, [d.ea(mode, reg, 2), EA('d', rn)])
        if hi4 == 0xC and opm == 7: return done('muls', 2, [d.ea(mode, reg, 2), EA('d', rn)])
        if hi4 == 0xC and opm in (5, 6) and mode in (0, 1) and w & 0x100:
            om = (w >> 3) & 0x1F
            if om == 8: return done('exg', 4, [EA('d', rn), EA('d', reg)])
            if om == 9: return done('exg', 4, [EA('a', rn), EA('a', reg)])
            if om == 0x11: return done('exg', 4, [EA('d', rn), EA('a', reg)])
        if opm in (3, 7) and hi4 in (9, 0xB, 0xD):
            sz = 2 if opm == 3 else 4
            name = {9: 'suba', 0xB: 'cmpa', 0xD: 'adda'}[hi4]
            return done(name, sz, [d.ea(mode, reg, sz), EA('a', rn)])
        name = {8: 'or', 9: 'sub', 0xB: 'cmp', 0xC: 'and', 0xD: 'add'}[hi4]
        sz = SZ2[opm & 3]
        if hi4 == 0xB and opm >= 4:
            return done('eor', sz, [EA('d', rn), d.ea(mode, reg, sz)])
        if opm >= 4:
            if hi4 in (9, 0xD) and mode in (0, 1):
                raise ValueError('addx/subx at %X' % pc)
            return done(name, sz, [EA('d', rn), d.ea(mode, reg, sz)])
        return done(name, sz, [d.ea(mode, reg, sz), EA('d', rn)])
    if hi4 == 0xE:
        if (w >> 6) & 3 == 3:
            t = (w >> 9) & 3
            left = bool(w & 0x100)
            return done(['as', 'ls', 'rox', 'ro'][t] + ('l' if left else 'r'), 2, [EA('imm', 0, 1), d.ea(mode, reg, 2)])
        sz = SZ2[(w >> 6) & 3]
        t = (w >> 3) & 3
        left = bool(w & 0x100)
        cnt = EA('d', rn) if w & 0x20 else EA('imm', 0, rn or 8)
        return done(['as', 'ls', 'rox', 'ro'][t] + ('l' if left else 'r'), sz, [cnt, EA('d', reg)])
    raise ValueError('op %04X at %X' % (w, pc))
