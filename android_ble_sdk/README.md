# Android BLE SDK — temporary

This temporary Android library sends application control to the existing
Robot Chest BLE GATT service. It is not a motor, PWM or hoverboard protocol.
Physical motor outputs remain disabled.

## API

```java
RobotBleSdk sdk = new RobotBleSdk(context, token, listener);
sdk.connect();
sdk.claim();
sdk.arm();
sdk.forward(0.20);
sdk.backward(0.20);
sdk.left(0.10);
sdk.right(0.10);
sdk.stop();
sdk.disconnect();
```

Methods return through `Listener.onState(JSONObject)`.
For held controls, call a direction repeatedly (about every 100 ms), call
`stop()` on release, and call `claim()` plus `arm()` again after a stop, reset,
fault, disconnect or timeout.

The app requires the Android runtime permissions `BLUETOOTH_SCAN` and
`BLUETOOTH_CONNECT`. The host app must already pair/connect and have the
service running. The SDK:

- scans only for `6f3a0001-7d91-4a6d-9a26-6ee820365cad`
- writes newline-framed JSON to `6f3a0002-...`
- reads `6f3a0003-...`
- uses `forward`, `reverse`, `left`, and `right`
- maps `backward(...)` to `reverse`
- permits simulation speeds only from `0.0` to `0.35`
- limits BLE requests to 512 bytes
- rejects concurrent operations
- disconnects on pending-operation interruption

No automatic claim or arm is performed. No stale command survives disconnect.

Open this directory as a Gradle project in Android Studio and build the `sdk`
release variant. No wrapper is included in this temporary SDK; Android Studio
can supply/configure its Gradle runtime.

