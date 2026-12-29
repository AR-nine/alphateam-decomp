"""InstallShield 6, LEGO Alpha Team edition."""
from pathlib import Path
import struct, hashlib, shutil, zlib

disc = Path('iso')
out = Path('extracted_game')
support = Path('build/installer')
log = ['# InstallShield 6', '', 'Источник iso/, готовая файловая система. Служебные файлы в build/installer/. '
       'Смещение 0 означает ссылку на диск. Флаг 8 означает пропуск.','',
       '|ID|CAB|Смещение|Байт|MD5 / статус|Путь|','|---|---|---|---|---|---|']
h = (disc/'data1.hdr').read_bytes()
if h[:8] != bytes.fromhex('495363280c600001'):
    raise ValueError('Unexpected edition')
base = struct.unpack_from('<I',h,12)[0]
table, count, start = struct.unpack_from('<I24xII',h,base+12)
t = h[base+table:]
for i in range(count):
    flags,size,packed,pos,md5,name,d,vol = struct.unpack_from('<HQQQ16s16xIH21xH',t,start+i*87)
    if flags & 8:
        continue
    name = t[name:t.index(0,name)].decode('ascii')
    if d or Path(name).name != name or ':' in name or name in ('','.','..'):
        raise ValueError(name)
    path = (support if i<21 else out)/name
    path.parent.mkdir(parents=True,exist_ok=True)
    if pos == 0:
        src = next(p for p in disc.iterdir() if p.name.lower()==name.lower())
        shutil.copyfile(src,path)
        status = 'CD'
    else:
        digest = hashlib.md5()
        with (disc/f'data{vol}.cab').open('rb') as src, path.with_suffix('.part').open('wb') as dst:
            src.seek(pos)
            while src.tell()<pos+packed:
                n, = struct.unpack('<H',src.read(2))
                dec = zlib.decompressobj(-15)
                chunk = dec.decompress(src.read(n))+dec.flush()
                dst.write(chunk)
                digest.update(chunk)
            if src.tell()!=pos+packed or dst.tell()!=size or digest.digest()!=md5:
                raise ValueError((name,dst.tell(),size,digest.hexdigest(),md5.hex()))
        path.with_suffix('.part').replace(path)
        status = digest.hexdigest()
    log.append(f'|{i}|{vol}|{pos}|{size}|{status}|{path.as_posix()}|')
log += ['', '## Группы data2.cab', '', '|Группа|ID|Байт|В CAB|','|---|---|---|---|']
cursor=21
for offset in (3941,4329,4568,4650,5050,5132,5214,5296,5535):
    ptr,raw,compressed,flags,first,last=struct.unpack_from('<IQQHII',h,base+offset)
    group=h[base+ptr:h.index(0,base+ptr)].decode('ascii')
    sizes=[struct.unpack_from('<QQ',t,start+87*i+2) for i in range(first,last+1)]
    if first!=cursor or tuple(map(sum,zip(*sizes)))!=(raw,compressed):
        raise ValueError(group)
    cursor=last+1
    log.append(f'|{group}|{first}–{last}|{raw}|{compressed}|')
if cursor!=count: raise ValueError('incomplete groups')
log += ['', 'Сверка файлов CD по SHA-256 с малыми файлами установки', '']
by_hash = {hashlib.sha256(p.read_bytes()).digest():p.name for p in out.iterdir() if p.is_file() and p.stat().st_size<2000000}
for p in sorted(disc.iterdir()):
    if p.is_dir():
        log.append(f'- {p.name}/ — отдельный дистрибутив')
        continue
    match = by_hash.get(hashlib.sha256(p.read_bytes()).digest()) if p.stat().st_size<2000000 else None
    if p.suffix.lower() in ('.avi','.dat','.ico') or p.name.lower() in ('strings_en.txt','license.txt'):
        shutil.copyfile(p,out/p.name)
        with p.open('rb') as a,(out/p.name).open('rb') as b:
            if hashlib.file_digest(a,'sha256').digest()!=hashlib.file_digest(b,'sha256').digest():
                raise IOError(p)
        match = 'скопирован с CD'
    log.append(f'- {p.name} ({p.stat().st_size}) — {match or "оставлен на диске"}')
Path('docs/EXTRACTION_LOG.md').write_text('\n'.join(log),encoding='utf8')
print(count,'records processed')
