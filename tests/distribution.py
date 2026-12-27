"""Packaging must target the same classes, versions and products as the hosts."""
from pathlib import Path
import plistlib
import re
import subprocess
import sys
import tempfile
import uuid
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[1]
def source(name):
    return (root/name).read_text(encoding='utf-8')

def require(value, text):
    if value not in text:
        raise ValueError(f'missing {value!r}')

version = re.search(r'project\(SKey VERSION ([\d.]+)', source('CMakeLists.txt'))[1]


def check_agent(plist):
    info = plistlib.loads(plist.read_bytes())
    require(version, [info['CFBundleShortVersionString']])
    if info['LSUIElement'] is not True or info['CFBundleExecutable'] != 'SKey':
        raise ValueError('Expected the SKey menu-bar agent')


def check_package(package):
    require(f'SKey-{version}-macOS-universal.pkg', [package.name])
    with tempfile.TemporaryDirectory() as directory:
        expanded = Path(directory)/'expanded'
        subprocess.run(['pkgutil', '--expand-full', package, expanded], check=True)
        metadata = ET.parse(expanded/'PackageInfo').getroot()
        if metadata.get('install-location') != '/' or metadata.get('version') != version:
            raise ValueError('Wrong package destination or version')
        if metadata.find('scripts/*') is not None:
            raise ValueError('Unexpected installer scripts')

        payload = expanded/'Payload'
        app = payload/'Applications/SKey.app'
        for path in payload.rglob('*'):
            if path in (app.parent, app):
                continue
            if app not in path.parents or path.suffix == '.app':
                raise ValueError(f'Unexpected package member: {path.relative_to(payload)}')
        check_agent(app/'Contents/Info.plist')
        for arch in ('arm64', 'x86_64'):
            subprocess.run(['xcrun', 'lipo', app/'Contents/MacOS/SKey',
                            '-verify_arch', arch], check=True)
        subprocess.run(['codesign', '--verify', '--strict', app], check=True)


# CTest runs before packaging on every OS. Both macOS workflows then check
# the final installer itself, independently of how the staging tree was built.
mac = root/'platform/macos'
check_agent(mac/'Info.plist')
if (mac/'Settings.plist').exists():
    raise ValueError('Settings must be part of SKey.app')
if len(sys.argv) > 1:
    package, = sys.argv[1:]
    check_package(Path(package))

require(f'current_version{{{version.replace(".",",")}}}', source('platform/windows/formats.hpp'))
service = next(line for line in source('platform/windows/host.hpp').splitlines() if 'CLSID service_id' in line)
d1,d2,d3,*tail = [int(x,16) for x in re.findall('0x[0-9a-fA-F]+',service)]
guid = uuid.UUID(bytes=d1.to_bytes(4,'big')+d2.to_bytes(2,'big')+d3.to_bytes(2,'big')+bytes(tail))
require('{'+str(guid)+'}', source('packaging/windows.nsi').lower())
print(f'Version {version} and TSF class {guid} match packaging')
