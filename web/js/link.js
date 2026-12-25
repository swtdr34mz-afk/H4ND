// H4ND - the link to H4ND LINK, the plugin in the DAW. Every H4ND LINK opens a small socket on this computer only
// (127.0.0.1, ports 47861-47868, one per instance); the app looks for them every two seconds and sends each the
// hands, 60 times a second. Each plugin turns them into MIDI with its own settings.

export const PORTS = [47861, 47862, 47863, 47864, 47865, 47866, 47867, 47868];

// the hands of one picture as the plugins read them (src/LinkProtocol.h)
// freeze: FREEZE was pressed in the app (a fist the plugins see themselves, each has its own rule for it)
export const frameOf = (hands, t, aspect, freeze = false) => JSON.stringify({
  type: 'frame',
  ...(freeze ? { freeze: 1 } : {}),
  t: Math.round(t),
  aspect: +aspect.toFixed(4),
  hands: hands.map((h) => ({
    side: h.f.side,
    x: +h.f.x.toFixed(4), y: +h.f.y.toFixed(4), dist: +h.f.dist.toFixed(4),
    fist: +h.f.fist.toFixed(3), fingers: h.f.fingers, turn: +h.f.turn.toFixed(4), pinch: +h.f.pinch.toFixed(4),
    lm: h.pts.flatMap((p) => [+p.x.toFixed(3), +p.y.toFixed(3)]),
  })),
});

export class Link {
  constructor() {
    this.socks = new Map();     // port -> { ws, info, open }
    this.onChange = () => {};
    this.timer = null;
  }

  // may this page talk to programs on this computer? 'granted', 'denied', 'prompt' (Chrome 142 and later ask once), or
  // 'granted' where the browser does not ask
  async permission() {
    for (const name of ['loopback-network', 'local-network-access']) {
      try {
        const st = await navigator.permissions.query({ name });
        st.onchange = () => this.onChange();
        return st.state;
      } catch {}
    }
    return 'granted';
  }

  start() {
    if (this.timer) return;
    this.scan();
    this.timer = setInterval(() => this.scan(), 2000);
  }

  stop() {
    clearInterval(this.timer);
    this.timer = null;
    for (const s of this.socks.values()) try { s.ws.close(); } catch {}
    this.socks.clear();
    this.onChange();
  }

  scan() {
    for (const port of PORTS) {
      if (this.socks.has(port)) continue;
      let ws;
      try {
        ws = new WebSocket(`ws://127.0.0.1:${port}/h4nd`);
      } catch {
        continue;
      }
      const s = { ws, info: null, open: false, port };
      this.socks.set(port, s);
      ws.onopen = () => {
        s.open = true;
        ws.send(JSON.stringify({ type: 'hello', app: 'H4ND', version: 1 }));
        this.onChange();
      };
      ws.onmessage = (m) => {
        try {
          const j = JSON.parse(m.data);
          if (j.type === 'hello' || j.type === 'status') {
            s.info = { ...(s.info || {}), ...j };
            this.onChange();
          }
        } catch {}
      };
      const gone = () => {
        if (this.socks.get(port) === s) this.socks.delete(port);
        if (s.open) this.onChange();
      };
      ws.onclose = gone;
      ws.onerror = () => {};
    }
  }

  get linked() {
    return [...this.socks.values()].filter((s) => s.open);
  }

  // the hands of one picture: features (and the points, so the plugin can draw them)
  send(hands, t, aspect = 16 / 9, freeze = false) {
    const open = this.linked;
    if (!open.length) return;
    const msg = frameOf(hands, t, aspect, freeze);
    for (const s of open) if (s.ws.bufferedAmount < 65536) s.ws.send(msg);
  }
}
