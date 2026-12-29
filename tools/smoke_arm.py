"""Small ARM-state interpreter for the freestanding GCC probe only."""
from pathlib import Path
import struct,time
from pack import members

MASK=0xffffffff
mem=bytearray(16<<20)
def get(a): return struct.unpack_from('<I',mem,a)[0]
def put(a,v): struct.pack_into('<I',mem,a,v&MASK)
def rotate(v,n): return ((v>>n)|(v<<(32-n)))&MASK
def invoke(pc,arg,size):
    r=[arg,size]+[0]*11+[0xf0000,0,0]
    z=n=c=v=False
    for step in range(3000000):
        if pc==0: return r[0]
        if not 0x10000<=pc<0x14000: raise RuntimeError(hex(pc))
        w=get(pc)
        r[15]=pc+8
        pc+=4
        if not (z,not z,c,not c,n,not n,v,not v,c and not z,not c or z,n==v,n!=v,not z and n==v,z or n!=v,True,False)[w>>28]:
            continue
        mode=w>>25&7
        rd=w>>12&15
        rn=w>>16&15
        x=r[rn]
        y=r[w&15]
        load=w>>20&1
        pre=w>>24&1
        sign=1 if w>>23&1 else -1
        if w&0xfffffff0==0xe12fff10:
            pc=y
        elif mode==5:
            if pre:r[14]=pc
            pc+=4+((w&0xffffff)-(1<<24 if w&0x800000 else 0))*4
        elif mode==4:
            regs=[i for i in range(16) if w>>i&1]
            end=x+sign*4*len(regs)
            a=min(x,end)+(4 if pre==(sign>0) else 0)
            for i in regs:
                if load:r[i]=get(a)
                else:put(a,r[i])
                a+=4
            if w>>21&1:r[rn]=end
            if load and 15 in regs:pc=r[15]
        elif w&0x0fc000f0==0x90:
            r[rn]=(y*r[w>>8&15]+(r[rd] if w>>21&1 else 0))&MASK
        else:
            if mode==1: y=rotate(w&255,2*(w>>8&15))
            elif mode==2:y=w&4095
            elif mode in (0,3):
                shift=w>>7&31
                ty=w>>5&3
                if w&16 or ty>1:raise RuntimeError(hex(w))
                y=y>>(shift or 32) if ty else y<<shift&MASK
            else: raise RuntimeError(hex(w))
            if mode in (2,3):
                a=x+sign*y if pre else x
                byte=w>>22&1
                if load:r[rd]=mem[a] if byte else get(a)
                elif byte:mem[a]=r[rd]&255
                else:put(a,r[rd])
                if not pre or w>>21&1:r[rn]=x+sign*y
                if rd==15 and load:pc=r[15]
            else:
                op=w>>21&15
                if op==3:x,y=y,x
                if op in (2,3,10):res=x-y
                elif op in (4,5):res=x+y+(c if op==5 else 0)
                elif op==13:res=y
                elif op==12:res=x|y
                elif op==0:res=x&y
                elif op==14:res=x&~y
                else:raise RuntimeError(hex(w))
                if load:
                    n=bool(res&0x80000000)
                    z=(res&MASK)==0
                    if op in (2,3,10):
                        c=x>=y
                        v=bool((x^y)&(x^res)&0x80000000)
                    if op in (4,5):
                        c=res>MASK
                        v=bool(~(x^y)&(x^res)&0x80000000)
                if op!=10:
                    r[rd]=res&MASK
                    if rd==15:pc=r[15]
    raise TimeoutError(hex(pc))

def run():
    folder=Path('build/arm')
    code=(folder/'probe.bin').read_bytes()
    entry=struct.unpack_from('<I',(folder/'probe').read_bytes(),24)[0]
    mem[65536:65536+len(code)]=code
    path=Path('extracted_game/Etc.pac')
    level=next(b for name,o,b in members(path) if name=='M1010.PUZ')
    expected=sum(1 for row in level.split(b'--')[0].splitlines() if b';' in row and not row.startswith(b'Camera;'))
    from validate import mesh
    model=min((b for _,_,b in members(Path('extracted_game/Fin.pac')) if b'NiTriShape' in b),key=len)
    addr=1<<20
    mem[addr:addr+len(model)]=model
    faces=invoke(entry,addr,len(model))
    if not faces or faces!=mesh(model)[2]:raise ValueError(('FIN',faces,mesh(model)))
    print('FIN triangles',faces)
    pack=path.read_bytes()
    addr=1<<20
    mem[addr:addr+len(pack)]=pack
    if invoke(entry,addr,len(pack)-1):raise ValueError('accepted truncated PAC')
    count=invoke(entry,addr,len(pack))
    if count!=expected or not count:raise ValueError((count,expected))
    start=time.monotonic()
    for tick in range(1,301):
        time.sleep(max(0,start+tick/60-time.monotonic()))
        value=invoke(entry,0,0)
        if value!=(tick<<16 | (32768 if tick>=2 else 0) | count):
            raise ValueError((tick,value))
    print(f'ARM7 PASS  M1010.PUZ  actors={count}  ticks=300  goal_tick=2  elapsed={time.monotonic()-start:.3f}s')
if __name__=='__main__':run()
