# node_hub OTA (T14)

`node_hub` connects directly to `app.coreiot.io:1883` with the dedicated
`node-hub` device access token. The OTA connection is separate from the local
Mosquitto connection used for garden telemetry and pump control.

## Publish a firmware version

1. Build the current `firmware/node_hub` version with PlatformIO.
2. For the update build, increment `FW_VERSION` in
   `firmware/node_hub/include/version.h` (the initial release is `1.0.0`; the
   first OTA demonstration should be `1.1.0`). The startup log and T07 page show
   the running version.
3. Upload `.pio/build/yolo_uno/firmware.bin` in CoreIOT under **OTA updates**.
   Use title `node_hub` and the version that matches `FW_VERSION` exactly.
4. Assign the firmware package to the `node-hub` device. The device reports its
   current title/version, receives the update through the ThingsBoard Arduino
   SDK, writes the inactive app partition, verifies the update and restarts.
5. Confirm the serial log shows the new version and CoreIOT reports `UPDATED`.
   Repeat the measurement at least three times for Chapter 4.
6. Tag the commit that built the firmware, for example:

   ```bash
   git tag node-hub-v1.1.0
   git push origin node-hub-v1.1.0
   ```

Do not commit `firmware.bin`, Wi-Fi credentials, or the device token. Keep
`boards/yolo_uno.json`'s `default_8MB.csv` partition layout: OTA requires two
application slots. The token must be supplied privately by the CoreIOT device
owner and placed only in ignored `firmware/node_hub/include/config.h`.
