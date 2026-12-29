from pathlib import Path
from struct import unpack_from

def members(path):
    b = path.read_bytes()
    magic,size,zero,end,n = unpack_from('<4sIIII',b)
    if magic!=b'PACK' or size!=len(b) or zero or not 20<=end<=size:
        raise ValueError(path)
    i = 20
    next_byte = end
    seen = set()
    for _ in range(n):
        k = b.index(0,i,end)
        name = b[i:k].decode('ascii')
        attr,o,s,time = unpack_from('<IIIQ',b,k+1)
        i = k+21
        if not name or any(x in name for x in ('..','/',':','\\')) or name.lower() in seen:
            raise ValueError(name)
        seen.add(name.lower())
        if not s and not o and name.upper()==path.name.upper():
            continue
        if o!=next_byte or o+s>size:
            raise ValueError((name,o,next_byte,s))
        next_byte += s
        yield name,o,b[o:o+s]
    if i+4!=end or next_byte!=size:
        raise ValueError((path,i,end,next_byte,size))

if __name__=='__main__':
    for p in Path('extracted_game').glob('*.pac'):
        print(p,sum(1 for _ in members(p)))
