// SPDX-License-Identifier: MPL-2.0
class Labo extends AudioWorkletProcessor {
  constructor(o) {
    super();
    this.x = new WebAssembly.Instance(new WebAssembly.Module(o.processorOptions.wasm), {}).exports;
    this.x.lab_init(1);
    this.port.onmessage = ({ data }) => {
      if (data.son) {
        new Uint8Array(this.x.memory.buffer).set(data.son, this.x.lab_buffer());
        this.x.lab_patch_load(data.son.length);
      } else if (data.banque) {
        new Uint8Array(this.x.memory.buffer).set(data.banque, this.x.smp_buf());
        this.x.smp_load(data.banque.length);
      } else if (data.projet) {
        new Uint8Array(this.x.memory.buffer).set(data.projet, this.x.seq_buffer());
        this.x.seq_read(data.projet.length);
      } else {
        this.x[data.f](...data.a);
        if (data.f === 'lab_mode') this.seq = data.a[0], this.p = this.e = undefined;
      }
    };
  }
  process(_, [[g, d]]) {
    const n = g.length, f = new Float32Array(this.x.memory.buffer, this.x.lab_render(n), 2 * n);
    g.set(f.subarray(0, n));
    if (d) d.set(f.subarray(n));
    if (this.seq) {
      const e = Array.from({ length: 22 }, (_, i) => (i < 16 ? this.x.seq_now(i) : i < 17 ? this.x.seq_mode() : this.x.live_now(i - 17))), c = e.join();
      if (c !== this.e) this.e = c, this.port.postMessage({ seq: e });
      return true;
    }
    const p = this.x.lab_step();
    if (p !== this.p) this.port.postMessage({ pas: this.p = p });
    return true;
  }
}
registerProcessor('labo', Labo);
