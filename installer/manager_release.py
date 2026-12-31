"""Stage a Content Manager migration on an existing release without rebuilding the world or republishing existing packs."""
import argparse
import hashlib
from pathlib import Path
import re
import subprocess
import zipfile
from xml.etree import ElementTree as ET

ROOT=Path(__file__).resolve().parents[1]
SOURCE='https://github.com/signific999/Sim2027-Content/releases/download/'

def sha(data):
    return hashlib.sha256(data).hexdigest()

def prepare(base, dest, tag, sequence, version, certificate):
    if not re.fullmatch('[a-zA-Z0-9][a-zA-Z0-9._-]+', tag) or sequence<1 or version<1:
        raise ValueError('Supply a new release tag and positive version numbers')
    xml=(base/'catalog.xml').read_bytes()
    if f'{sha(xml)}  catalog.xml' not in (base/'SHA256SUMS.txt').read_text().splitlines():
        raise ValueError('Catalog differs from the trusted base release')
    catalog=ET.fromstring(xml)
    if not catalog.get('source','').startswith(SOURCE) or catalog.get('source')==SOURCE+tag:
        raise ValueError('Expected an existing public catalog and a distinct new tag')
    for part in catalog.findall('part'):
        if not part.get('source'):
            part.set('source',catalog.attrib['source'])
    catalog.set('source',SOURCE+tag)
    name='Run-Sim2027.cmd'
    [(old,entry)]=[(p,f) for p in catalog.findall('part') for f in p if f.get('name')==name]
    assert old.get('group')=='runtime'
    launcher=(ROOT/name).read_bytes()
    if b'Sim2027-Content.exe' not in launcher:
        raise ValueError('The manager launch hook is missing')
    dest.mkdir(parents=True,exist_ok=False)
    package=dest/'launcher.zip'
    with zipfile.ZipFile(package,'w') as z:
        z.writestr(zipfile.ZipInfo(name),launcher)
    digest=sha(package.read_bytes())
    package=package.rename(dest/f'launcher-{digest[:16]}.zip')
    old.remove(entry)
    if not len(old):
        catalog.remove(old)
    if entry.get('sha')!=sha(launcher):
        entry.set('previous',','.join(filter(None,[entry.get('sha'),entry.get('previous')])))
    entry.set('sha',sha(launcher))
    entry.set('bytes',str(len(launcher)))
    part=ET.SubElement(catalog,'part',group='runtime',name=package.name,sha=digest,bytes=str(package.stat().st_size))
    part.append(entry)
    ET.ElementTree(catalog).write(dest/'catalog.xml',encoding='utf-8')
    command=['powershell.exe','-NoProfile','-ExecutionPolicy','Bypass','-File',ROOT/'installer/build.ps1',
             '-dir',dest.resolve(),'-Sequence',str(sequence),'-ManagerVersion',str(version)]
    if certificate:
        command.extend(['-CertificateThumbprint',certificate])
    subprocess.run(command,check=True)
    files=[package.name,'catalog.xml','Sim2027-Setup.exe','Sim2027-Setup-CLI.exe']
    if certificate:
        files.append('Sim2027-Update.dat')
        subprocess.run([dest.resolve()/'Sim2027-Setup-CLI.exe','--verify-feed',dest.resolve()/'Sim2027-Update.dat'],check=True)
    else:
        print('OFFLINE PREVIEW ONLY. Do not publish without a signing certificate.')
    (dest/'SHA256SUMS.txt').write_text(''.join(sha((dest/f).read_bytes())+'  '+f+'\n' for f in sorted(files)),encoding='ascii')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('base',type=Path)
    parser.add_argument('dest',type=Path)
    parser.add_argument('--tag',required=True)
    parser.add_argument('--sequence',type=int,required=True)
    parser.add_argument('--manager-version',dest='version',type=int,required=True)
    parser.add_argument('--certificate')
    prepare(**vars(parser.parse_args()))
