# PRPL (`thecharge/prpl-lang`) — Source & Reproducible Linux x86-64 Recipe

- **Host Status on Apple Silicon (macOS ARM64)**: `source_only` (not installed natively on Apple Silicon host — source & reproducible Linux x86-64 recipe ready).
- **Reason**: Upstream [`thecharge/prpl-lang` `v1.0.0-alpha.8.5`](https://github.com/thecharge/prpl-lang/releases/tag/v1.0.0-alpha.8.5) currently ships prebuilt binaries strictly for **`linux-x86_64`** (`prpl-v1.0.0-alpha.8.5-linux-x86_64.tar.gz`) and a browser Wasm bundle (no native `macos-arm64` release asset; running an x86-64 Linux binary under Rosetta/QEMU emulation would distort timings vs native Apple Silicon M4 Max binaries).
- **Upstream Published Reference (`[upstream published, different hardware]`)**: On AMD Ryzen 7 PRO 8840HS / Ubuntu 24.04 (`lang-bench-360`, `v1.0.0-alpha.8.5`), PRPL reports `W3 Ledger (1M tx)` `9.6 ms` (Z3 proved), `W5 Edge Cold-Start` `0.83 ms`, stripped binary `79 KiB`, Peak RSS `0.26 MiB`, and incremental rebuild `16 ms` (cold `2,590 ms`). These upstream numbers are kept strictly separated from live Apple M4 Max measurements in `RESULTS.md` and `matrix.json`.

## Reproducible Build & Verification Recipe (`linux/amd64` Host or Docker)

```bash
docker run --rm --platform linux/amd64 -v "$PWD:/work" -w /work ubuntu:24.04 bash -c '
  set -euo pipefail
  apt-get update -qq && apt-get install -y -qq curl ca-certificates gcc
  curl -fsSL https://github.com/thecharge/prpl-lang/releases/download/v1.0.0-alpha.8.5/prpl-v1.0.0-alpha.8.5-linux-x86_64.tar.gz -o /tmp/prpl.tar.gz
  tar -xzf /tmp/prpl.tar.gz -C /usr/local/bin
  prpl --version
  prpl prove suite.prpl
  prpl build --release suite.prpl -o /tmp/prpl_suite && /tmp/prpl_suite
  prpl build --release min_cli.prpl -o /tmp/prpl_min && /tmp/prpl_min
'
```
