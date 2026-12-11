# Kestrel — agent guide

Live monocular object geolocation & tracking. An Android phone detects and labels objects, and the operator taps the ones to track. The laptop geolocates and tracks the selected targets and shows them on a browser map.

Read these before designing anything:
- `SPEC.md`: requirements.
- `docs/architecture.md`: where things run, the real-time model, the build.
- `docs/stream-protocol.md`: the phone→laptop wire format.

## Layout

| Path | Lang / build | What |
|---|---|---|
| `packages/kestrel` | C++20 lib (CMake) + nanobind → Python `kestrel` (uv) | Core: camera model, frames (ENU/ECEF/WGS84), geolocation + J Σ Jᵀ, EKF, re-association, metrics, stream decoding. Eigen only: no I/O frameworks, no GUI. |
| `apps/pipeline` | C++20 executable (CMake) | The application: live or recorded stream → geolocation of selected detections → EKF tracks. Records sessions; Crow serves the phone ingest, the web map (`web/`, plain HTML + Leaflet) and the browser WebSocket. |
| `apps/sim` | Python (uv) | Simulator + Monte Carlo validation of the uncertainty model, using the core via bindings. |
| `apps/replay` | Python (uv) | Rerun 3D replay of recordings and pipeline output. |
| `apps/android` | Kotlin (Gradle, single module) | Phone app: detection, 2D tracking (`car1`), tap-to-select, streaming. |

## Rules

- **One implementation of the math:** in the C++ core. Python calls it through the bindings, so never re-implement core math in Python. Python tests may cross-check the core: Monte Carlo, numerical Jacobians.
- **Dependency direction:** apps depend on core; core depends on no app.
- **Live = replay:** live and recorded sources must yield identical messages. Never add a code path that only exists live.
- **Tests:** in each package's `tests/`, `*.cpp` for Catch2 and `test_*.py` for pytest.
- **C++ dependencies:** added with `FetchContent` in the CMakeLists of the target that first uses them.

## Commands

Every app runs in a container (`compose.yaml`):

```bash
docker compose up --build pipeline        # http://localhost:8000
docker compose run --rm --build sim       # likewise: replay
docker compose run --rm --build android   # builds dist/kestrel-android-debug.apk → adb install
```

Native, for the dev loop:

```bash
# C++: core + pipeline + Catch2 tests
cmake -S . -B build && cmake --build build -j && ctest --test-dir build --output-on-failure
./build/apps/pipeline/kestrel-pipeline

# Python: builds the core extension, then tests + lint
uv sync --all-packages
uv run pytest
uv run ruff check && uv run ruff format --check
uv add --package kestrel-sim matplotlib   # add a dep to one Python member
```

CI (`.github/workflows/ci.yml`) has two jobs:
- `python`: lint + pytest.
- `containers`: builds every image. The pipeline image build runs the C++ tests, and the android image builds the APK.

## Local-only folders (gitignored)

- `pm/`: tickets; format in `pm/README.md`. Pick up work from here and update `status:` as you go.
- `.claude/skills/`: project skills.
- `data/`, `outputs/`: recordings and results; never commit.
- `build/`: CMake output. `dist/`: built APKs.
