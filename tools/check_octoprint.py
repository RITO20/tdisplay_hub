#!/usr/bin/env python3
"""Tests config.ini against OctoPrint from this PC. Only reads, never starts or stops anything.
Never prints the key. Run: python3 tools/check_octoprint.py [other.ini]"""
import configparser, json, os, struct, sys, urllib.error, urllib.parse, urllib.request

root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, 'config.ini')
cfg = configparser.ConfigParser(interpolation=None)
if not cfg.read(path, encoding='utf-8'):
    sys.exit('No config.ini. Copy config.example.ini to config.ini first.')
missing = [f'[{s}] {k}' for s, k in (('wifi', 'ssid'), ('octoprint', 'host'), ('octoprint', 'api_key'))
           if not cfg.get(s, k, fallback='').strip()]
if missing:
    sys.exit('Fill in config.ini: ' + ', '.join(missing))
host, key = cfg['octoprint']['host'].strip(), cfg['octoprint']['api_key'].strip()
if '/' in host or ':' in host:
    sys.exit('host: only the IP, no http:// and no port')
base = f"http://{host}:{cfg.get('octoprint', 'port', fallback='80').strip() or '80'}"

class NoRedirect(urllib.request.HTTPRedirectHandler):  # never send the key somewhere else
    def redirect_request(self, *a): return None
web = urllib.request.build_opener(urllib.request.ProxyHandler({}), NoRedirect)

def get(p, limit=20_000_000):
    with web.open(urllib.request.Request(base + p, headers={'X-Api-Key': key}), timeout=8) as r:
        return r.read(limit)

def step(name, p):
    try:
        d = json.loads(get(p))
        print('OK   ' + name)
        return d
    except urllib.error.HTTPError as e:
        why = {401: 'key is wrong', 403: 'key is wrong or the user lacks this permission'}.get(e.code, 'unexpected answer')
        print(f'FAIL {name}: HTTP {e.code}, {why}')
    except (OSError, ValueError) as e:
        print(f'FAIL {name}: {e}')

def walk(items):
    for f in items:
        if f.get('type') == 'folder': yield from walk(f.get('children', []))
        elif f.get('type') == 'machinecode': yield f

v = step('OctoPrint answers', '/api/version')
if v is None: sys.exit('Stopped. Check host, port and key.')
print('     version', v.get('server'))
job = step('job status', '/api/job')
if job: print('     state:', job.get('state'))
files = step('file list', '/api/files?recursive=true')
if job is None or files is None: sys.exit(1)
gcode = list(walk(files.get('files', [])))
thumbs = [f for f in gcode if f.get('thumbnail')]
print(f'     {len(gcode)} print files, {len(thumbs)} with a thumbnail')
if not thumbs:
    sys.exit('No thumbnails. Slice a file with thumbnails on, upload it, run this again.')
src = thumbs[0]['thumbnail']
print('     made by:', thumbs[0].get('thumbnail_src', 'unknown'))
try:
    img = get('/' + urllib.parse.quote(src.lstrip('/'), safe='/?=&%'))
except OSError as e:
    sys.exit(f'FAIL thumbnail: {e}')
if img[:8] == b'\x89PNG\r\n\x1a\n':
    w, h = struct.unpack('>II', img[16:24])
    print(f'OK   thumbnail: PNG {w}x{h}, {len(img) // 1024 + 1} KB')
else:
    sys.exit('FAIL thumbnail: not a PNG file')
print('All good.')
