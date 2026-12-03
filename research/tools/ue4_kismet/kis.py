"""Minimal UE4 4.21 Kismet disassembler for cooked packages (scratch)."""
import struct, sys
sys.path.insert(0, r'c:\Users\Ty\MediEvil\medievil_2019_pc_port\research\tools')
import uasset_props as U

GAME = r'E:\MediEvil\CUSA11227-0102'

class Dis:
    def __init__(self, pkg, data, start, end):
        self.p, self.d, self.pos, self.end = pkg, data, start, end
        self.start = start
        self.mem = 0
    def u8(self):
        v = self.d[self.pos]; self.pos += 1; self.mem += 1; return v
    def u16(self):
        v, = struct.unpack_from('<H', self.d, self.pos); self.pos += 2; self.mem += 2; return v
    def i32(self):
        v, = struct.unpack_from('<i', self.d, self.pos); self.pos += 4; self.mem += 4; return v
    def u32(self):
        v, = struct.unpack_from('<I', self.d, self.pos); self.pos += 4; self.mem += 4; return v
    def f32(self):
        v, = struct.unpack_from('<f', self.d, self.pos); self.pos += 4; self.mem += 4; return v
    def ptr(self):
        v, = struct.unpack_from('<i', self.d, self.pos); self.pos += 4; self.mem += 8
        return self.p.ref(v)
    def name(self):
        v, = struct.unpack_from('<q', self.d, self.pos); self.pos += 8; self.mem += 12
        return self.p.name(v)
    def cstr(self):
        e = self.d.index(b'\0', self.pos); s = self.d[self.pos:e].decode('latin1'); n = e + 1 - self.pos
        self.pos += n; self.mem += n; return s
    def wstr(self):
        e = self.pos
        while self.d[e:e+2] != b'\0\0': e += 2
        s = self.d[self.pos:e].decode('utf-16le'); n = e + 2 - self.pos; self.pos += n; self.mem += n; return s
    def params(self):
        out = []
        while True:
            if self.d[self.pos] == 0x16:
                self.u8(); return out
            out.append(self.expr())
    def expr(self):
        t = self.u8()
        if t == 0x00: return 'L.' + str(self.ptr())
        if t == 0x01: return 'self.' + str(self.ptr())
        if t == 0x02: return 'def.' + str(self.ptr())
        if t == 0x48: return 'out.' + str(self.ptr())
        if t == 0x04: return 'return ' + self.expr()
        if t == 0x06: return f'jump {self.u32():#06x}'
        if t == 0x07:
            tgt = self.u32(); return f'jumpifnot {tgt:#06x} ({self.expr()})'
        if t == 0x09:
            self.u16(); self.u8(); return 'assert ' + self.expr()
        if t == 0x0B: return 'nothing'
        if t == 0x0F:
            self.ptr(); a = self.expr(); b = self.expr(); return f'{a} = {b}'
        if t in (0x12, 0x19, 0x1A):
            o = self.expr(); self.u32(); self.ptr(); e = self.expr(); return f'{o}->{e}'
        if t == 0x13:
            c = self.ptr(); return f'metacast<{c}>({self.expr()})'
        if t == 0x14:
            a = self.expr(); b = self.expr(); return f'{a} = {b}'
        if t == 0x15: return 'endparm'
        if t == 0x17: return 'self'
        if t == 0x18:
            self.u32(); return 'skip ' + self.expr()
        if t in (0x1B, 0x45):
            n = self.name(); return f'{n}({", ".join(self.params())})'
        if t in (0x1C, 0x46, 0x68, 0x63):
            f = self.ptr(); return f'{f}({", ".join(self.params())})'
        if t == 0x1D: return str(self.i32())
        if t == 0x1E: return repr(self.f32()) + 'f'
        if t == 0x1F: return repr(self.cstr())
        if t == 0x20: return 'obj:' + str(self.ptr())
        if t == 0x21: return 'name:' + self.name()
        if t == 0x22: return 'rot(%g,%g,%g)' % (self.f32(), self.f32(), self.f32())
        if t == 0x23: return 'vec(%g,%g,%g)' % (self.f32(), self.f32(), self.f32())
        if t == 0x24: return str(self.u8()) + 'b'
        if t == 0x25: return '0'
        if t == 0x26: return '1'
        if t == 0x27: return 'true'
        if t == 0x28: return 'false'
        if t == 0x29:
            k = self.u8()
            if k == 0: return 'text""'
            if k == 1: a = self.expr(); self.expr(); self.expr(); return 'text' + a
            if k in (2, 3): return 'text' + self.expr()
            if k == 4: self.ptr(); self.expr(); return 'text' + self.expr()
        if t == 0x2A: return 'None'
        if t == 0x2B: return 'xform(%s)' % ','.join('%g' % self.f32() for _ in range(10))
        if t == 0x2C: return str(self.u8())
        if t == 0x2D: return 'NoInterface'
        if t == 0x2E:
            c = self.ptr(); return f'cast<{c}>({self.expr()})'
        if t == 0x2F:
            s = self.ptr(); self.i32(); parts = []
            while self.d[self.pos] != 0x30: parts.append(self.expr())
            self.u8(); return f'{s}{{{", ".join(parts)}}}'
        if t == 0x31:
            a = self.expr(); parts = []
            while self.d[self.pos] != 0x32: parts.append(self.expr())
            self.u8(); return f'{a} = [{", ".join(parts)}]'
        if t == 0x33: return repr(self.wstr())
        if t == 0x34: v, = struct.unpack_from('<q', self.d, self.pos); self.pos += 8; self.mem += 8; return str(v)
        if t == 0x35: v, = struct.unpack_from('<Q', self.d, self.pos); self.pos += 8; self.mem += 8; return str(v)
        if t == 0x38:
            k = self.u8(); return f'pcast{k}({self.expr()})'
        if t in (0x39, 0x3B):
            a = self.expr(); self.i32(); endt = t + 1; parts = []
            while self.d[self.pos] != endt: parts.append(self.expr())
            self.u8(); return f'{a} = set/map[{", ".join(parts)}]'
        if t == 0x3D:
            self.ptr(); self.i32(); parts = []
            while self.d[self.pos] != 0x3E: parts.append(self.expr())
            self.u8(); return f'setconst[{", ".join(parts)}]'
        if t == 0x3F:
            self.ptr(); self.ptr(); self.i32(); parts = []
            while self.d[self.pos] != 0x40: parts.append(self.expr())
            self.u8(); return f'mapconst[{", ".join(parts)}]'
        if t == 0x42:
            p = self.ptr(); return f'{self.expr()}.{p}'
        if t in (0x43, 0x44, 0x5C, 0x5F, 0x60, 0x62, 0x6B):
            a = self.expr(); b = self.expr()
            return f'{a}[{b}]' if t == 0x6B else f'{a} = {b}'
        if t == 0x4B: return 'delegate:' + self.name()
        if t == 0x4C: return f'push {self.u32():#06x}'
        if t == 0x4D: return 'pop'
        if t == 0x4E: return 'computedjump ' + self.expr()
        if t == 0x4F: return 'popifnot ' + self.expr()
        if t == 0x50: return 'bp'
        if t == 0x51: return 'iface(' + self.expr() + ')'
        if t in (0x52, 0x54, 0x55):
            c = self.ptr(); return f'icast<{c}>({self.expr()})'
        if t == 0x53: return 'EOS'
        if t in (0x5A, 0x5E): return 'trace'
        if t == 0x5B: return f'skipoff {self.u32():#06x}'
        if t == 0x5D: return 'clear ' + self.expr()
        if t == 0x61:
            n = self.name(); a = self.expr(); b = self.expr(); return f'bind {n}({a},{b})'
        if t == 0x64:
            p = self.ptr(); return f'persist.{p} = {self.expr()}'
        if t == 0x65:
            self.ptr(); self.i32(); parts = []
            while self.d[self.pos] != 0x66: parts.append(self.expr())
            self.u8(); return f'arrconst[{", ".join(parts)}]'
        if t == 0x67: return 'soft(' + self.expr() + ')'
        if t == 0x69:
            n = self.u16(); self.u32(); idx = self.expr(); cs = []
            for _ in range(n):
                c = self.expr(); self.u32(); r = self.expr(); cs.append(f'{c}:{r}')
            d = self.expr(); return f'switch({idx}){{{"; ".join(cs)}; default:{d}}}'
        if t == 0x6A:
            k = self.u8()
            if k == 4: self.name()
            return f'instr{k}'
        raise ValueError(f'unknown token {t:#x} at disk {self.pos-1:#x} mem {self.mem-1:#x}')

def functions(pkg):
    out = []
    for i, (cls, name, off, size) in enumerate(pkg.exports):
        if cls != 'Function': continue
        r = U.Reader(pkg.data, off)
        pkg.props(r, off + size)
        r.take('<ii')   # ?, super
        n = r.take('<i'); r.pos += 4*n
        bc, st = r.take('<ii')
        out.append((i, name, r.pos, st, bc))
    return out

def dump(asset, only=None):
    pkg = U.read(GAME, asset)
    for i, name, pos, st, bc in functions(pkg):
        if only and name not in only: continue
        print(f'=== export {i+1} {name} (mem {bc} disk {st})')
        d = Dis(pkg, pkg.data, pos, pos + st)
        while d.pos < d.end:
            m = d.mem
            try:
                s = d.expr()
            except Exception as e:
                print('  !!', e); break
            print(f'  {m:04x}: {s}')

if __name__ == '__main__':
    dump(sys.argv[1], sys.argv[2:] or None)
