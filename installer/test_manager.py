"""End-to-end Windows test. All fixtures, publisher state and network responses stay local."""
from pathlib import Path
from tempfile import mkdtemp
from hashlib import sha256
from xml.etree import ElementTree as ET
import os, shutil, subprocess, zipfile, time

HERE = Path(__file__).resolve().parent

def digest(content):
    return sha256(content).hexdigest()

def prepare(path, number):
    (path / 'fixture').mkdir(parents=True)
    (path / 'fixture/test-only').touch()
    xml = ET.Element('catalog', source='https://github.com/signific999/Sim2027-Content/releases/download/test-'+str(number))
    sets = {'core': ('starter.dat', b'land'), 'runtime': ('game.dat', b'old' if number==1 else b'updated'),
            'rover':('rover.dat', b'vehicle')}
    sets['carrier']=('carrier.dat', b'carrier')
    if number>1:
        sets['island']=('island.dat', b'new content')
        sets['auto:rover,island']=('visit.dat', b'scenario')
    for group,(name,data) in sets.items():
        if not group.startswith('auto:'):
            option=ET.SubElement(xml, 'option', id=group, title=group)
            if group=='carrier':
                option.set('requires','rover')
        package=path/(name+'.zip')
        with zipfile.ZipFile(package,'w') as z:
            z.writestr(name,data)
        part=ET.SubElement(xml,'part',group=group,name=package.name,bytes=str(package.stat().st_size),sha=digest(package.read_bytes()))
        f=ET.SubElement(part,'file',name=name,bytes=str(len(data)),sha=digest(data))
        if number>1 and group=='runtime':
            f.set('previous',digest(b'old'))
    ET.ElementTree(xml).write(path/'catalog.xml',encoding='utf-8')

def exercise(work):
    a,b,c=[work/n for n in ('first','second','third')]
    for i,p in enumerate((a,b,c),1):
        prepare(p,i)
    build="""
$ErrorActionPreference='Stop'
$key=New-Object Security.Cryptography.RSACryptoServiceProvider(3072)
$key.PersistKeyInCsp=$false
$i=0
foreach($folder in 'first','second','third'){
    $i++
    $version=if($i -eq 3){2}else{1}
    & $env:SIM2027_TEST_BUILDER -dir $folder -Sequence $i -ManagerVersion $version -TestChannel -TestKey $key
}
$key.Dispose()
"""
    feed=work/'responses'
    feed.mkdir()
    env=dict(os.environ,SIM2027_TEST_HOME=str(feed),SIM2027_TEST_BUILDER=str(HERE/'build.ps1'))
    subprocess.run(['powershell.exe','-NoProfile','-ExecutionPolicy','Bypass','-Command',build],cwd=work,env=env,check=True)
    cli=a/'Sim2027-Setup-CLI.exe'
    dest=work/'installed with spaces'
    def run(*args, fail=False, exe=cli):
        p=subprocess.run([exe,*args],cwd=work,env=env,capture_output=True,text=True,timeout=45)
        assert bool(p.returncode)==fail,(args,p.returncode,p.stdout,p.stderr)
        return (p.stdout+p.stderr).strip()
    index='Sim2027-Update.dat'
    def serve(folder):
        shutil.copyfile(folder/index,feed/index)
    run('--profile-test')
    run('--install',a,dest,'rover')
    assert (dest/'Sim2027-Content.exe').is_file()
    assert not (dest/'carrier.dat').exists()
    ship=work/'ship'
    run('--install',a,ship,'carrier')
    assert (ship/'carrier.dat').exists() and (ship/'rover.dat').exists()
    serve(a)
    run('--test-ui',dest,work/'preview.png')
    assert (work/'preview.png').stat().st_size > 1000
    assert 'rover  Current' in run('--check',dest)
    serve(b)
    report=run('--check',dest)
    assert 'island  New' in report and 'runtime  Update available' in report,report
    assert (dest/'game.dat').read_bytes()==b'old'
    (dest/'game.dat').write_bytes(b'edit')
    assert 'Existing file differs' in run('--install',b,dest,'rover','island',fail=True)
    assert (dest/'game.dat').read_bytes()==b'edit'
    (dest/'game.dat').write_bytes(b'old')
    (feed/index).unlink()
    run('--install',b,dest,'rover','island')
    assert (dest/'visit.dat').exists() and (dest/'game.dat').read_bytes()==b'updated'
    assert next(dest.glob('game.dat.previous-*.bak')).read_bytes()==b'old'
    serve(b)
    assert 'island  Current' in run('--check',dest)
    (dest/'rover.dat').unlink()
    assert 'Repair needed' in run('--check',dest)
    run('--install',b,dest,'rover','island')
    serve(a)
    assert 'older or conflicting' in run('--check',dest,fail=True)
    serve(c)
    (feed/index).write_bytes((feed/index).read_bytes()+b' ')
    assert 'signature check failed' in run('--check',dest,fail=True)
    serve(c)
    (feed/'Sim2027-Setup.exe').write_bytes(b'wrong')
    assert 'verification failed' in run('--test-manager',fail=True)
    shutil.copyfile(c/'Sim2027-Setup.exe',feed/'Sim2027-Setup.exe')
    # An installed manager should delegate to the verified newer executable.
    run('--test-prompt')
    run('--notify',exe=dest/'Sim2027-Content.exe')
    for _ in range(100):
        if (feed/'handoff.txt').is_file() and (feed/'handoff.txt').read_text()=='2':
            break
        time.sleep(.1)
    else:
        raise AssertionError('Did not reach updated manager')
    manager=Path(run('--test-manager'))
    assert manager.read_bytes()==(feed/'Sim2027-Setup.exe').read_bytes()
    assert run('--test-version',exe=c/'Sim2027-Setup-CLI.exe')=='2'
    assert 'Content Manager first' in run('--install',c,dest,fail=True)
    run('--install',c,dest,'rover','island',exe=c/'Sim2027-Setup-CLI.exe')
    print('Passed signed discovery, consent, offline install, repair, backup, local edit protection, rollback and self-update checks.')

if __name__=='__main__':
    folder=Path(mkdtemp(prefix='sim2027-manager-'))
    try:
        exercise(folder)
    finally:
        # Windows can briefly retain an executable mapping after process exit.
        for attempt in range(20):
            try:
                shutil.rmtree(folder)
                break
            except PermissionError:
                if attempt==19:
                    raise
                time.sleep(.2)
