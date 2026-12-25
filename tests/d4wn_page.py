#!/usr/bin/env python3
"""The page as D4WN opens it (?d4wn), in a real Chrome, against a real D4WN: nothing to choose, CONNECT finds it, and the
demo's hand turns a knob and plays chords there.

  tests/d4wn_page.py <site folder> <D4WN> [chrome] [pictures folder]      (under xvfb-run)
D4WN: a build whose self-test `h4ndpage` waits for the page."""
import base64, functools, http.server, json, os, subprocess, sys, tempfile, threading, time, urllib.request
import websocket  # pip install websocket-client

site, daw = sys.argv[1:3]
chrome = sys.argv[3] if len(sys.argv) > 3 else 'google-chrome'
pics = sys.argv[4] if len(sys.argv) > 4 else ''
quiet = type('Q', (http.server.SimpleHTTPRequestHandler,), {'log_message': lambda *a: None})
web = http.server.ThreadingHTTPServer(('127.0.0.1', 8177), functools.partial(quiet, directory=site))
threading.Thread(target=web.serve_forever, daemon=True).start()
d4 = subprocess.Popen([daw, '--shot', os.path.join(pics or tempfile.gettempdir(), 'd4wn.png'), '1', '1600', '960', 'x', 'h4ndpage'], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
said = []
threading.Thread(target=lambda: [said.append(l.rstrip()) for l in d4.stdout], daemon=True).start()
br, fails = None, 0


def ok(c, what):
    global fails
    fails += not c
    print(('ok    ' if c else 'FAIL  ') + what, flush=True)


try:
    for _ in range(240):
        if any('h4ndpage: waiting' in l for l in said) or d4.poll() is not None:
            break
        time.sleep(0.5)
    ok(any('h4ndpage: waiting' in l for l in said), 'D4WN waits with H4ND on a track')
    br = subprocess.Popen([chrome, '--no-sandbox', '--no-first-run', '--user-data-dir=' + tempfile.mkdtemp(), '--remote-debugging-port=9377', '--remote-allow-origins=*', '--window-size=1400,900',
                           '--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader', 'http://127.0.0.1:8177/index.html?d4wn'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    tab = None
    for _ in range(60):
        time.sleep(0.5)
        try:
            tab = [t for t in json.loads(urllib.request.urlopen('http://127.0.0.1:9377/json', timeout=10).read()) if '8177' in t['url'] and t['type'] == 'page'][0]
            break
        except Exception:
            pass
    ws, n = websocket.create_connection(tab['webSocketDebuggerUrl'], timeout=60), 0

    def cmd(method, **params):
        global n
        n += 1
        ws.send(json.dumps({'id': n, 'method': method, 'params': params}))
        while True:
            m = json.loads(ws.recv())
            if m.get('id') == n:
                return m.get('result', {})

    def js(e):
        return cmd('Runtime.evaluate', expression=e, returnByValue=True).get('result', {}).get('value')

    def pic(name):
        if pics:
            open(os.path.join(pics, name), 'wb').write(base64.b64decode(cmd('Page.captureScreenshot', format='png')['data']))
    for _ in range(60):
        if js('!!window.h4nd'):
            break
        time.sleep(0.5)
    js("document.getElementById('startDemo').click()")
    time.sleep(1.5)
    js("document.getElementById('toChip').click()")
    time.sleep(0.5)
    ok(js("document.querySelector('.su-cards').offsetParent === null") is True, 'nothing to choose')
    ok('D4WN' in (js("document.getElementById('suToTitle').textContent") or ''), 'it says D4WN')
    pic('page-before.png')
    if js("!document.getElementById('suConnect').hidden"):
        js("document.getElementById('suConnect').click()")
    time.sleep(4)
    ok(js("document.getElementById('suState').textContent") == 'Connected: your hand is in D4WN', 'connected: ' + str(js("document.getElementById('suState').textContent")))
    ok('D4WN' in (js("document.getElementById('toText').textContent") or ''), 'the chip: ' + str(js("document.getElementById('toText').textContent")))
    pic('page-connected.png')
    d4.wait(180)
    print('\n'.join(l for l in said if 'h4ndpage' in l or 'FAILED' in l))
    ok(any('pictures a second' in l for l in said) and not any('FAILED' in l for l in said), 'the hand plays in D4WN')
finally:
    if br:
        br.terminate()
    d4.kill()
sys.exit(1 if fails else 0)
