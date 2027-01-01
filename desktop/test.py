"""Presses a button of the Builder or Updater without a browser, and shows what it says. test.py PROGRAM start '{"fields": {"game": "...", "output": "..."}}' ['words the end must have']
KH2_ANSWER=no: answers every question with no"""
import os, sys, json, subprocess, urllib.request
prog, act, what = sys.argv[1:4]; want = sys.argv[4] if len(sys.argv) > 4 else ''
p = subprocess.Popen([prog], env={**os.environ, 'KH2_NOBROWSER': '1'}, stdout=subprocess.PIPE, text=True)
while 'http' not in (l := p.stdout.readline()): assert l, 'the program ended'
base, t = l.strip().split('/?t=')
def post(a, b): return json.load(urllib.request.urlopen(urllib.request.Request(f'{base}/{a}?t={t}', json.dumps(b).encode())))
try:
    r = post(act, json.loads(what)); assert 'error' not in r, r; ran = False; asked = 0
    for l in urllib.request.urlopen(f'{base}/events?t={t}'):
        if not l.startswith(b'data: '): continue
        d = json.loads(l[6:]); s = d['state']; ran |= s['running']
        for x in d['lines']: print(x, flush=True)
        if s['question'] and s['askId'] != asked: asked = s['askId']; post('answer', {'id': asked, 'yes': os.environ.get('KH2_ANSWER') != 'no'})
        if not s['running'] and (ran or s['status']): break
    print('END:', s['status'], '|', s['after']); sys.exit(0 if want in s['status'] + '\n'.join(d['lines']) else 1)
finally: p.terminate()
