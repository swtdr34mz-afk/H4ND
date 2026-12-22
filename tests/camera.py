#!/usr/bin/env python3
"""The whole way with real pictures: a film of a real hand as Chrome's camera -> the app -> the link -> H4ND FX, with
the browser in front and then covered (another tab before it: the page draws nothing any more, the hand must play on).

  tests/camera.py <site folder with vendor/> <film.mjpeg> <H4ndFxShot> [chrome]      (under xvfb-run)
The film: thumbs up (a fist for H4ND) and a V sign in turn (tests/camera_film.sh)."""
import functools, http.server, json, subprocess, sys, tempfile, threading, time, urllib.request
import websocket  # pip install websocket-client

site, film, shot = sys.argv[1:4]
chrome = sys.argv[4] if len(sys.argv) > 4 else 'google-chrome'
quiet = type('Q', (http.server.SimpleHTTPRequestHandler,), {'log_message': lambda *a: None})
web = http.server.ThreadingHTTPServer(('127.0.0.1', 8177), functools.partial(quiet, directory=site))
threading.Thread(target=web.serve_forever, daemon=True).start()
fx = subprocess.Popen([shot, 'serve', '75'], stdout=subprocess.PIPE, text=True)
said = []
threading.Thread(target=lambda: [said.append(json.loads(l)) for l in fx.stdout if l.startswith('{')], daemon=True).start()
br = subprocess.Popen([chrome, '--no-sandbox', '--no-first-run', '--user-data-dir=' + tempfile.mkdtemp(), '--remote-debugging-port=9377', '--remote-allow-origins=*',
                       '--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--use-fake-ui-for-media-stream', '--use-fake-device-for-media-stream',
                       '--use-file-for-fake-video-capture=' + film, 'http://127.0.0.1:8177/index.html?cpu'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
fails = 0
try:
    def get(path, method='GET'):
        return json.loads(urllib.request.urlopen(urllib.request.Request('http://127.0.0.1:9377' + path, method=method), timeout=10).read())
    tab = None
    for _ in range(60):
        time.sleep(0.5)
        try:
            tab = [t for t in get('/json') if '8177' in t['url'] and t['type'] == 'page'][0]
            break
        except Exception:
            pass
    ws, n = websocket.create_connection(tab['webSocketDebuggerUrl'], timeout=30), 0

    def js(e):
        global n
        n += 1
        ws.send(json.dumps({'id': n, 'method': 'Runtime.evaluate', 'params': {'expression': e, 'returnByValue': True}}))
        while True:
            m = json.loads(ws.recv())
            if m.get('id') == n:
                return m['result']['result'].get('value')
    for _ in range(40):
        if js('!!window.h4nd'):
            break
        time.sleep(0.5)
    js("document.getElementById('startCam').click()")
    for _ in range(60):
        time.sleep(0.5)
        if js('h4nd.hands.length'):
            break
    js("document.getElementById('suSkip').click(); document.querySelector('.su-card[data-to=fx]').click(); document.getElementById('suConnect').click()")
    time.sleep(5)

    def look(name, need):
        global fails
        a, d, at = js('h4nd.drawnAt'), js('document.hidden'), len(said)
        time.sleep(8.5)
        got = said[at:]
        fr, hand, froz = (sum(x[k] for x in got) / max(1, len(got)) for k in ('frames', 'hand', 'frozen'))
        ok = need(d, js('h4nd.drawnAt') != a, fr, hand, froz)
        fails += not ok
        print(f"{'ok  ' if ok else 'FAIL'}  {name}: hidden {d}, page drawn {js('h4nd.drawnAt') != a}; in the plugin {fr:.0f} pictures a second, a hand {hand:.0f} % and a fist {froz:.0f} % of the time"
              f"  ({js('document.getElementById(`toText`).textContent')}, {js('document.getElementById(`suState`).textContent')})", flush=True)
    look('in front', lambda hid, drawn, fr, hand, froz: not hid and drawn and fr >= 1 and hand > 5)   # (without a graphics chip the drawing takes nearly all the time)
    get('/json/new?about:blank', 'PUT')
    time.sleep(4)
    look('covered', lambda hid, drawn, fr, hand, froz: hid and not drawn and fr >= 8 and hand > 90 and 20 < froz < 80)
    time.sleep(8)
    look('covered a while', lambda hid, drawn, fr, hand, froz: hid and not drawn and fr >= 8 and hand > 90 and 20 < froz < 80)
finally:
    br.terminate()
    fx.terminate()
sys.exit(1 if fails else 0)
