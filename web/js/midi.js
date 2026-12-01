// H4ND - hardware over WebMIDI: a MIDI port of this computer (a USB synth, an interface, a virtual port such as the
// Mac's IAC bus or loopMIDI on Windows), played with the app's own settings.

export class Midi {
  constructor() {
    this.access = null;
    this.outId = '';
    this.onChange = () => {};
    this.error = '';
  }

  get supported() { return typeof navigator !== 'undefined' && !!navigator.requestMIDIAccess; }

  async open() {
    if (this.access || !this.supported) return this.access;
    try {
      this.access = await navigator.requestMIDIAccess({ sysex: false });
      this.access.onstatechange = () => this.onChange();
      this.error = '';
    } catch (e) {
      this.error = 'MIDI was not allowed';
    }
    this.onChange();
    return this.access;
  }

  get outputs() {
    return this.access ? [...this.access.outputs.values()] : [];
  }

  get out() {
    return this.access && this.outId ? this.access.outputs.get(this.outId) || null : null;
  }

  send(bytes) {
    const o = this.out;
    if (o) try { o.send(bytes); } catch {}
  }

  // everything off on this port's channel (the app stops, the port changes)
  panic(channel) {
    const o = this.out;
    if (!o) return;
    const ch = (channel - 1) & 15;
    try {
      o.send([0xb0 | ch, 123, 0]);
      o.send([0xb0 | ch, 64, 0]);
    } catch {}
  }
}
