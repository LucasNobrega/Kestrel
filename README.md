# Kestrel

Live monocular object geolocation & tracking. An Android phone detects and labels objects (`car1`, `bike2`), and the operator taps the ones to track. A laptop geolocates them (with covariance), tracks them, and shows them on a browser map. See [SPEC.md](SPEC.md) and the [system overview](docs/architecture.md).

## Repository

```
packages/kestrel     C++ core (geometry, uncertainty, tracking, metrics) + Python bindings
apps/pipeline        C++ application: live/recorded stream → tracks, serves the web map
apps/android         phone app (Kotlin): detect, label, tap-to-select, stream
apps/sim             simulator + Monte Carlo validation (Python)
apps/replay          Rerun 3D replay (Python)
docs                 architecture and design notes
.github/workflows    CI
```

## Quickstart

Everything runs in containers; only Docker is required.

```bash
docker compose up --build pipeline        # http://localhost:8000
docker compose run --rm --build sim       # likewise: replay
docker compose run --rm --build android   # dist/kestrel-android-debug.apk → adb install
```

Native dev loop: CMake ≥ 3.24, a C++20 compiler, and [uv](https://docs.astral.sh/uv/).

```bash
cmake -S . -B build && cmake --build build -j && ctest --test-dir build   # C++
uv sync --all-packages && uv run pytest                                    # Python
```
