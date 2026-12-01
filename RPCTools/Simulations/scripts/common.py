import hashlib
import json
import os
import pathlib
import shlex
import signal
import subprocess
REPO = pathlib.Path(__file__).resolve().parents[3]
ARCH = 'el9_amd64_gcc14'


def sha(path):
    p = pathlib.Path(path)
    return hashlib.sha256(os.readlink(p).encode() if p.is_symlink() else p.read_bytes()).hexdigest()


def outside(path, parent):
    return path != parent and parent not in path.parents


def runtime(area, command):
    area = pathlib.Path(area).resolve()
    if not (area / '.SCRAM/Environment').is_file():
        raise RuntimeError('Not a CMSSW area: ' + str(area))
    setup = 'source /cvmfs/cms.cern.ch/cmsset_default.sh\nexport SCRAM_ARCH=' + ARCH + \
        '\ncd ' + shlex.quote(str(area / 'src')) + '\neval "$(scram runtime -sh)"\n'
    setup += 'export SITECONFIG_PATH=${SITECONFIG_PATH:-/cvmfs/cms.cern.ch/SITECONF/local}\n'
    setup += 'export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 TF_NUM_INTRAOP_THREADS=1 TF_NUM_INTEROP_THREADS=1\n'
    return ['bash', '-lc', setup + 'exec ' + shlex.join([str(x) for x in command])]


def verify(area):
    area = pathlib.Path(area).resolve()
    manifest = area / 'rpctp_installation.json'
    if manifest.is_file():
        m = json.loads(manifest.read_text())
    elif REPO == area / 'src':
        files = {}
        for name in ('package_manifest.json', 'tool_manifest.json'):
            files.update(json.loads((REPO / 'RPCTools/Simulations/doc/provenance' / name).read_text()))
        origin = json.loads((REPO / 'RPCTools/Simulations/doc/provenance/origin.json').read_text())
        m = {'release': area.name, 'source_commit': origin['source_commit'],
             'repository': str(REPO), 'packages': origin['packages'], 'files': files}
    else:
        raise RuntimeError('No installation manifest or direct src checkout: ' + str(area))
    bad = [
        name for name,
        digest in m['files'].items() if not (
            area /
            'src' /
            name).is_file() or sha(
            area /
            'src' /
            name) != digest]
    if bad:
        raise RuntimeError('Installed source changed: ' + repr(bad[:20]))
    return m


def execute(command, log, cwd, timeout):
    with pathlib.Path(log).open('x') as stream:
        p = subprocess.Popen(
            command,
            cwd=cwd,
            stdout=stream,
            stderr=subprocess.STDOUT,
            start_new_session=True)
        try:
            return p.wait(timeout=timeout)
        except subprocess.TimeoutExpired:
            os.killpg(p.pid, signal.SIGTERM)
            try:
                p.wait(timeout=30)
            except subprocess.TimeoutExpired:
                os.killpg(p.pid, signal.SIGKILL)
                p.wait()
            return 124
