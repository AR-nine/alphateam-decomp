from pack import Path,members,unpack_from
import re

def imports(b):
    def u(i): return unpack_from('<I',b,i)[0]
    def string(i): return b[i:b.index(0,i)].decode('ascii','replace')
    pe=u(60)
    if b[pe:pe+4]!=b'PE\0\0' or unpack_from('<H',b,pe+24)[0]!=267:
        yield 'Not PE32 '+repr(b[pe:pe+4]); return
    start=pe+24+unpack_from('<H',b,pe+20)[0]
    sections=[unpack_from('<III',b,start+40*j+12) for j in range(unpack_from('<H',b,pe+6)[0])]
    def addr(r):
        for va,size,raw in sections:
            if va<=r<va+size: return raw+r-va
        raise ValueError(hex(r))
    if not u(pe+128): return
    i=addr(u(pe+128))
    while u(i+12):
        dll=string(addr(u(i+12)))
        j=addr(u(i) or u(i+16))
        slot=u(i+16)
        while u(j):
            sym='#'+str(u(j)&65535) if u(j)>>31 else string(addr(u(j))+2)
            yield f'{slot:08X} {dll} {sym}'
            j+=4
            slot+=4
        i+=20

if __name__=='__main__':
    root=Path('extracted_game')
    report=['# PE32 — IAT RVA, DLL, символ','']
    files=[(p.name,p.read_bytes()) for p in root.iterdir() if p.suffix.lower() in ('.exe','.dll','.ax')]
    files.extend(('Bhvr/'+n,b) for n,o,b in members(root/'Bhvr.pac'))
    files.append(('data1.hdr',Path('iso/data1.hdr').read_bytes()))
    for name,b in files:
        report.extend(['## '+name,'','~~~'])
        if b.startswith(b'MZ'): report.extend(imports(b))
        report+=['~~~','','### Строки (выборка)','', '~~~']
        strings=re.findall(rb'[ -~]{4,180}',b)+[x[::2] for x in re.findall(rb'(?:[ -~]\0){4,180}',b)]
        report.extend(sorted({x.decode() for x in strings if re.search(rb'(?i)discpath|verifydisc|noaudio|nomusic|nosound|norender|d3dhard|cdfs|software\\|hklm|drive|cdrom|cd.path|install|\.pac|\.puz|\.avi|\.txt|\.fin|\.tga|\.dds|menu|puzzle|movie|cutscene|video|screen|resolution|direct(draw|input|sound|3d)|loadlevel|^\.?AV|^\.\?AV',x)}))
        report+=['~~~','']
    Path('docs/PE.md').write_text('\n'.join(report),encoding='utf8')
    print(len(files)-1,'PE files')
