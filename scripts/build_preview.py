#!/usr/bin/env python3
"""Linux port of fm1_open/tools/Build-Web.ps1 (local preview only)."""
import base64, hashlib, html, json, os, re, subprocess, sys

root = os.path.abspath(sys.argv[1])
wasi = os.path.abspath(sys.argv[2])
out_dir = os.path.join(root, 'build', 'preview')
os.makedirs(out_dir, exist_ok=True)
wasm = os.path.join(out_dir, 'simulator.wasm')

srcs = []
for d in ('app', 'web', 'third_party/synth'):
    for dp, _, fs in os.walk(os.path.join(root, d)):
        for f in fs:
            p = os.path.relpath(os.path.join(dp, f), root).replace('\\', '/')
            if f.endswith('.c') and not p.startswith('app/board/'):
                srcs.append(p)
srcs.sort()

cmd = [os.path.join(wasi, 'bin/clang'), '--sysroot=' + os.path.join(wasi, 'share/wasi-sysroot'),
       '-std=c11', '-O2', '-fwrapv', '-fno-fast-math', '-ffp-contract=off',
       '-DFM1_HOST_TEST', '-DFM1_OPEN_WEB', '-Wall', '-Wextra', '-Werror',
       '-Wno-unused-function', '-Wno-array-parameter', '-mexec-model=reactor']
for d in ('web/engine', 'web/synth', 'third_party/synth', 'sdk/include', 'app/synth', 'app'):
    cmd.append('-I' + os.path.join(root, d))
cmd += [os.path.join(root, s) for s in srcs]
cmd += ['-Wl,--strip-all', '-Wl,-z,stack-size=131072', '-Wl,--initial-memory=4194304',
        '-Wl,--max-memory=33554432', '-o', wasm]
print('compiling', len(srcs), 'files')
subprocess.run(cmd, check=True)

data = open(wasm, 'rb').read()
sha = hashlib.sha256(data).hexdigest()
ver = re.search(r'(?m)^#define FM1_RELEASE_VERSION "(V\d+)"', open(os.path.join(root, 'app/version.h')).read()).group(1)
sim = json.dumps({'schema': 1, 'release_version': ver, 'sha256': sha, 'source_sha256': sha,
                  'sample_bank': 'synthesized-demo', 'data': base64.b64encode(data).decode()}, separators=(',', ':'))

rd = lambda p: open(os.path.join(root, p), encoding='utf-8').read()
web = rd('web/ui/Update.html.in')
web = re.sub(r'<a\b[^>]*href="/\*FM1_SOURCE_URL\*/"[^>]*>(.*?)</a>', r'<span>\1 (local preview)</span>', web, flags=re.S)
rep = {
    '/*FM1_SOURCE_URL*/': '',
    '/*FM1_PAYLOAD*/': 'const FM1_PACKAGE = null;',
    '/*FM1_SIMULATOR*/': 'const FM1_SIMULATOR = ' + sim + ';',
    '/*FM1_I18N*/': rd('sdk/I18n.js'),
    '/*FM1_SCRIPT*/': rd('sdk/WebUpdate.js'),
    '/*FM1_SIM_SCRIPT*/': rd('sdk/Simulator.js'),
    '/*FM1_SAMPLE_SCRIPT*/': rd('web/ui/Samples.js'),
    '/*FM1_NOTICES*/': html.escape('Local preview.\n' + rd('THIRD_PARTY.md') + '\n' + rd('LICENSE.md')),
}
for k, v in rep.items():
    web = web.replace(k, v)
assert not re.search(r'/\*FM1_[A-Z_]+\*/', web), 'unexpanded placeholder'
open(os.path.join(out_dir, 'index.html'), 'w', encoding='utf-8').write(web)
print('wrote', os.path.join(out_dir, 'index.html'), len(web), 'bytes')
