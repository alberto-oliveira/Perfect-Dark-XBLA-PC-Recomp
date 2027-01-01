"""Which game functions is a running copy busy in, and which of them holds a failing check?

  python tools/re/stack_sample.py <process id>

Made for "tw/td trap hit (type 22)" in the log: it samples the stacks of every thread for a few
seconds, turns the return addresses into game addresses with the table inside perfect_dark.exe,
and lists the nearest function that has such a check. Only reads the process.
"""
import ctypes as C,os,struct,sys,collections,re,glob,time,bisect
from ctypes import wintypes as W
pid=int(sys.argv[1]); k=C.WinDLL('kernel32',use_last_error=True); ps=C.WinDLL('psapi')
for n in('OpenProcess','OpenThread','CreateToolhelp32Snapshot'): getattr(k,n).restype=C.c_void_p
k.ReadProcessMemory.argtypes=[C.c_void_p,C.c_void_p,C.c_void_p,C.c_size_t,C.c_void_p]
h=k.OpenProcess(0x410|0x10,0,pid)
def rd(a,n):
    b=(C.c_char*n)(); g=C.c_size_t(); k.ReadProcessMemory(h,a,b,n,C.byref(g)); return b.raw[:g.value]
ps.EnumProcessModules.argtypes=[C.c_void_p,C.c_void_p,W.DWORD,C.c_void_p]
ms=(C.c_void_p*4)(); nn=W.DWORD(); ps.EnumProcessModules(h,ms,32,C.byref(nn)); base=ms[0]
hd=rd(base,4096); pe=struct.unpack_from('<I',hd,60)[0]; size=struct.unpack_from('<I',hd,pe+80)[0]
img=b''.join(rd(base+o,min(1<<20,size-o)).ljust(min(1<<20,size-o),b'\0') for o in range(0,size,1<<20))
# the table: (guest address, host function) pairs, 16 bytes each
funcs={}
import numpy as np
q=np.frombuffer(img[:len(img)//8*8],dtype='<u8')
g=(q>=0x82090000)&(q<0x82700000); p=(q>=base)&(q<base+size)
for i in np.nonzero(g[:-1]&p[1:])[0]: funcs[int(q[i+1])]=int(q[i])
hs=sorted(funcs); print('functions in the table',len(hs))
traps=collections.Counter()
for f in glob.glob(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','generated','default','perfect_dark_recomp.*.cpp')):
    cur=None
    for l in open(f,errors='replace'):
        m=re.search(r'FUNC\w*\((?:__imp__)?\w*?_?([0-9A-F]{8})\)',l)
        if m: cur=int(m[1],16)
        elif 'ppc_trap(ctx, base, 22)' in l and cur: traps[cur]+=1
class TE(C.Structure): _fields_=[(n,W.DWORD) for n in('s','u','tid','pid','b','d','f')]
s=k.CreateToolhelp32Snapshot(4,0); te=TE(); te.s=C.sizeof(te); tids=[]
ok=k.Thread32First(C.c_void_p(s),C.byref(te))
while ok:
    if te.pid==pid: tids.append(te.tid)
    ok=k.Thread32Next(C.c_void_p(s),C.byref(te))
ctxb=(C.c_char*(1232+16))(); off=(-C.addressof(ctxb))%16
def stack(t):
    th=k.OpenThread(0x4A,0,t)
    if not th: return []
    th=C.c_void_p(th); k.SuspendThread(th); struct.pack_into('<I',ctxb,off+48,0x10000B)
    r=k.GetThreadContext(th,C.c_void_p(C.addressof(ctxb)+off)); rsp,rip=struct.unpack_from('<Q',ctxb,off+152)[0],struct.unpack_from('<Q',ctxb,off+248)[0]
    st=rd(rsp,16384) or rd(rsp,4096); k.ResumeThread(th); k.CloseHandle(th)
    out=[]
    for a in (rip,*struct.unpack('<%dQ'%(len(st)//8),st[:len(st)//8*8])):
        if base<=a<base+size:
            i=bisect.bisect(hs,a)-1
            if i>=0 and a-hs[i]<60000: out.append(funcs[hs[i]])
    return out
busy=collections.Counter(); seen=collections.Counter(); chains=collections.Counter()
for n in range(300):
    for t in tids:
        fs=stack(t); ft=[x for x in fs if traps[x]]
        if ft: busy[t]+=1; seen[ft[0]]+=1; chains[tuple('%08X'%x for x in dict.fromkeys(fs))[:9]]+=1
    time.sleep(.01)
print('nearest function with a trap:',[('%08X'%a,c,traps[a]) for a,c in seen.most_common(14)])
for c,n in chains.most_common(14): print(n,' < '.join(c))
