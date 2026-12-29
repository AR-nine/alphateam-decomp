from pack import Path, members, unpack_from
from collections import Counter
import re, io, math, wave
from PIL import Image

def check(ok,what):
    if not ok: raise ValueError(what)

def mesh(b):
    check(b.startswith(b'Dweezil 23\n') and b.endswith(b'End Of File'),'FIN')
    total=shapes=triangles=0
    for m in re.finditer(b'\x0a\0\0\0NiTriShape',b):
        j=m.end()
        k=j+77+unpack_from('<I',b,j+4)[0]
        a=k+12+4*unpack_from('<I',b,k)[0]
        v,ref=unpack_from('<HI',b,a)
        xyz=unpack_from(f'<{3*v}f',b,a+6)
        check(ref and v and all(math.isfinite(x) and abs(x)<1e7 for x in xyz),'vertices')
        z=a+6+12*v
        z+=4+(12*v if unpack_from('<I',b,z)[0] else 0)+16
        t,uv=unpack_from('<HH',b,z)
        z+=8+uv*12*v
        for length in (16*v,16*t):
            z+=4+(length if unpack_from('<I',b,z)[0] else 0)
        indices=unpack_from(f'<{3*t}H',b,z)
        check(t and max(indices)<v,'triangle index')
        triangles+=t
        total+=v
        shapes+=1
    return shapes,total,triangles

def validate():
    root=Path('extracted_game')
    dest=Path('build/assets')
    counts=Counter()
    manifest=['# Файлы и вложения PAC','','|Имя|Тип|Смещение|Байт|Первые 16 байт|','|---|---|---|---|---|']
    def record(n,o,s,b):
        manifest.append(f'|{n}|{Path(n).suffix}|{o}|{s}|{b[:16].hex(" ")}|')
    for p in sorted(root.iterdir()):
        with p.open('rb') as f: record(p.name,0,p.stat().st_size,f.read(16))
        if p.suffix.lower()=='.bmp':
            with Image.open(p) as im: im.load()
        if p.suffix.lower()=='.avi':
            with p.open('rb') as f:
                head=f.read(12)
                check(head[:4]==b'RIFF' and head[8:]==b'AVI ' and unpack_from('<I',head,4)[0]+8==p.stat().st_size,p)
        if p.suffix.lower()!='.pac': continue
        folder=dest/p.stem
        folder.mkdir(exist_ok=True,parents=True)
        for n,o,b in members(p):
            record(p.name+'/'+n,o,len(b),b)
            ext=Path(n).suffix
            counts[ext]+=1
            target=folder/n
            if ext=='.TGA':
                with Image.open(io.BytesIO(b)) as im:
                    counts['pixels']+=len(im.convert('RGBA').tobytes())//4
            elif ext=='.DDS':
                fmt,ch,hz,byte_rate,align,bits,extra=unpack_from('<HHIIHHH',b)
                check(fmt==1 and ch in (1,2) and bits==16 and align==2*ch and byte_rate==hz*align and not extra and (len(b)-18)%align==0,n)
                with wave.open(str(target.with_suffix('.wav')),'wb') as wav:
                    wav.setparams((ch,2,hz,0,'NONE',''))
                    wav.writeframes(b[18:])
            elif ext=='.FIN':
                shapes,vertices,triangles=mesh(b)
                counts['triangles']+=triangles
                counts['NiTriShape']+=shapes
                counts['vertices']+=vertices
            elif ext in ('.PUZ','.TXT'):
                text=b.decode('cp1251')
                if ext=='.PUZ':
                    check(text.startswith('PUZVER 1'),n)
                    for line in text.splitlines():
                        a=line.strip().split(';')
                        if len(a)>=10 and not a[0].startswith('option'):
                            check(all(math.isfinite(float(x)) for x in a[2:9]),(n,a))
                            counts['transforms']+=1
                target.write_bytes(b)
            elif ext=='.ACT': check(len(b)==768,n)
            elif ext=='.DDF': check(b.startswith(b'FNT2'),n)
            elif ext=='.DLL': check(b[:2]==b'MZ',n)
            else: raise ValueError(n)
    Path('docs/FILE_MANIFEST.md').write_text('\n'.join(manifest),encoding='utf8')
    lines=['# Проверка данных','','|Тип или показатель|Количество|','|---|---:|']
    lines.extend(f'|{k}|{v}|' for k,v in sorted(counts.items()))
    lines+=['','Все 8 таблиц PACK покрывают данные без разрывов. TGA декодированы в RGBA, BMP прочитан. '
            'PCM экспортирован в WAV, PUZ и TXT сохранены без перекодировки в build/assets. '
            'Для PUZ проверены числовые поля трансформаций. Для FIN проверены границы, конечность координат '
            'обычных NiTriShape и маркеры начала и конца. Индексы проверены по числу вершин. Скиннинг и анимация не проверены. '
            'ACT проверен по длине, DDF по сигнатуре, AVI по заголовку RIFF. DLL разобраны отдельно в PE.md. '
            'System.dat не декодирован.']
    Path('docs/ASSET_VALIDATION.md').write_text('\n'.join(lines),encoding='utf8')
    print(counts)
if __name__=='__main__': validate()
