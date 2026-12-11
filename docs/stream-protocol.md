# Stream protocol (phone → laptop)

The Android app opens one WebSocket to `ws://<laptop-ip>:8000/ingest`. The connection is one-way, from phone to laptop.

## Clock

Every `t` is in nanoseconds on Android's `elapsedRealtimeNanos` clock:

| Data | Android source | Notes |
|---|---|---|
| Frames, detections | `CaptureResult.SENSOR_TIMESTAMP` of the frame | Uses that clock only when `SENSOR_INFO_TIMESTAMP_SOURCE == REALTIME`. The app reports the value in `hello`, and the laptop refuses `UNKNOWN`. |
| IMU / rotation | `SensorEvent.timestamp` | |
| GPS | `Location.getElapsedRealtimeNanos()` | |

A detection carries the timestamp of the **frame it was computed on**, not the time inference finished. The laptop never re-stamps anything. The residual camera↔IMU offset is estimated during calibration.

## Messages

**Text messages** are one JSON object each, with a `type` field:

```json
{"type": "hello", "proto": 1, "device": "Pixel 7", "timestamp_source": "REALTIME",
 "width": 1920, "height": 1080, "fps": 30, "focus_locked": true, "ois": false, "eis": false,
 "model": "yolo11n-coco-320.tflite", "video_fps": 5}
{"type": "det",  "t": 0, "frame": 0, "infer_ms": 18.5, "objects": [
   {"label": "car1", "cls": "car", "conf": 0.87, "bbox": [812.0, 400.5, 1103.2, 610.0], "selected": true},
   {"label": "bike2", "cls": "bicycle", "conf": 0.64, "bbox": [100.0, 520.0, 180.0, 640.0], "selected": false}]}
{"type": "imu",  "t": 0, "acc": [0, 0, 9.81], "gyr": [0, 0, 0]}
{"type": "rot",  "t": 0, "q": [0, 0, 0, 1], "sensor": "ROTATION_VECTOR"}
{"type": "mag",  "t": 0, "m": [0, 0, 0]}
{"type": "gps",  "t": 0, "lat": 0, "lon": 0, "alt": 0, "acc_h": 3.0, "acc_v": 5.0}
```

- **`hello`** is always the first message of a session.
- **`det`:** one message per processed frame, listing every tracked object, selected or not.
  - `bbox` is `[x1, y1, x2, y2]` in pixels of the **full-resolution** `width × height` image, the same resolution as the intrinsic calibration. The phone maps boxes back from the downscaled inference input before sending.
  - `label` is stable for as long as the phone's tracker holds the object: class + per-class counter, never reused within a session.
  - `selected` is the operator's current choice for that object.
- **Units and frames:**
  - `acc` is in m/s², `gyr` in rad/s, `m` in µT.
  - `q` is (x, y, z, w) in the Android world frame (East-North-Up).
  - Sensor axes follow the Android device frame: x right, y up, z out of the screen, with the phone in natural portrait orientation.

**Binary messages** are frames, sent at `video_fps`, which is lower than the camera rate. They're for recording, replay and offline evaluation, and the live geolocation doesn't use them.

```
[u32 big-endian header_len][header: UTF-8 JSON][JPEG bytes]
header = {"t": <ns>, "frame": <seq no>, "exposure_ns": ..., "rolling_shutter_skew_ns": ...}
```

`frame` matches the `det.frame` of the same image.

## Recording format (`stream.bin`)

Each received message is appended as-is:

```
[u8 kind: 0=text, 1=binary][u32 big-endian length][payload]
```

Replay reads this file and yields exactly the messages the live source would.

## Limits

- **Detections and sensors** are a few hundred kB/s at most.
- **Video** at 1080p, 5 fps, JPEG is about 3–5 Mbit/s. If WiFi or the phone's thermals struggle, lower `video_fps` before anything else.

`proto` gets bumped when the format changes.
