#!/usr/bin/env python3
"""One and two hands, tracked on the thread and on the page, with a light and a dark film: a hand must be seen in all.

  tests/modes.py <site folder with vendor/> <film.mjpeg>      (by hand: needs playwright, Chrome, ffmpeg)
The film: tests/camera_film.sh"""
import http.server, subprocess, sys, tempfile, threading
from playwright.sync_api import sync_playwright

site, film = sys.argv[1:3]
dark = tempfile.mkdtemp() + '/dark.mjpeg'
subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', film, '-vf', 'lutyuv=y=16+(val-16)*0.2', '-pix_fmt', 'yuvj420p', '-c:v', 'mjpeg', '-q:v', '3', dark], check=True)


class Quiet(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *a, **k): super().__init__(*a, directory=site, **k)
    def log_message(self, *a): pass


threading.Thread(target=http.server.ThreadingHTTPServer(('127.0.0.1', 8178), Quiet).serve_forever, daemon=True).start()
fails = 0
with sync_playwright() as p:
    for name, f in (('light', film), ('dark', dark)):
        b = p.chromium.launch(executable_path='/usr/bin/google-chrome', args=['--no-sandbox', '--use-fake-ui-for-media-stream', '--use-fake-device-for-media-stream', '--use-file-for-fake-video-capture=' + f])
        for thread in (True, False):
            pg, bad = b.new_page(viewport={'width': 640, 'height': 360}), []
            pg.on('console', lambda m: bad.append(m.text[:160]) if m.type in ('warning', 'error') and 'H4ND' in m.text else None)
            pg.on('pageerror', lambda e: bad.append(str(e)[:200]))
            if not thread:
                pg.add_init_script('delete window.MediaStreamTrackProcessor')
            pg.goto('http://127.0.0.1:8178/index.html?cpu')
            pg.wait_for_timeout(500)
            pg.evaluate("()=>document.getElementById('startCam').click()")
            pg.wait_for_timeout(5000)
            for hands in (1, 2):
                pg.evaluate('(n)=>h4nd.tracker.set({hands:n})', hands)
                pg.wait_for_timeout(4500)   # (two hands in the dark: about 18 pictures until one is found, slow without a graphics chip)
                pg.evaluate('()=>{const t=h4nd.tracker;window.n=window.k=0;t.o||=t.onHands;t.onHands=(m)=>{n++;k+=m.hands.length>0;t.o(m)}}')
                pg.wait_for_timeout(5000)
                n, k = pg.evaluate('()=>[n,k]')
                ok = n > 5 and k > 0.6 * n and not bad
                fails += not ok
                print(f"{'ok  ' if ok else 'FAIL'}  {name}, {'thread' if thread else 'page'}, {hands} hand(s): {n / 5:.1f} pictures a second, a hand in {100 * k / max(1, n):.0f} %", *bad, flush=True)
            pg.close()
        b.close()
sys.exit(1 if fails else 0)
