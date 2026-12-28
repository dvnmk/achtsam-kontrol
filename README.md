# ACHTSAM KONTROL

Wireless controller for MixPre II

*Weniger Hardware. Mehr Kontrolle. ACHTSAM KONTROL.*

One Cardputer ADV, one ATOMS3 Lite and one USB cable. The receiver doubles as a tally light in your sound bag. No Teensy, inter-board wiring or soldering required.

> **MixPre II USB startup:** The receiver uses a [custom keyboard interface](#mixpre-ii-usb-keyboard-compatibility) and [automatic USB reconnection](#usb-startup-recovery). Wait for green before sending commands. A blinking orange → yellow → green sequence means the receiver recovered without a power cycle.

## Features
- Wireless control of MixPre II
- Custom Key Mapping
- ESP-NOW Transmission
- Keymapping Visualization
- Keyinput Audio Feedback
- Achtsam Ergonomisch Layout
- No need to press Modifier keys

## Hardware
![Kontrol](img/foo.png)

### Standalone ATOMS3 Lite receiver

![Standalone ATOMS3 Lite receiver](img/ATOMS3-standalone.png)

Cardputer ADV → ESP-NOW (channel 6) → ATOMS3 Lite → USB-A on MixPre II

1. Open `ATOMS3LITE_KONTROL/ATOMS3LITE_KONTROL.ino` in Arduino IDE. Use ESP32 core 3.3.12, M5AtomS3, USB-OTG (TinyUSB), CDC/MSC/DFU on boot disabled. Upload, then unplug and reconnect normally.
2. Set `atomMAC` in `src/main.cpp` to the receiver's Wi-Fi station MAC. Leave `useLegacyReceiver` false. Build and upload the Cardputer with PlatformIO (`m5stack-stamps3`).
3. With the recorder idle, press `v` on the Cardputer to test meter view. Test transport controls on a scratch project before field use.

**ATOMS3 Lite front button** (standalone receiver only):

| Action | Function |
|---|---|
| Single click | Toggle stealth mode. All RGB indicators stay dark until the next click or power cycle. |
| Hold for 3 seconds | Force one USB disconnect and reconnect without rebooting the receiver or toggling stealth mode. |

During reconnection, wait for the keyboard to become ready before sending commands. Click once to restore the indicators if stealth mode is on.

### Recording tally and camera control

Press `c` on the Cardputer to alternate between Record and Stop on the MixPre II. When paired with an iPhone, the Cardputer also sends a Bluetooth Volume Up keystroke on each press to toggle recording in Blackmagic Camera.

| Cardputer key | MixPre II command | iPhone | ATOMS3 Lite tally after USB transfer |
|---|---|---|---|
| `c` (start) or `l` | Record (Ctrl+R) | Volume Up for `c` only | Steady red |
| `c` (stop) or `k` | Stop (Ctrl+S) | Volume Up for `c` only | Dim green |

The LED flashes blue for 100 ms on wireless reception. The tally changes only after the USB keyboard transfer completes. Stealth mode hides it without clearing it. A reboot resets it to green when USB is ready.

This is a command indicator, **not confirmation that the MixPre or iPhone is recording**. The `l` and `k` keys do not update the Cardputer's `c` toggle. If you mix controls, miss a command or restart a device, check both devices before the next take.

### Wireless command handling

Commands older than 500 ms or received while the queue is full are dropped. The existing one-byte protocol is unencrypted and has no application-level acknowledgment. Set `senderMAC` in the receiver to filter by Cardputer station address; the default accepts any sender targeting this device. A MAC filter does not authenticate packets.

### MixPre II USB keyboard compatibility

**An 8-byte keyboard report is not the same as an 8-byte USB endpoint.** The report is the keystroke data. The endpoint descriptor tells the host the maximum packet size. In the second test, we sent 8-byte reports without a report ID, but the Arduino USB stack still advertised 64-byte endpoints. The MixPre II did not respond.

| ATOMS3 Lite test firmware | USB version advertised | Keyboard interrupt endpoints | macOS | MixPre II |
|---|---|---|---|---|
| [Arduino USBHIDKeyboard](ATOMS3LITE_USB_TEST/ATOMS3LITE_USB_TEST.ino) | 2.0 | IN + OUT, 64 bytes each | Typed `a` | No text |
| [Boot keyboard without report ID](ATOMS3LITE_BOOT_TEST/ATOMS3LITE_BOOT_TEST.ino) | 2.0 | IN + OUT, 64 bytes each | Typed `a` | No text |
| [Custom 8-byte endpoint](ATOMS3LITE_8BYTE_TEST/ATOMS3LITE_8BYTE_TEST.ino) | 1.1 | IN only, 8 bytes | Typed `a` | **Typed `a`** |

The [standalone receiver](ATOMS3LITE_KONTROL/ATOMS3LITE_KONTROL.ino) uses the third configuration. Wireless control from the Cardputer worked in an initial test but failed in a later MixPre II session. The table records the button tests, not a guarantee of repeatable startup with ESP-NOW enabled.

**Preserve these settings when updating the receiver or Arduino core:**

- USB 1.1 (`bcdUSB = 0x0110`), device class `0` (class defined by the interface).
- One HID boot keyboard interface (class `3`, subclass `1`, protocol `1`), with CDC, MSC and DFU disabled.
- One interrupt IN endpoint, `wMaxPacketSize = 8`, polling interval 1 ms. No interrupt OUT endpoint; keyboard LED reports use control endpoint 0.
- The 63-byte HID report descriptor from the project's working Teensy LC firmware (`TEENSY_LC.ino.hex`). Each input report contains one modifier byte, one reserved byte and six keycodes, with no report ID.

Several settings changed together. We know which combination worked, not which individual change was necessary. No text on the recorder does not establish whether USB enumeration failed or the recorder ignored the reports.

### USB startup recovery

The 8-byte endpoint alone did not guarantee a connection. During a failure on the MixPre II, `tud_mounted()` stayed false (red in the diagnostic sketch) even though Cardputer commands arrived (blue flashes). The same receiver worked on macOS. This identifies an unconfigured USB connection, not the precise cause.

The [diagnostic firmware](ATOMS3LITE_DIAGNOSTIC/ATOMS3LITE_DIAGNOSTIC.ino) reached green consistently in repeated plug-in tests after adding software reconnect. Both the local button and wireless `a` then produced text. The full receiver also worked with this retry routine, including on battery power alone.

- After 4 seconds without configuration, the receiver calls `tud_disconnect()`, waits 1.5 seconds, and calls `tud_connect()`. It retries up to three times. A configured connection resets the retry count.
- In the main receiver, white indicates startup, blinking orange means unconfigured, and yellow means disconnected for retry. Cyan indicates suspend; steady orange means HID is not ready. A blue flash confirms wireless reception, not execution on the recorder.
- Allow up to 25 seconds. If still blinking orange, check the data cable and recorder USB-A port. Commands sent during recovery are discarded, not replayed. Confirm the actual transport state on the recorder.

**How to reproduce the test:** Connect the ATOMS3 Lite directly to the MixPre II USB-A port with a data cable. Open an editable name field. With a test sketch, press the ATOMS3 Lite front button; with the standalone receiver, press `a` on the Cardputer instead. Check for `a`, then cancel without saving. Back on the home screen, press `v` on the Cardputer to test meter view. The receiver sends **F3**, not the letter `v`. The Cardputer's `VIEW` label alone does not confirm delivery.

### Legacy receivers

Set `useLegacyReceiver` true and rebuild the Cardputer for the original `legacyMAC` (C3 + Teensy LC).

CARDPUTER -> ATOMS3 LITE -> TEENSY LC -> MIXPRE
- M5Cardputer ADV 
- ATOMS3 Lite via ESP-NOW
- Teensy LC as USB Keyboard

![Achtsam-Kontrol](img/achtsam-kontrol.png)
- Smaller setup w/ ESP32-C3 on Teensy LC

![C3](img/ESP32-C3_SuperMini.png)


## Cardputer Key | Mixpre Function
| Key     | Function         | Key | Function      | Key  | Function  |
|---------|------------------|-----|---------------|------|-----------|
| `` ` `` | ESC              | `'` | ESC           | `BS` | BACKSPACE |
| `q`     | * SHORTCUT       | `\` | MENU          |      |           |
| `h`     | HOME             | `f` | FILE          |      |           |
| `z`     | FRONT PANEL LOCK | `x` | FILE TRANSFER | `v`  | VIEW      |


| Key | Function | Key | Function | Key   | Function |
|-----|----------|-----|----------|-------|----------|
| `j` | PLAY     | `k` | STOP     | `l`   | RECORD   |
|     |          | `m` | CUE MARK | `SPC` | PLAY     |

| Key | Key | Key | Key   | Function | Key | Function |
|-----|-----|-----|-------|----------|-----|----------|
| `w` | `e` | `r` | `,`   | LEFT     | `/` | RIGHT    |
| `a` | `s` | `d` | `;`   | UP       | `.` | DOWN     |
|     |     |     | `ENT` | OK       |     |          |

|Key|Function|Key|Function |Key|Function |
|---|--------|---|---------|---|---------|
|`1`|CH 1    |`7`|MUTE CH 1|`u`|SOLO CH 1|
|`2`|CH 2    |`8`|MUTE CH 2|`i`|SOLO CH 2|
|`3`|CH 3    |`9`|MUTE CH 3|`o`|SOLO CH 3|
|`4`|CH 4    |`0`|MUTE CH 4|`p`|SOLO CH 4|
|`5`|CH 5    |`-`|MUTE CH 5|`[`|SOLO CH 5|
|`6`|CH 6    |`=`|MUTE CH 6|`]`|SOLO CH 6|

| Key    | Function                                      |
|--------|-----------------------------------------------|
| BTN G0 | brightnessLevels[5] = {0, 30, 100, 200, 255}; |
| b      | Battery Status                                |
| c      | Mixpre, iPhone REC/STOP Toggle                |

## Demo Video
[![Watch Demo](https://img.youtube.com/vi/vre1-ek9nzU/maxresdefault.jpg)](https://www.youtube.com/watch?v=vre1-ek9nzU)

## MixPre II battery operation

**The standalone ATOMS3 Lite worked with the MixPre II running on batteries alone.** In this setup, the recorder detected the receiver through USB-A without external USB-C power at startup.

The earlier ESP32-C3 SuperMini + Teensy LC receiver needed external USB-C power on the recorder for initial detection. Once the recorder detected it, USB-C power could be disconnected.

This comparison applies to the hardware and firmware tested. Both the receiver hardware and USB startup behavior changed, so the result does not establish whether power draw or USB timing explains the difference.

## ToDo
- Slate input to Mixpre
- Macro Key
- Achtsam Sound
- Drone Mode
- ~~Screensaver -> Brightness Kontrol~~
- ~~Battery Status~~
- ~~Recording Status / Time~~
- ~~Blackmagic Cam Record Button~~
- Control Voltage support
- LoRa message control support
- Record Location via GPS
- Control Automation
- Text input mode
- BPM Clock CV output

```
           Cardputer
        ┌──────────────┐
        │ UI           │
        │ ESP-NOW TX   │───► ESP32 Receiver ── USB HID ──► MixPre
        │ BLE HID      │───► iPhone (Blackmagic Camera)
        └──────────────┘
```
		
## License

[MIT](LICENSE)
