# CLAUDE.md — MeshCore Tipping-Bucket Rain Gauge (EasySkyMesh PowerSaving v17.1)

Standing instructions for Claude in this project. Read this before making any change.

## Goal
Custom build of the IoTThinks **EasySkyMesh PowerSaving v17.1** MeshCore **BLE companion** firmware for the
**Seeed XIAO ESP32S3 + Wio-SX1262** kit (https://www.seeedstudio.com/Wio-SX1262-with-XIAO-ESP32S3-p-5982.html),
fresh-install (merged .bin), that counts tipping-bucket precipitation gauge tips from a reed switch and sends one
MeshCore direct message per tip to the node **`USGSMDDEDCcampbell001`**.

## Source / git rules
- Upstream source: `IoTThinks/MeshCore` branch `PowerSaving-v17` (the EasySkyMesh repo itself only holds binaries).
  Base commit: `db783fca` (PowerSaving 17.1.7).
- Our repo: `virtual-nobody/MeshCore` (GitHub fork of meshcore-dev/MeshCore), working branch **`ps17-tipgauge`**.
- Remotes: `origin` = virtual-nobody/MeshCore (push here), `iotthinks` = IoTThinks/MeshCore (fetch only, for upstream merges).
- **Commit every change and push every commit to `origin ps17-tipgauge`.** Never push to IoTThinks or meshcore-dev.
- Local clone: `C:\Users\eweikel\Documents\Projects\MeshCore-TipGauge`.

## Hardware / pins
- Reed switch between **D3 (GPIO4)** and **GND**. Internal pull-up (~45 kΩ, ESP32-S3) enabled; switch closes (LOW) on each tip.
- Pins already used by this variant (do not reuse): D0 GPS_EN, D1 battery sense (VBAT, ×2 divider), D2 GPS_RESET,
  D4/D5 I2C, D6/D7 GPS UART, D8–D10 LoRa SPI (GPIO7/8/9), GPIO38–42 LoRa control, GPIO21 user button, GPIO48 LED.
- Battery: XIAO has no onboard divider; a 1:2 divider from BAT+ to D1 is required for a real `b_mv`.
- Long cable runs: optional external 10 kΩ pull-up + 0.1 µF to GND at D3.

## Message schema (one message per tip, NOT cumulative)
```
ST1,v0_tip=0001,b_mv=3970
```
- `v0_tip=0001` for every valid tip; `v0_tip=-0007` when there is a tip-sensing error.
- `b_mv` = battery millivolts from `board.getBattMilliVolts()`; **`-7000`** when unavailable
  (no `PIN_VBAT_READ`, or reading outside 2500–4600 mV, i.e. no battery/divider).
- Destination: contact named exactly `USGSMDDEDCcampbell001` (must be a chat/companion-type node). Found by name in the
  contact list (it must have advertised once), or by the optional `TIP_DEST_PUBKEY` build flag (64 hex chars) which
  auto-adds the contact. **Decision (2026-12-02): do not hardcode the public key** — name lookup is sufficient;
  leave `TIP_DEST_PUBKEY` commented out.
- Status (2026-12-02): flashed and verified working end to end by the user (tips, debounce, -0007 stuck error, delivery).
- Delivery: one message in flight, up to `TIP_MAX_ATTEMPTS` sends waiting for the ACK; events queue (16) while the
  destination is unknown.

## Tip detection rules
- Debounce / ring rejection: after an accepted tip, further closures within **`TIP_LOCKOUT_MS` (250 ms)** are ignored;
  the switch must read open continuously for `TIP_RELEASE_MS` (20 ms) before it is considered released.
- Error (`-0007`): switch stuck closed longer than **`TIP_STUCK_MS` (5000 ms)** → one error message, then no counting
  until the switch reopens.
- Must keep working with PowerSaving auto light sleep: the pin is a GPIO wake source (wake level toggled with state).

## BLE
- Default BLE pairing PIN: **552222** (`-D BLE_PIN_CODE=552222`).

## Build / flash
- PlatformIO (VS Code extension installed). CLI: `C:\Users\eweikel\.platformio\penv\Scripts\pio.exe`
- Env: **`Xiao_S3_WIO_companion_radio_ble_tipgauge`** in `variants/xiao_s3_wio/platformio.ini`
- Build: `pio run -e Xiao_S3_WIO_companion_radio_ble_tipgauge`
- Fresh-install merged image: `pio run -t mergebin -e Xiao_S3_WIO_companion_radio_ble_tipgauge`
  → `.pio/build/Xiao_S3_WIO_companion_radio_ble_tipgauge/firmware-merged.bin`, flash at offset 0x0.
- Flashing a board already running PowerSaving firmware: its USB CDC port (VID 2886 PID 0059) can't be reset by the
  flasher ("Failed to set control signals"). Hold the XIAO **B**(BOOT) button while plugging in USB, release, and select the
  ROM bootloader port (VID 303A PID 1001). Erase + write merged bin at 0x0, then press **R** or replug.
- Network note: this PC's network does TLS inspection, so PlatformIO downloads fail with CERTIFICATE_VERIFY_FAILED.
  Build a CA bundle (certifi + Windows ROOT/CA store via `ssl.enum_certificates`) with the PlatformIO penv python and
  set `REQUESTS_CA_BUNDLE` / `SSL_CERT_FILE` to it for the `pio` command only. Do not change system-wide settings.
- All tip-gauge code is gated by `#ifdef TIP_GAUGE_PIN`; stock envs must still build unchanged.

## Code locations
- `examples/companion_radio/TipGauge.h/.cpp` — reed-switch state machine, debounce, stuck detection, event queue.
- `examples/companion_radio/MyMesh.h/.cpp` — `serviceTipReports()`, message formatting, send/retry, ACK hook in `processAck`.
