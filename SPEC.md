# Kestrel — Monocular Object Geolocation & Tracking from a Smartphone

> *A kestrel hovers high above the ground, spots its target, and pinpoints exactly where it is — using vision alone. This project does the same with a phone camera.*

**Status:** Draft v0.3
**Author:** Lucas
**Date:** December 2026

---

## 1. Objective

Using only a smartphone (camera + IMU + GPS), detect objects in video, estimate their **real-world position (lat / long / alt)** with **calibrated uncertainty**, and **track them over time** — without LIDAR, radar, or any active ranging.

> 2D detections in → geodetic positions + covariance + tracks out, **live**: the phone detects and labels objects (`car1`, `bike2`, `person1`), the operator taps the ones to track, and their positions appear on a map in the browser.

### 1.1 Why
This is a low-cost analogue of a real industry problem: putting what a camera sees on a map from a moving platform (drones, ground robots, vehicles). The phone stands in for the drone; a sports court stands in for the field.

Relevant applications:
- UAV/defence target geolocation
- Search and rescue (drone spots a person → coordinates for ground teams)
- Agriculture and mining (animals, vehicles, hazards)
- Traffic and sports analytics

### 1.2 Portfolio goal
Demonstrate end-to-end, production-minded camera-based localisation: calibration, sensor timing, geometry, uncertainty propagation, tracking, and rigorous evaluation against ground truth.

---

## 2. Scope

### In scope
- Monocular camera geolocation from a static and a moving phone
- Ground-plane (and optionally DEM) intersection for range resolution
- Analytic uncertainty propagation (Σ_p ≈ J Σ_θ Jᵀ)
- On-device detection, classification and 2D tracking with stable per-object labels (`car1`, `bike2`)
- Operator selects which targets to track by tapping them on the phone
- Multi-target tracking of the selected targets in a local ENU frame
- Quantitative evaluation against surveyed ground truth
- Simulation for validation of the geometry and uncertainty model
- Live streaming of detections + IMU + GPS (and reduced-rate video for recording) from an Android phone to the laptop (custom app)
- Real-time processing on the laptop; every live session is recorded and can be replayed through the same code
- Browser map interface showing the selected targets, uncertainty ellipses and tracks live

### Out of scope (v1)
- Full visual SLAM / VIO
- Geolocation / filtering on the phone: the phone detects and selects, and the laptop estimates positions
- Selecting targets from the web map (selection is on the phone only)
- Access from outside the local network (the map is served on the LAN only)
- Non-planar terrain beyond a simple DEM
- Night / thermal imagery

---

## 3. Hardware & Setup

| Item | Role |
|---|---|
| Phone A (Android) | **Platform sensor + operator UI**: Kestrel app detects and labels objects, operator taps to select; streams detections + IMU + orientation + GPS (+ reduced-rate video), all on one clock |
| Phone B | **Ground truth / second sensor** — GPS logger on target, or second camera (stretch) |
| Laptop | Live geolocation + tracking, recording, serves the web map, offline evaluation |
| WiFi network | Phone → laptop stream and browser access (phone hotspot works in the field and also gives map tiles internet) |
| Pole / tripod / mount | Fixes Phone A at a known height above ground |
| ChArUco board | Intrinsic calibration (printed or displayed on screen) |
| Tennis court / sports field | **Ground-truth reference frame** (line markings with known dimensions) |

**Ground truth strategy:** a tennis court is 23.77 m × 10.97 m with precisely known line positions. Targets placed at line intersections, or moving along lines, give centimetre-level ground truth in a local frame — far better than phone GPS (~3–5 m).

---

## 4. System Overview

```
 PHONE ─────────────────────────────────────────┐  LAPTOP ─────────────────────────────
 ┌───────────┐   ┌──────────────┐   ┌──────────┐ │  ┌────────────┐   ┌──────────┐
 │  Capture  │──▶│ Detection +  │──▶│ Operator │─┼─▶│ Geolocation│──▶│ Tracking │──▶ Map + Tracks
 │ video+IMU │   │ 2D tracking  │   │ taps to  │ │  │ ray ∩ ground│   │ EKF/ENU  │    + Covariance
 │  +GPS     │   │ (car1, bike2)│   │ select   │ │  │ + J Σ Jᵀ   │   │          │
 └───────────┘   └──────────────┘   └──────────┘ │  └────────────┘   └──────────┘
 ────────────────────────────────────────────────┘        ▲ calibration (K, R_body←cam, Δt)
                                                                            │
                                                              Browser map ◀─┤
                                                                     ┌──────▼──────┐
                                                                     │ Evaluation  │
                                                                     │ vs. ground  │
                                                                     │   truth     │
                                                                     └─────────────┘
```

### 4.1 Modules

1. **Capture & stream** (phone): an Android app streams detections, sensor samples (accelerometer, gyroscope, rotation vector / attitude, GPS, magnetometer) and reduced-rate video frames over WiFi, all timestamped on the phone's `elapsedRealtimeNanos` clock. The laptop records every stream to disk as it receives it. Protocol: `docs/stream-protocol.md`.
2. **Sync & Calibration**
   - Camera intrinsics K and distortion coefficients (ChArUco, OpenCV).
   - Camera ↔ IMU extrinsic rotation.
   - Camera ↔ IMU time offset estimation.
3. **Detection, 2D tracking & selection** (phone)
   - Pretrained COCO YOLO exported to TFLite, running on the phone's GPU. Target classes are **car, bicycle and person**: all ground-contact objects, and all in COCO, so no training is needed. Export: `uvx --from ultralytics yolo export model=yolo11n.pt format=tflite imgsz=320`.
   - An image-space tracker (ByteTrack-style) gives each object a stable label: class + per-class counter (`car1`, `bike2`).
   - The camera preview draws boxes and labels. Tapping a box toggles whether that target is tracked, and every detection message carries the selection.
4. **Geolocation**
   - Undistort detection point (bbox bottom-centre for ground contact).
   - Back-project to bearing ray: d_cam = K⁻¹ũ / ‖K⁻¹ũ‖.
   - Rotate to world: d_world = R_world←body · R_body←cam · d_cam.
   - Intersect with ground plane (or DEM) to resolve range.
   - Propagate uncertainty: Σ_p ≈ J Σ_θ Jᵀ.
5. **Tracking** (laptop): one EKF per selected target in the local ENU frame, using a constant-velocity motion model for every class (a parked car is just near-zero velocity). The phone's 2D labels handle data association. World-frame re-association (Mahalanobis gating) merges a target that the phone lost and re-found under a new label. GM-PHD / PMBM is a stretch goal.
6. **Evaluation & Visualisation**: metrics, plots, 3D replay (Rerun).
7. **Web map** (browser): the laptop serves a page (Leaflet on satellite tiles) that shows the camera and the **selected** targets with their labels, 2σ ellipses and track trails, updated live over a WebSocket.

---

## 5. Coordinate Frames

| Frame | Convention |
|---|---|
| Image | pixels (u, v), origin top-left |
| Camera optical | x right, y down, z forward |
| Phone body | per OS sensor convention (document explicitly) |
| Local world | ENU, origin at a court corner |
| Global | WGS84 (lat, long, alt) via ECEF |

All transforms are documented and unit-tested (round-trip project → back-project).

---

## 6. Uncertainty Model

State the error sources θ and their assumed covariance Σ_θ:

| Source | Symbol | Initial assumption |
|---|---|---|
| Pixel / detection noise | σ_u, σ_v | from bbox jitter, size-dependent |
| Attitude (roll, pitch, yaw) | σ_φ, σ_θ, σ_ψ | from phone orientation filter specs / measured |
| Camera height | σ_h | from mount measurement |
| Platform position | σ_xy | GPS / known placement |
| Time offset | σ_t | from calibration |

Position covariance:

$$\Sigma_p \approx J \, \Sigma_\theta \, J^\top, \quad J = \frac{\partial\, p}{\partial\, \theta}$$

Validated by Monte Carlo in simulation and by NEES on real data.

---

## 7. Evaluation

| Metric | Purpose |
|---|---|
| Position error (median, 95th percentile) vs range | Accuracy |
| Error vs depression angle | Geometry sensitivity |
| NEES / NIS | Covariance consistency (is the uncertainty honest?) |
| GOSPA over time | Multi-target tracking quality |
| ID switches, track fragmentation | Track continuity |
| Sensitivity sweeps (attitude, timing, pixel noise) | Error budget breakdown |

---

## 8. Milestones

| Phase | Deliverable | Est. |
|---|---|---|
| **0 — Simulation** | C++ core geometry + Python simulator (via bindings); Monte Carlo vs analytic J Σ Jᵀ; error vs geometry plots | Weekend |
| **1 — Capture & Calibration** | Android app streaming sensors + frames; laptop ingest + recorder; intrinsics; time-offset estimate | Weeks 1–2 |
| **2 — On-phone detection & selection** | COCO YOLO → TFLite on phone; 2D tracker with `car1` labels; tap to select; detections in the stream | Week 3 |
| **3 — Static camera, static targets** | Phone on pole at court; geolocation vs ground truth (on recorded streams) | Week 4 |
| **4 — Live + map** | Live geolocation of selected targets; browser map with labels + ellipses | Week 5 |
| **5 — Moving camera, moving targets** | Walking platform; per-target EKF; world-frame re-association; GOSPA, NEES | Weeks 6–7 |
| **6 — Stretch (pick 1–2)** | Multi-view triangulation of static targets; GM-PHD / PMBM; two-phone triangulation; learned measurement covariance; online bias/time-offset estimation; C++ core on the phone (NDK); Phone B streams its GPS as live ground truth | Weeks 8+ |

---

## 9. Success Criteria

1. **Accuracy:** reported median and 95th-percentile error at defined ranges (target: ~1–2 m median at 30 m, to be confirmed by simulation).
2. **Consistency:** NEES within the χ² confidence bounds for the majority of the run.
3. **Explainability:** documented error budget showing which sources dominate and where the system fails.
4. **Tracking:** stable IDs for selected moving targets (phone labels + world-frame re-association); GOSPA reported.
5. **Reproducibility:** one command reproduces the results from a recorded dataset.
6. **Live:** a target tapped on the phone appears on the browser map within ~0.5 s, and its position updates live; latency is measured and reported for each stage.

---

## 10. Tech Stack

- **Language:** C++20 (core library + pipeline application); Python (simulator, evaluation, replay, calibration, via nanobind bindings to the core); Kotlin (Android app)
- **C++ libraries:** Eigen, Crow (+ Asio), nlohmann/json, GeographicLib; Catch2 for tests; all via CMake `FetchContent`
- **Python libraries:** nanobind + scikit-build-core (bindings), NumPy, SciPy, OpenCV (offline calibration), Matplotlib; `ultralytics` only for the one-off model export
- **On-device ML:** YOLO → TFLite (LiteRT) with GPU delegate; ByteTrack-style 2D tracker
- **Streaming / web:** Crow inside the pipeline process: WebSocket ingest from the phone, static map page, WebSocket broadcast to browsers; plain HTML + vanilla JS + Leaflet, no frontend build step
- **Visualisation:** Rerun (3D replay), Matplotlib (plots)
- **Compute:** laptop; Google Colab for GPU training if needed
- **Containers:** each app has a Dockerfile, and `compose.yaml` runs pipeline / sim / replay and builds the Android APK
- **Quality:** Catch2 + pytest, type hints, CI on GitHub Actions (Python job + container builds)

---

## 11. Repository Structure

CMake builds the C++ (core + pipeline); a uv workspace holds the Python packages; Gradle builds the Android app. See `AGENTS.md`.

```
kestrel/
├── CMakeLists.txt       # C++ build: core + pipeline + tests
├── pyproject.toml       # uv workspace (Python)
├── packages/kestrel/    # C++ core (camera, frames, geolocate, track, io, eval) + Python bindings
├── apps/sim/            # simulator + Monte Carlo
├── apps/android/        # Kotlin app: detect, label, tap-to-select; streams to laptop
├── apps/pipeline/       # C++ application: live/recorded stream → geolocated tracks; Crow serves web map
├── apps/replay/         # Rerun 3D replay
├── docs/                # architecture, stream protocol
├── .github/workflows/   # CI
├── data/, outputs/      # (gitignored) recordings, results
├── pm/                  # (gitignored) tickets
└── .claude/skills/      # (gitignored) agent skills
```

---

## 12. Risks

| Risk | Mitigation |
|---|---|
| Phone attitude too noisy / biased | Measure it; estimate bias online in the filter |
| Camera–IMU timestamps not on the same clock | Capture app checks `SENSOR_INFO_TIMESTAMP_SOURCE == REALTIME`; estimate residual offset |
| WiFi bandwidth / jitter | Timestamps come from the phone, so jitter costs only latency; detections are tiny, and video is sent at reduced rate |
| Phone stabilisation / autofocus changes the intrinsics | App locks focus and zoom and disables OIS/EIS; reject devices that can't |
| Phone too slow / thermal throttling (inference + streaming) | Nano model, 320–640 px input, GPU delegate; lower the video send rate first; measure fps on device |
| Phone tracker loses a target, re-labels it (`car1` → `car3`) | World-frame re-association on the laptop; operator can re-tap |
| Repeated views of a static target from a static camera share the same attitude error, so filter covariance shrinks dishonestly | Don't treat the measurements as independent: model attitude bias as a state or bound the update; check with NEES |
| Detection boxes come from a downscaled inference image | Phone maps boxes back to full-resolution (calibration) pixel coordinates before sending |
| Video rolling shutter | Short exposure; model as noise first; correct later |
| Flat-ground assumption violated | Use a flat court; DEM as stretch |
| Bounding box ≠ ground contact point | Use bbox bottom-centre; model as anisotropic noise |
| Car bbox bottom-centre is the nearest bumper/wheels, not the car centre (up to ~2 m off, depending on viewing angle) | Offset along the viewing ray by half the expected car depth; inflate along-ray noise; measure the bias against ground truth |

---

## 13. Open Questions

- Which Android device (camera timestamp source, OIS can be disabled)?
- Internet at the court for map tiles (phone hotspot?) or pre-cached tiles?
- Laptop GPU availability? (now only for training; live inference is on the phone)
- Which court/field to use, and access times?
- Second person available for moving-target tests?
