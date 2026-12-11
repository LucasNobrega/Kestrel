# System overview

The Android phone detects and labels objects (`car1`, `bike2`, `person1`) live, and the operator taps the ones to track. The phone streams those detections, its IMU and GPS, and reduced-rate video to a laptop over WiFi. The laptop geolocates the selected targets with covariance, tracks them in a local ENU frame, and shows them live on a map in the browser. Every session is recorded, and a recording can be replayed through the same code.

## Who does what

The split follows what each side needs:
- **Phone:** everything that needs the full pixel stream in real time or a human's touch: detection, 2D tracking (labels) and selection. That way video never has to cross WiFi at full rate.
- **Laptop:** everything that needs calibration, covariance and filtering: geolocation, J Σ Jᵀ, the EKF, re-association, recording, the map and evaluation. This is the core of the project, written in C++ and tested from both C++ and Python.

## Where things run

```
 FIELD                                     LAPTOP: kestrel-pipeline (one C++ process) 
┌─────────────────────────────┐          ┌──────────────────────────────────────────────────────┐
│ Phone A on pole: apps/android│ WebSocket│  ingest ──▶ recorder ──▶ data/<session>/stream.bin   │
│  camera ─▶ YOLO (TFLite/GPU) │─(WiFi)──▶│    │                                                 │
│        ─▶ 2D tracker: car1…  │  dets +  │    ▼                                                 │
│  preview: boxes + labels     │  sensors │  selected dets + pose(t) ─▶ geolocate ─▶ EKF per     │
│  operator taps ─▶ selected   │  + video │                             (J Σ Jᵀ)     target      │
│  IMU + GPS, one clock (ns)   │  @ low fps│    │                                                │
└─────────────────────────────┘          │    ▼                                                 │
┌─────────────────────────────┐  HTTP +  │  web server ── GET /   (map page)                    │
│ Browser (any device on LAN)  │◀── WS ───│             └─ WS /live (selected-target updates)   │
└─────────────────────────────┘          └──────────────────────────────────────────────────────┘
                                                     │ same core code
                                                     ▼
                     apps/sim (synthetic dets), apps/replay (Rerun 3D), offline evaluation

 GITHUB: Actions CI runs lint + tests (no deploy).   No GPU needed: the model is pretrained.
```

- **Network:** a local WiFi network. The phone's hotspot works in the field, and it also gives the laptop internet for map tiles.
- **Map address:** `http://<laptop-ip>:8000` from any device on that network.

## Components

| Component | Runs on | What it does |
|---|---|---|
| `apps/android` | Phone A | Kotlin. Camera2 → YOLO (TFLite, GPU delegate) → ByteTrack-style 2D tracker → labels. The preview draws boxes and labels, and tapping a box toggles selection. Streams over one WebSocket ([stream protocol](stream-protocol.md)). Locks focus and zoom and disables stabilisation so the intrinsics stay valid. |
| `apps/pipeline` | Laptop | C++ executable, the application. Crow serves the phone ingest WebSocket, the map page and the browser WebSocket from the same process. Reads from a **source**, either the live WebSocket or a recorded `stream.bin`. Both yield the same messages, so the code doesn't care which one it's reading. For each selected detection it computes the pose at time t, intersects the ray with the ground, propagates J Σ Jᵀ and updates that target's EKF. It then serves the web map and writes results to `outputs/<run>/`. |
| `apps/pipeline` web map | Browser | One static HTML page: Leaflet on satellite tiles. Shows the camera position and field of view, plus each selected target with its label, 2σ ellipse and trail. No build step. |
| `packages/kestrel` (core) | Laptop | C++ library (Eigen): camera model, frames, ray ∩ ground, J Σ Jᵀ, EKF, re-association, metrics, and the stream-format decoder. Linked into the pipeline, and exposed to Python through nanobind as `import kestrel`. |
| `apps/sim` | Laptop | Python. Generates synthetic poses and labelled detections with known truth, then runs the same C++ core through the bindings. Phase 0 validation. |
| `apps/replay` | Laptop | Python. Rerun 3D view for engineering: frames with boxes, rays, camera pose, ellipses. Reads recordings and run outputs. |

## Target lifecycle

```
 phone: detected ──(tracker assigns car1)──▶ shown in preview ──tap──▶ selected ──tap──▶ deselected
                                                                            │
 laptop:                         first selected det ─▶ EKF created ─▶ updated each det ─▶ dropped when
                                                                            │             deselected
 browser:                                                   appears on map, ellipse + trail
```

- **Selection is part of each detection** (`selected: true`), not a separate event. The laptop needs no extra state to stay in sync, and a replay or a reconnect gets it right automatically.
- **Classes and motion model:** cars, bicycles and people, all pretrained COCO classes, all touching the ground. One constant-velocity motion model covers all of them, and a parked car is just near-zero velocity.
- **Lost labels:** if the phone's tracker loses `car1` and re-finds it as `car3`, the laptop gates `car3` against recently lost tracks in ENU (Mahalanobis distance). It shows the result as `car1` and records the merge.

## Real-time model

```
 WS messages ──▶ recorder (writes every message, never drops)
      ├─ sensor samples ─▶ pose buffer (keeps all; interpolates attitude at detection time t)
      ├─ det messages ───▶ selected objects ─▶ geolocate(bbox, pose(t)) ─▶ EKF ─▶ /live broadcast
      └─ frames ─────────▶ recorded only (replay / debugging / offline evaluation)
```

- **The laptop's per-detection work is cheap:** a ray, a Jacobian and an EKF update. Keeping up with the phone's detection rate is easy, and nothing has to be dropped.
- **All timing comes from the phone's clock.** WiFi jitter adds latency, but it never misaligns a detection with its pose.
- **Latency is measured at every stage:** phone inference (reported in the det message), network, geolocation, broadcast. It's logged for success criterion 6.

## Web map updates

The server pushes one JSON message to every connected browser after each update:

```json
{
  "t": 123456789000,
  "camera": {"lat": -23.5, "lon": -46.6, "heading_deg": 87.0, "hfov_deg": 66.0},
  "targets": [
    {"label": "car1", "cls": "car", "lat": -23.50012, "lon": -46.60021,
     "cov_en": [[0.8, 0.1], [0.1, 1.9]], "trail": [[-23.50010, -46.60019]]}
  ]
}
```

`cov_en` is the 2×2 east/north position covariance in m². The page draws its 2σ ellipse. Only selected targets are sent.

## Data on disk

```
data/<session>/stream.bin      every received message, length-prefixed (format in stream-protocol.md)
data/<session>/calib.yaml      K, distortion, R_body←cam, time offset
outputs/<run>/                 geolocated tracks, metrics, latency log
```

## Frames

Everything is computed in a local ENU frame whose origin is a court corner, and converted to WGS84 only for output and the map (SPEC §5).

## Languages

- **Kotlin on the phone,** because the camera, sensors, on-device inference and touch UI all need it.
- **C++ for the core and the pipeline.** The live application is one native process: core math in Eigen, and Crow for HTTP and WebSockets. The same core could later run on the phone through the NDK.
- **Python around the core:** the simulator, Monte Carlo, evaluation, plots, Rerun replay and calibration (OpenCV). Those tools are Python-first. They call the C++ core through nanobind, so there's only ever **one implementation** of the math.
- **Plain JS in the browser:** one page, no build step.

## Build

| What | Built by | Command |
|---|---|---|
| Core library, pipeline, C++ tests | CMake (top-level `CMakeLists.txt`) | `cmake -S . -B build && cmake --build build -j && ctest --test-dir build` |
| Core as Python extension (`import kestrel`) + Python apps | uv → scikit-build-core → CMake (`packages/kestrel/CMakeLists.txt`) | `uv sync --all-packages` (rebuilds when `.cpp`/`.hpp` change) |
| Android app | Gradle (Android Gradle Plugin + Kotlin) | `gradle assembleDebug` in `apps/android` |

Each app also has a `Dockerfile`, and `compose.yaml` ties them together:
- **Pipeline image:** builds with CMake and runs the C++ tests while it builds. The runtime image is about 120 MB.
- **Python images (sim, replay):** build the core extension with uv.
- **Android image:** produces the APK. The app itself runs on the phone, not in a container.
