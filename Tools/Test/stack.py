"""Where a hung game is: the call stack of its busiest thread, a few times over (Windows, no debugger needed).
  python Tools/Test/stack.py <process id> [samples]"""
import ctypes as c, sys, time
from ctypes import wintypes as w
k, d = c.WinDLL("kernel32", use_last_error=True), c.WinDLL("dbghelp", use_last_error=True); PID = int(sys.argv[1]); N = int(sys.argv[2]) if len(sys.argv) > 2 else 4
H = c.c_void_p; U64 = c.c_uint64
k.OpenProcess.restype = H; k.OpenThread.restype = H; k.CreateToolhelp32Snapshot.restype = H
for f, a in ((k.SuspendThread, [H]), (k.ResumeThread, [H]), (k.GetThreadContext, [H, H]), (k.Thread32First, [H, H]), (k.Thread32Next, [H, H]), (k.GetThreadTimes, [H, H, H, H, H]),
             (d.SymInitialize, [H, c.c_char_p, w.BOOL]), (d.SymFromAddr, [H, U64, H, H]), (d.SymGetLineFromAddr64, [H, U64, H, H]), (d.SymSetOptions, [w.DWORD]), (d.StackWalk64, [w.DWORD, H, H, H, H, H, H, H, H])): f.argtypes = a
class TE(c.Structure): _fields_ = [("size", w.DWORD), ("u", w.DWORD), ("tid", w.DWORD), ("pid", w.DWORD), ("p", w.LONG), ("dp", w.LONG), ("fl", w.DWORD)]
class ADDR(c.Structure): _fields_ = [("Offset", U64), ("Segment", w.WORD), ("Mode", w.DWORD)]
class FRAME(c.Structure): _fields_ = [("PC", ADDR), ("Ret", ADDR), ("Frame", ADDR), ("Stack", ADDR), ("BStore", ADDR), ("Table", H), ("Params", U64 * 4), ("Far", w.BOOL), ("Virtual", w.BOOL), ("Res", U64 * 3), ("Kd", c.c_byte * 256)]
class SYM(c.Structure): _fields_ = [("Size", w.ULONG), ("Type", w.ULONG), ("Res", U64 * 2), ("Index", w.ULONG), ("SSize", w.ULONG), ("ModBase", U64), ("Flags", w.ULONG), ("Value", U64), ("Address", U64), ("Reg", w.ULONG), ("Scope", w.ULONG), ("Tag", w.ULONG), ("NameLen", w.ULONG), ("MaxNameLen", w.ULONG), ("Name", c.c_char * 1024)]
class LINE(c.Structure): _fields_ = [("Size", w.DWORD), ("Key", H), ("Line", w.DWORD), ("File", c.c_char_p), ("Address", U64)]
P = k.OpenProcess(0x1FFFFF, False, PID); d.SymSetOptions(0x2 | 0x4 | 0x10); d.SymInitialize(P, None, True)
snap = k.CreateToolhelp32Snapshot(4, 0); te = TE(); te.size = c.sizeof(te); ids = []; ok = k.Thread32First(snap, c.byref(te))
while ok:
    if te.pid == PID: ids.append(te.tid)
    ok = k.Thread32Next(snap, c.byref(te))
def used(h): a = [U64() for _ in range(4)]; k.GetThreadTimes(h, *[c.byref(x) for x in a]); return a[2].value + a[3].value
T = {i: k.OpenThread(0x1FFFFF, False, i) for i in ids}; t0 = {i: used(h) for i, h in T.items()}; time.sleep(1.5); busy = max(T, key=lambda i: used(T[i]) - t0[i]); print("busiest thread", busy, "%.2f s of 1.5" % ((used(T[busy]) - t0[busy]) / 1e7))
for n in range(N):
    h = T[busy]; k.SuspendThread(h)
    try:
        raw = c.create_string_buffer(1232 + 16); base = (c.addressof(raw) + 15) & ~15; c.memset(base, 0, 1232); c.c_uint32.from_address(base + 0x30).value = 0x10000B; k.GetThreadContext(h, base); reg = lambda o: U64.from_address(base + o).value
        f = FRAME(); f.PC.Offset, f.PC.Mode = reg(0xF8), 3; f.Stack.Offset, f.Stack.Mode = reg(0x98), 3; f.Frame.Offset, f.Frame.Mode = reg(0xA0), 3; print("--- sample", n)
        for i in range(45):
            if not d.StackWalk64(0x8664, P, h, c.byref(f), base, None, c.cast(d.SymFunctionTableAccess64, H), c.cast(d.SymGetModuleBase64, H), None) or not f.PC.Offset: break
            s = SYM(); s.Size = 88; s.MaxNameLen = 1000; off = U64(); name = s.Name.decode("latin1") if d.SymFromAddr(P, f.PC.Offset, c.byref(off), c.byref(s)) else hex(f.PC.Offset); l = LINE(); l.Size = c.sizeof(l); o2 = w.DWORD()
            at = "  %s:%d" % (l.File.decode("latin1").split("\\")[-1], l.Line) if d.SymGetLineFromAddr64(P, f.PC.Offset, c.byref(o2), c.byref(l)) else ""; print("  ", name[:150] + at)
    finally: k.ResumeThread(h)
    time.sleep(0.4)
