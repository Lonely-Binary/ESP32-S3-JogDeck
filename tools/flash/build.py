#!/usr/bin/env python3
"""Build every example in docs/flash/examples.json into one merged binary and an ESP Web Tools manifest,
and put them, with the page, into a folder that GitHub Pages serves.

  python3 tools/flash/build.py OUT_DIR [--only ID ...]

Needs arduino-cli with the esp32 core and the JogDeck libraries installed, and esptool (pip install esptool).
No Wi-Fi name, password or other secret is ever passed to the compiler: every binary is the plain example,
the same for everyone. Radio asks for Wi-Fi on its own setup page.
"""
import json, os, re, shutil, subprocess, sys, datetime, glob, hashlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import agents   # AGENTS.md -> llms.txt and the AI tabs (ai.json)

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CFG = json.load(open(os.path.join(ROOT, 'docs/flash/examples.json')))
PROJECTS = 'examples/03_Projects'
# Where the page is served: JogDeck's Apps screen downloads programs from here (firmware/apps.txt)
SITE = os.environ.get('JOGDECK_SITE', 'https://lonely-binary.github.io/ESP32-S3-JogDeck/')


def add_new_projects():
    """Every folder in examples/03_Projects with a <Name>/<Name>.ino gets a card, even if examples.json does not list it.
    The card text is the first comment line of the sketch ("// Name - what it does"); the screenshot is
    docs/images/project-<name>.png. A sketch can ask for other board options with a line "// Flash options: USBMode=default"."""
    group = next((g for g in CFG['groups'] if g['title'] == 'Projects'), None)
    if group is None:
        group = {'title': 'Projects', 'examples': []}
        CFG['groups'].append(group)
    known = {e['path'] for g in CFG['groups'] for e in g['examples']}
    base = os.path.join(ROOT, PROJECTS)
    for name in sorted(os.listdir(base)) if os.path.isdir(base) else []:
        ino = os.path.join(base, name, name + '.ino')
        path = PROJECTS + '/' + name
        if path in known or not os.path.exists(ino):
            continue
        text, opts = name, ''
        for line in open(ino, encoding='utf-8', errors='replace').read().splitlines()[:40]:
            l = line.strip().lstrip('/').strip()
            if text == name and l.startswith(name) and ' - ' in l:
                d = l.split(' - ', 1)[1].strip()
                text = d[0].upper() + d[1:] + ('' if d.endswith('.') else '.')
            if l.lower().startswith('flash options:'):
                opts = l.split(':', 1)[1].strip()
        group['examples'].append({'id': name, 'path': path, 'image': 'project-' + name.lower() + '.png', 'text': text, 'options': opts})


def changelog(path):
    """A project's CHANGELOG.md as [{'v': '1.2.0', 'date': '2026-12-14', 'items': [...]}, ...], newest first.
    The top version must be the sketch's APP_VERSION, so the number on the page is the number on the board."""
    src = os.path.join(ROOT, path)
    md = os.path.join(src, 'CHANGELOG.md')
    if not os.path.exists(md):
        return [], None
    out = []
    for line in open(md, encoding='utf-8').read().splitlines():
        m = re.match(r'##\s+(\d+\.\d+\.\d+)\s*[·-]\s*(\d{4}-\d\d-\d\d)', line)
        if m:
            out.append({'v': m.group(1), 'date': m.group(2), 'items': []})
        elif out and line.startswith('- '):
            out[-1]['items'].append(line[2:].strip())
    ino = os.path.join(src, os.path.basename(src) + '.ino')
    m = re.search(r'#define\s+APP_VERSION\s+"([^"]+)"', open(ino, encoding='utf-8', errors='replace').read()) if os.path.exists(ino) else None
    err = None
    if out and (not m or m.group(1) != out[0]['v']):
        err = f"{path}: APP_VERSION {m.group(1) if m else '(missing)'} does not match CHANGELOG.md {out[0]['v']}"
    return out, err


def run(cmd, **kw):
    print('+', ' '.join(cmd), flush=True)
    return subprocess.run(cmd, **kw)


def boot_app0():
    out = subprocess.run(['arduino-cli', 'config', 'get', 'directories.data'], capture_output=True, text=True).stdout.strip()
    hits = sorted(glob.glob(os.path.join(out, 'packages/esp32/hardware/esp32/*/tools/partitions/boot_app0.bin')))
    if not hits:
        sys.exit('boot_app0.bin not found: is the esp32 core installed?')
    return hits[-1]


def fqbn(ex):
    opts = dict(o.split('=') for o in CFG['options'].split(','))
    opts.update(dict(o.split('=') for o in ex.get('options', '').split(',') if o))   # an example may change one option
    return CFG['board'] + ':' + ','.join(f'{k}={v}' for k, v in opts.items())


def build(ex, out, tmp, app0, version, app_version=None):
    src = os.path.join(ROOT, ex['path'])
    if not os.path.exists(os.path.join(src, os.path.basename(src) + '.ino')):
        return 'not yet in the repo'
    bdir = os.path.join(tmp, ex['id'])
    r = run(['arduino-cli', 'compile', '-b', fqbn(ex), '--output-dir', bdir, src])
    if r.returncode:
        return 'build failed'
    name = os.path.basename(src) + '.ino'
    fw = os.path.join(out, 'firmware', ex['id'])
    os.makedirs(fw, exist_ok=True)
    binf = os.path.join(fw, ex['id'] + '.bin')
    # Merge only what is needed (the core's own merged.bin is padded to the full 16 MB)
    r = run([sys.executable, '-m', 'esptool', '--chip', 'esp32s3', 'merge-bin', '-o', binf,
             '--flash-mode', 'keep', '--flash-freq', 'keep', '--flash-size', 'keep',
             '0x0', os.path.join(bdir, name + '.bootloader.bin'),
             '0x8000', os.path.join(bdir, name + '.partitions.bin'),
             '0xe000', app0,
             '0x10000', os.path.join(bdir, name + '.bin')])
    if r.returncode:
        return 'merge failed'
    # The program alone, for JogDeck's Apps screen to install over Wi-Fi
    shutil.copy(os.path.join(bdir, name + '.bin'), os.path.join(fw, ex['id'] + '.app.bin'))
    json.dump({'name': 'JogDeck ' + ex['id'], 'version': app_version or version, 'new_install_prompt_erase': True,
               'builds': [{'chipFamily': 'ESP32-S3', 'parts': [{'path': ex['id'] + '.bin', 'offset': 0}]}]},
              open(os.path.join(fw, 'manifest.json'), 'w'), indent=2)
    return None


def write_apps(out, groups):
    """firmware/apps.txt: the projects JogDeck can install over Wi-Fi, one line each:
    id|version|date|size|sha256|url|first line of what changed. Simple to read on the board."""
    lines = ['JOGDECK-APPS 1', '# made by tools/flash/build.py; JogDeckApps in the LonelyBinaryJogDeck library reads it']
    for g in groups:
        if g['title'] != 'Projects':
            continue
        for ex in g['examples']:
            app = os.path.join(out, 'firmware', ex['id'], ex['id'] + '.app.bin')
            hist = ex.get('history') or []
            if ex.get('status') or not hist or not os.path.exists(app):
                continue
            data = open(app, 'rb').read()
            note = re.sub(r'[|\r\n]+', ' ', hist[0]['items'][0] if hist[0]['items'] else '').strip()
            lines.append('|'.join([ex['id'], hist[0]['v'], hist[0]['date'], str(len(data)), hashlib.sha256(data).hexdigest(),
                                   SITE + f"firmware/{ex['id']}/{ex['id']}.app.bin", note[:118]]))
    open(os.path.join(out, 'firmware', 'apps.txt'), 'w', encoding='utf-8').write('\n'.join(lines) + '\n')
    print('apps.txt:', len(lines) - 2, 'projects')


def main():
    out = os.path.abspath(sys.argv[1])
    only = sys.argv[sys.argv.index('--only') + 1:] if '--only' in sys.argv else None
    tmp = os.path.join(out + '-build')
    os.makedirs(out, exist_ok=True)
    add_new_projects()
    app0 = boot_app0()
    sha = subprocess.run(['git', '-C', ROOT, 'rev-parse', '--short', 'HEAD'], capture_output=True, text=True).stdout.strip() or 'local'
    version = datetime.date.today().isoformat() + '-' + sha
    shutil.copy(os.path.join(ROOT, 'docs/flash/index.html'), out)
    # The guide for AI assistants: llms.txt is AGENTS.md itself, never a second copy kept by hand
    open(os.path.join(out, 'llms.txt'), 'w', encoding='utf-8').write(agents.llms_txt())
    json.dump(agents.ai_json(), open(os.path.join(out, 'ai.json'), 'w', encoding='utf-8'), indent=1, ensure_ascii=False)
    if agents.updated_readme()[0] != agents.updated_readme()[1]:
        print('::warning::README.md "Build your own idea with AI" is older than AGENTS.md: run python3 tools/flash/agents.py')
    img = os.path.join(out, 'images')
    os.makedirs(img, exist_ok=True)
    shutil.copytree(os.path.join(ROOT, 'docs/images'), img, dirs_exist_ok=True)
    # what the computer apps check for updates (JogDeck Helper: helper/latest.json)
    if os.path.isdir(os.path.join(ROOT, 'docs/helper')):
        shutil.copytree(os.path.join(ROOT, 'docs/helper'), os.path.join(out, 'helper'), dirs_exist_ok=True)
    groups, failed = [], []
    for g in CFG['groups']:
        items = []
        for ex in g['examples']:
            hist, verr = changelog(ex['path'])
            if verr:
                print('::error::' + verr)
                failed.append(ex['id'] + ' (version)')
            err = 'skipped' if only and ex['id'] not in only else build(ex, out, tmp, app0, version, hist[0]['v'] if hist else None)
            if err and err not in ('not yet in the repo', 'skipped'):
                failed.append(ex['id'])
            has_img = os.path.exists(os.path.join(img, ex.get('image', '-')))
            loop = 'loops/' + ex['id'].lower() + '.mp4'   # a short screen recording, made from the project's own renderer
            items.append({'id': ex['id'], 'text': ex['text'], 'source': ex['path'],
                          'image': 'images/' + ex['image'] if has_img else None,
                          'loop': 'images/' + loop if os.path.exists(os.path.join(img, loop)) else None,
                          'manifest': None if err else f"firmware/{ex['id']}/manifest.json", 'status': err,
                          'appVersion': hist[0]['v'] if hist else None, 'history': hist[:6]})
        groups.append({'title': g['title'], 'examples': items})
    os.makedirs(os.path.join(out, 'firmware'), exist_ok=True)
    write_apps(out, groups)
    json.dump({'version': version, 'commit': sha, 'groups': groups}, open(os.path.join(out, 'firmware', 'index.json'), 'w'), indent=2)
    print('built', version, 'failed:', failed or 'none')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
