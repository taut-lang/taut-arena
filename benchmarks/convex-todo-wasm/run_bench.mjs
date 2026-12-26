// Self-contained Convex 10k-Todo 435-case conformance + V8 timing harness.
// Mirrors `waynesutton/new-langs-on-convex` (`spec/SPEC.md`, `spec/cases.mjs`, `scripts/check.mjs`).
// Usage:
//   node run_bench.mjs [build/todo.wasm] [--compare-convex /path/to/new-langs-on-convex]
import { readFileSync, existsSync } from "node:fs";
import { gzipSync } from "node:zlib";
import { resolve, dirname } from "node:path";
import { fileURLToPath } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
const enc = new TextEncoder();

// --- Reference oracle (exact match to spec/reference.mjs) ---
const isWs = (b) => b === 32 || b === 9 || b === 10 || b === 13;
function refClean(input) {
  const out = [];
  let gap = false;
  for (const b of input) {
    if (isWs(b)) { gap = out.length > 0; continue; }
    if (gap) { out.push(32); gap = false; }
    out.push(b);
  }
  if (out.length <= 120) return Uint8Array.from(out);
  let cut = 120;
  while (cut > 0 && (out[cut] & 0xc0) === 0x80) cut--;
  if (cut > 0 && out[cut - 1] === 32) cut--;
  return Uint8Array.from(out.slice(0, cut));
}
function refView(flags, filter) {
  const out = [];
  if (filter !== 2) for (let i = 0; i < flags.length; i++) if (flags[i] === 48) out.push(i);
  if (filter !== 1) for (let i = 0; i < flags.length; i++) if (flags[i] === 49) out.push(i);
  return Uint32Array.from(out);
}
function refLeft(flags) {
  let n = 0;
  for (const f of flags) if (f === 48) n++;
  return n;
}

// --- Exact 435 test cases (spec/cases.mjs) ---
function rng(seed) {
  return () => ((seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0) / 2 ** 32);
}
function genFlags(n, seed) {
  const r = rng(seed);
  return Uint8Array.from({ length: n }, () => (r() < 0.4 ? 49 : 48));
}
function allCases() {
  const hand = [
    ["", ""], ["   ", ""], ["\t\r\n ", ""], ["milk", "milk"], ["  milk  ", "milk"],
    ["buy \t\n  milk", "buy milk"], ["a b", "a b"], ["\nship  it\r\n", "ship it"],
    ["café  ☕ time", "café ☕ time"], ["\u00a0x", "\u00a0x"], ["<b>x</b>  &", "<b>x</b> &"],
    ["a".repeat(120), "a".repeat(120)], ["a".repeat(121), "a".repeat(120)],
    ["a".repeat(119) + "é", "a".repeat(119)], ["a".repeat(118) + "é", "a".repeat(118) + "é"],
    ["a".repeat(118) + "🚀", "a".repeat(118)], ["a".repeat(117) + "🚀z", "a".repeat(117)],
    ["a".repeat(116) + "🚀z", "a".repeat(116) + "🚀"],
    ["a".repeat(119) + " b", "a".repeat(119)], ["a".repeat(119) + "   ", "a".repeat(119)],
    ["é".repeat(100), "é".repeat(60)], ["🚀".repeat(1000), "🚀".repeat(30)],
    [" ".repeat(4000) + "x", "x"], ["x" + " ".repeat(4000) + "y", "x y"],
  ].map(([i, o]) => ({ fn: "clean", input: enc.encode(i), want: enc.encode(o) }));
  const handView = [
    ["", 0, []], ["0", 0, [0]], ["1", 0, [0]], ["10", 0, [1, 0]], ["0110", 0, [0, 3, 1, 2]],
    ["0110", 1, [0, 3]], ["0110", 2, [1, 2]], ["111", 1, []], ["000", 2, []],
  ].map(([f, filter, w]) => ({ fn: "view", input: enc.encode(f), filter, want: Uint32Array.from(w) }));
  const r = rng(42), out = [];
  const bits = ["a", "Z", " ", "  ", "\t", "\n", "é", "☕", "🚀", "-", "\r\n", "todo"];
  for (let i = 0; i < 200; i++) {
    let s = "";
    const n = Math.floor(r() * 120);
    for (let j = 0; j < n; j++) s += bits[Math.floor(r() * bits.length)];
    const input = enc.encode(s);
    out.push({ fn: "clean", input, want: refClean(input) });
  }
  for (let i = 0; i < 100; i++) {
    const input = genFlags(Math.floor(r() * 300), i + 7);
    out.push({ fn: "view", input, filter: i % 3, want: refView(input, i % 3) });
    out.push({ fn: "left", input, want: refLeft(input) });
  }
  const big = genFlags(10000, 1);
  out.push({ fn: "view", input: big, filter: 0, want: refView(big, 0) });
  out.push({ fn: "left", input: big, want: refLeft(big) });
  return [...hand, ...handView, ...out];
}

const same = (a, b) =>
  typeof a === "number" ? a === b : a.length === b.length && a.every((x, i) => x === b[i]);

function conform(l, cases) {
  let pass = 0;
  const fails = [];
  for (const c of cases) {
    let got;
    try {
      got = c.fn === "view" ? l.view(c.input, c.filter) : l[c.fn](c.input);
    } catch (e) {
      fails.push([c.fn, e.message]);
      continue;
    }
    if (same(got, c.want)) pass++;
    else fails.push([c.fn, String(got).slice(0, 80), String(c.want).slice(0, 80)]);
  }
  return { pass, total: pass + fails.length, fails };
}

// Median of 31 batches after 150ms warm-up, in nanoseconds per call (exact match to check.mjs)
function timeNs(fn, ms = 300) {
  const end = performance.now() + ms / 2;
  let n = 0;
  while (performance.now() < end) { fn(); n++; }
  const per = Math.max(1, Math.floor(n / 20));
  const samples = [];
  for (let i = 0; i < 31; i++) {
    const t = performance.now();
    for (let j = 0; j < per; j++) fn();
    samples.push(((performance.now() - t) * 1e6) / per);
  }
  samples.sort((a, b) => a - b);
  return samples[15];
}

async function loadWasm(wasmPath, manifest) {
  const bytes = readFileSync(wasmPath);
  const mod = await WebAssembly.compile(bytes);
  const inst = await WebAssembly.instantiate(mod, {});
  const e = inst.exports;
  const x = { clean: "clean", view: "view", left: "left", memory: "memory", ...manifest.exports };
  if (manifest.init) e[manifest.init]();
  const need = Math.max(manifest.inPtr + 100000, manifest.outPtr + 400000);
  const mem = () => new Uint8Array(e[x.memory].buffer);
  if (mem().length < need && !manifest.maxFlags) {
    e[x.memory].grow(Math.ceil((need - mem().length) / 65536));
  }
  const put = (b) => mem().set(b, manifest.inPtr);
  return {
    kind: "wasm",
    size: bytes.length,
    gz: gzipSync(bytes, { level: 9 }).length,
    imports: WebAssembly.Module.imports(mod).length,
    exports: WebAssembly.Module.exports(mod).map((ex) => ex.name),
    clean: (b) => {
      put(b);
      const n = e[x.clean](manifest.inPtr, b.length, manifest.outPtr);
      return mem().slice(manifest.outPtr, manifest.outPtr + n);
    },
    view: (b, f) => {
      put(b);
      const n = e[x.view](manifest.inPtr, b.length, f, manifest.outPtr);
      return new Uint32Array(mem().slice(manifest.outPtr, manifest.outPtr + n * 4).buffer);
    },
    left: (b) => {
      put(b);
      return e[x.left](manifest.inPtr, b.length) >>> 0;
    },
  };
}

async function loadMetal(wasmPath) {
  const bytes = readFileSync(wasmPath);
  const mod = new WebAssembly.Module(bytes);
  const e = new WebAssembly.Instance(mod).exports;
  const room = (n) => {
    const short = n - e.memory.buffer.byteLength;
    if (short > 0) e.memory.grow(Math.ceil(short / 65536));
    return new Uint8Array(e.memory.buffer);
  };
  const feed = (b) => { const w = (b.length + 7) >> 3; room(w * 8).set(b); e["map.feed"](w); };
  const pull = (n) => { const w = (n + 7) >> 3; room(w * 8); e["map.pull"](w); return new Uint8Array(e.memory.buffer).slice(0, n); };
  return {
    kind: "wasm-batch",
    size: bytes.length,
    gz: gzipSync(bytes, { level: 9 }).length,
    imports: WebAssembly.Module.imports(mod).length,
    clean: (b) => { feed(b); return pull(e.clean(b.length)); },
    view: (b, f) => { feed(b); return new Uint32Array(pull(e.view(b.length, f) * 4).buffer); },
    left: (b) => { feed(b); return e.left(b.length); },
  };
}

function countSourceMetrics(srcPath) {
  const raw = readFileSync(srcPath, "utf8");
  const lines = raw.split(/\r?\n/).filter((l) => {
    const t = l.trim();
    return t.length > 0 && !t.startsWith("//");
  }).length;
  const tokens = (raw.replace(/\/\/[^\n]*/g, "").match(/[A-Za-z_][A-Za-z0-9_]*|[0-9]+|[{}()\[\],.:;?!+\-*\/%&|^=<>]+/g) || []).length;
  return { lines, tokens };
}

const args = process.argv.slice(2);
const cmpIdx = args.indexOf("--compare-convex");
const convexDir = cmpIdx >= 0 ? args[cmpIdx + 1] : null;
const wasmArg = args.find((a, i) => !a.startsWith("--") && (cmpIdx < 0 || i !== cmpIdx + 1)) || resolve(HERE, "build/todo.wasm");
const manifest = JSON.parse(readFileSync(resolve(HERE, "manifest.json"), "utf8"));
const cases = allCases();
const title = enc.encode("  Ship   the \t benchmark  before  the café ☕ closes  ");
const big = genFlags(10000, 1);

async function benchEntry(name, loader) {
  const l = await loader();
  const c = conform(l, cases);
  if (c.fails.length > 0) {
    console.error(`FAIL ${name}: ${c.pass}/${c.total}`, c.fails.slice(0, 3));
    process.exitCode = 1;
  }
  // Median of 3 runs matching Convex bench.ts protocol
  const med3 = (fn) => [timeNs(fn), timeNs(fn), timeNs(fn)].sort((a, b) => a - b)[1];
  const clean_ns = Math.round(med3(() => l.clean(title)));
  const view10k_ns = Math.round(med3(() => l.view(big, 0)));
  const left10k_ns = Math.round(med3(() => l.left(big)));
  return {
    lang: name,
    pass: c.pass,
    total: c.total,
    size_bytes: l.size,
    gz_bytes: l.gz ?? 0,
    imports: l.imports ?? 0,
    clean_ns,
    view10k_ns,
    left10k_ns,
  };
}

const results = [];
results.push(await benchEntry("taut", () => loadWasm(wasmArg, manifest)));

if (convexDir && existsSync(convexDir)) {
  for (const id of ["zerolang", "blood", "rust", "metal", "ultra"]) {
    const mPath = resolve(convexDir, "langs", id, "manifest.json");
    if (!existsSync(mPath)) continue;
    const m = JSON.parse(readFileSync(mPath, "utf8"));
    const art = resolve(convexDir, "langs", id, m.artifact);
    if (m.kind === "wasm-batch") {
      results.push(await benchEntry(id, () => loadMetal(art)));
    } else if (m.kind === "wasm") {
      results.push(await benchEntry(id, () => loadWasm(art, m)));
    }
  }
  results.push(await benchEntry("typescript", async () => ({
    kind: "js", size: 0, gz: 0, imports: 0, clean: refClean, view: refView, left: refLeft,
  })));
}

const srcMetrics = countSourceMetrics(resolve(HERE, "todo.taut"));
console.log(JSON.stringify({ node: process.version, arch: process.arch, source: srcMetrics, results }, null, 2));
