# android

Kotlin app for Phone A. It detects and labels objects live, lets the operator tap the ones to track, and streams detections, IMU, rotation vector, magnetometer, GPS and reduced-rate video to the laptop, following the [stream protocol](../../docs/stream-protocol.md).

## Requirements

**Camera**
- Camera2, because CameraX hides the controls we need.
- Fixed resolution and fps, focus locked at infinity, zoom fixed.
- `LENS_OPTICAL_STABILIZATION_MODE_OFF` and `CONTROL_VIDEO_STABILIZATION_MODE_OFF`.
- Refuses to stream if `SENSOR_INFO_TIMESTAMP_SOURCE` is not `REALTIME`.

**Detection**
- Pretrained COCO YOLO as `.tflite`, run through LiteRT with the GPU delegate. Keep only car, bicycle and person.
- Export: `uvx --from ultralytics yolo export model=yolo11n.pt format=tflite imgsz=320`.
- Boxes are mapped back to full-resolution pixels before sending.

**2D tracking**
- ByteTrack-style IoU tracker.
- Labels are class + per-class counter (`car1`, `bike2`) and are never reused within a session.

**UI**
- Camera preview with boxes and labels. Tapping a box toggles selection, and selected boxes are highlighted.
- Settings: laptop address and video send rate.
- Status line: detection fps, inference time, GPS accuracy, connection state.

**Sensors**
- `SENSOR_DELAY_FASTEST`; GPS at 1 Hz or faster.

## Not here yet

- **Current state:** a hello-world single-module Gradle project, with no Gradle wrapper. The container uses the `gradle` image. Opening it in Android Studio works; run `gradle wrapper` if you want `./gradlew`. It isn't part of the uv workspace.
- **Model file (`*.tflite`):** gitignored; produced by the export command above. Decide how CI gets it once there's an Android build job.
