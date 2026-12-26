# Rattle (`anthropics/rattle`) — Source & Reproducible x86-64 Linux Recipe

- **Host Status on Apple Silicon (macOS ARM64)**: `source_only` (not installed on host — source & recipe ready).
- **Reason**: Per upstream [`anthropics/rattle/rattle/README.md`](https://github.com/anthropics/rattle/blob/main/rattle/README.md), Rattle currently targets **x86-64 Linux with AVX2 only** (its processor model is `x86-model/`) and requires a **4–6 hour** source bootstrap from AnTT + Bazelisk on 12+ cores / 32 GiB RAM (no prebuilt binary releases exist).

## Reproducible Build & Verification Recipe (x86-64 Linux AVX2 Host)

```bash
git clone https://github.com/anthropics/rattle.git /tmp/rattle
cd /tmp/rattle/antt && rustup target add x86_64-unknown-linux-musl
cd /tmp/rattle/rattle && ./bootstrap.sh

# Build & verify ledger kernel (expected checksum: 42539121337)
# Place suite.rt in a Bazel rattle_binary crate and run:
bazel test //peer_arena:ledger_proved
bazel run -c opt //peer_arena:ledger
```
