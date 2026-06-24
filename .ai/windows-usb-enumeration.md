# Windows USB Audio Enumeration — Reference

How Windows enumerates UAC 1.0 audio devices, common failure patterns,
and how to read Wireshark USB captures to diagnose issues.

---

## Normal Enumeration Sequence (UAC 1.0 Audio Speaker)

```
1. GET DESCRIPTOR Device          ← host reads device descriptor (18 bytes)
2. GET DESCRIPTOR Configuration   ← host reads config header (9 bytes) to get wTotalLength
3. GET DESCRIPTOR Configuration   ← host reads full config (wTotalLength bytes)
4. SET_CONFIGURATION              ← host activates the configuration
5. SET_INTERFACE (alt 1)          ← host activates operational alt setting on AS interface
6. UAC control requests           ← host queries audio capabilities
   ├── GET_CUR SAMPLING FREQ (AS IF) ← mandatory; targets AS Interface (entityID=0)
   ├── SET_CUR SAMPLING FREQ (AS IF) ← mandatory; targets AS Interface (entityID=0)
   ├── GET_CUR MUTE (FU)            ← mandatory; targets Feature Unit (entityID=2)
   ├── GET_CUR VOLUME (FU)          ← mandatory; targets Feature Unit (entityID=2)
   ├── GET_MIN VOLUME (FU)          ← mandatory; targets Feature Unit (bRequest=2)
   ├── GET_MAX VOLUME (FU)          ← mandatory; targets Feature Unit (bRequest=3)
   └── GET_RES VOLUME (FU)          ← mandatory; targets Feature Unit (bRequest=4)
7. Isochronous OUT transfers begin ← audio streaming starts
```

**Key dispatch insight:** In UAC 1.0, SAMPLING FREQ is on the AudioStreaming
interface (recipient=INTERFACE, wIndex high byte=0), so TinyUSB dispatches it
to `*_req_itf_cb`. The EP callbacks (`*_req_ep_cb`) are not called. This is a
frequent source of confusion when migrating from UAC 2.0 examples.

---

## Code 10 ("Device Cannot Start") Patterns

Code 10 means the driver loaded but failed during `StartDevice`. The device
will re-enumerate repeatedly. In Wireshark, this appears as the same device
address going through GET DESCRIPTOR → SET CONFIGURATION → (silence) →
GET DESCRIPTOR again in a loop.

### Pattern A: IAD Signaling Mismatch (Fixed)

**Device descriptor** has `bDeviceClass=0x00` but **config descriptor**
contains an IAD. Windows sees the IAD, checks the device descriptor for
IAD support (`bDeviceClass=0xEF, bDeviceSubClass=0x02, bDeviceProtocol=0x01`),
finds `0x00/0x00/0x00`, and can't reconcile the two. Result: Windows loads
`usbccgp.sys` (USB Composite driver matching `USB\\COMPOSITE`) instead of
`usbaudio.sys` (matching `USB\\Class_01`).

**Wireshark signature:** Full enumeration succeeds (SET_CONFIGURATION gets ACK),
then device re-enumerates with ~180ms gaps. **No UAC control requests** are
visible between cycles — Windows never even tries to talk to the audio class.

**Fix:** Set device descriptor to `0xEF/0x02/0x01` (IAD signaling). This is
required even for single-function audio devices that use an IAD to group
AudioControl + AudioStreaming interfaces.

**Note:** Without IAD signaling, behavior is host-controller-dependent. On
USB 2.0 (EHCI), Windows may match `USB\\Class_01` anyway; on USB 3.0 (xHCI),
it more consistently matches `USB\\COMPOSITE`. This makes a device appear to
work on one port but fail on another.

### Pattern B: Mandatory Control Request STALL

Windows sends a mandatory UAC control request (typically GET_CUR SAMPLING FREQ
or GET_CUR MUTE) and the device STALLs (callback returns `false` or is missing).

**Wireshark signature:** After SET_CONFIGURATION, a CLASS request appears on EP0
with a STALL handshake, followed by bus reset and re-enumeration. The URB status
shows `USBD_STATUS_STALL_PID`.

**Fix:** Ensure all mandatory callbacks are defined with correct names and
`extern "C"` linkage.

### Pattern C: Device Descriptor Not Matching Config

The device descriptor advertises features not present in the config descriptor
(or vice versa). Example: `bNumConfigurations` says 1 but the config callback
returns NULL for index 0.

**Wireshark signature:** GET DESCRIPTOR Configuration request is followed by
a STALL or short packet.

**Fix:** Ensure descriptor arrays are correctly sized and `wTotalLength` matches.

### Pattern D: bcdUSB Mismatch

UAC 1.0 requires USB 1.1+ (`bcdUSB ≥ 0x0110`). If the device reports USB 1.0
(`0x0100`), Windows may refuse to load the audio driver.

**Fix:** Use `bcdUSB = 0x0110` for full-speed audio.

### Pattern E: CFG_TUD_AUDIO_FUNC_1_DESC_LEN Includes Config Descriptor

`CFG_TUD_AUDIO_FUNC_1_DESC_LEN` must equal `(total config bytes − 9)`, where 9 is
the config descriptor header. When set to the full config size (118), TinyUSB's
internal `p_desc_end` calculation overshoots the descriptor array by 10 bytes.
The SET INTERFACE handler parses garbage memory as descriptor bytes, causing
endpoint matching failures or STALLs during alt-setting activation.

**Wireshark signature:** Full enumeration succeeds (SET_CONFIGURATION gets ACK),
then device re-enumerates with ~180ms gaps. Looks identical to Pattern A in
Wireshark, but the root cause is different — descriptors are correct, callbacks
are correct, but `FUNC_1_DESC_LEN` is off by 9.

**How to distinguish from Pattern A:** Pattern A requires `bDeviceClass=0xEF`
to fix. Pattern E's fix is purely in the build flags. If `bDeviceClass=0x00`
already works with a different VID/PID (indicating the IAD signaling is accepted),
the issue is likely Pattern E.

**Fix:** Set `CFG_TUD_AUDIO_FUNC_1_DESC_LEN = total_config_bytes − 9` (109 for a
118-byte config). Update both `main/CMakeLists.txt` and `tusb_config.h`. See
`tinyusb-config-system.md` for the internal `p_desc_end` formula.

### Pattern F: C++ Name Mangling (Callbacks Not Linked)

The TinyUSB audio callbacks are declared as `extern "C"` weak symbols in
`audio_device.h`. When defined in a `.cpp` file **without** `extern "C"`, the
compiler mangles the function name per the C++ ABI. The linker sees two
different symbols: the C-linkage weak symbol in the library and the C++-mangled
symbol in the compiled object. The weak default stays in place.

When a mandatory control request arrives (e.g., `GET_CUR SAMPLING FREQUENCY`),
the default weak callback returns `false`, causing a STALL. Windows interprets
the STALL as a device error and issues a bus reset, triggering re-enumeration.

**Wireshark signature:** Full enumeration succeeds (the descriptors are correct),
UAC control requests appear after SET_CONFIGURATION, then the response shows
`USBD_STATUS_STALL_PID` (0xC0000004) on a single CLASS request. A bus reset
follows ~180ms later, and the device re-enumerates with the same address.

**How to distinguish from Patterns A and E:**
- Pattern A: Device descriptor has `bDeviceClass=0x00` with IAD → fix device class fields
- Pattern E: Enumerates fine but STALLs during SET_INTERFACE alt-setting → fix FUNC_1_DESC_LEN
- Pattern F: Enumerates fine, SET_CONFIG succeeds, then STALL on GET_CUR SAMPLING FREQ
  → fix `extern "C"` linkage on callbacks

**Fix:** Add `extern "C"` before every TinyUSB callback definition in
`usb_audio.cpp`. The affected callbacks are:
- `tud_audio_rx_done_isr`
- `tud_audio_set_req_entity_cb`
- `tud_audio_get_req_entity_cb`
- `tud_audio_set_req_itf_cb`
- `tud_audio_get_req_itf_cb`
- `tud_audio_set_req_ep_cb`
- `tud_audio_get_req_ep_cb`

### Pattern G: Volume MIN/MAX/RES STALL (Non-CUR Requests)

The `handle_fu_get()` callback uses a blanket guard like
`if (req->bRequest != AUDIO_CS_REQ_CUR) return false;` which rejects all
non-CUR requests. Windows `usbaudio.sys` queries GET_MIN (bRequest=2),
GET_MAX (bRequest=3), and GET_RES (bRequest=4) for Volume during
initialization. These STALL, causing the driver to abort.

**Wireshark signature:** Full enumeration succeeds. SET_CONFIGURATION and
SET_INTERFACE (alt 1) complete. GET_CUR MUTE and GET_CUR VOLUME succeed.
Then a UAC request with bRequest=2, 3, or 4 shows a STALL handshake
(`USBD_STATUS_STALL_PID`). Bus reset follows.

**Notes:**
- `[Malformed Packet]` on GET_CUR MUTE in Wireshark is a **false positive**.
  The Wireshark USBAUDIO dissector is UAC 2.0-oriented and mis-parses UAC 1.0
  1-byte MUTE responses. The actual fault is elsewhere (typically MIN/MAX/RES
  or SAMPLING FREQ dispatch).
- Do NOT be misled by the malformed packet — look for subsequent STALLs on
  bRequest=2, 3, or 4 for the Feature Unit entity.

**How to distinguish from Patterns A, E, F:**
- Pattern A: Device descriptor has `bDeviceClass=0x00` with IAD → fix device class
- Pattern E: SET_INTERFACE STALLs → fix FUNC_1_DESC_LEN (off by 9)
- Pattern F: STALL on GET_CUR SAMPLING FREQ → fix `extern "C"` linkage
- Pattern G: STALL on GET_MIN/GET_MAX/GET_RES for VOLUME after CUR succeeds
  → fix `handle_fu_get()` to handle bRequest 2, 3, 4

**Fix:** Remove the blanket `if (req->bRequest != AUDIO_CS_REQ_CUR) return false;`
from `handle_fu_get()`. Add per-control dispatching:
- MUTE: only handle bRequest=1 (GET_CUR)
- VOLUME: handle bRequest=1 (GET_CUR), bRequest=2 (GET_MIN), bRequest=3 (GET_MAX),
  bRequest=4 (GET_RES)

Volume values are 16-bit signed integers in 1/256 dB units per UAC 1.0 §5.2.2.3.2.

---

## Wireshark USB Capture Guide

### Setup
- Install USBPcap during Wireshark installation
- Select the USBPcap interface that matches your device's root hub
- Filter: `usb.device_address == X` where X is the device address

### Key Fields to Check in Capture

| Field | Location | What to Look For |
|---|---|---|
| Device address | `usb.device_address` | Changes on physical disconnect; stays same on bus reset |
| bDeviceClass | Device descriptor response bytes 4-6 | Should be `EF 02 01` for IAD |
| Config wTotalLength | Config descriptor response bytes 2-3 | Must match actual descriptor size |
| IAD presence | Config descriptor, type 0x0B | Should be at offset 9 (after 9-byte config) |
| IAD bFunctionProtocol | IAD byte 6 | 0x00 = UAC 1.0, 0x20 = UAC 2.0 |
| URB status | Each URB header | 0x00000000 = success, 0xC0000004 = STALL, 0xC0010000 = cancel |
| SETUP packet bRequest | URB setup packet byte 1 | 1=CUR, 2=MIN/RANGE, 3=MAX, 4=RES, 0x0B=SET_INTERFACE |
| SETUP packet wValue | URB setup packet bytes 2-3 | High byte = control selector (1=MUTE, 2=VOLUME, 1=SAMPLING_FREQ) |
| SETUP packet wIndex | URB setup packet bytes 4-5 | High byte = entity ID (0=interface-level, 2=Feature Unit); Low byte = interface |
| `[Malformed Packet]` tag | USBAUDIO dissector | Often false positive for UAC 1.0 (see Pattern G); check bRequest to find real STALL |
| Re-enumeration gap | Timestamp delta between SET_CONFIG response and next GET_DESCRIPTOR | ~180ms is typical Windows retry cycle |

### Re-enumeration vs Device Crash

| Symptom | Cause |
|---|---|
| Device address stays the same across cycles | Host-initiated bus reset (e.g., driver failure) |
| Device address changes (1.1.0 → 1.2.0 → 1.3.0) | Device disconnects and reconnects (e.g., firmware crash/reboot) |
| Address changes once then stabilizes | ROM bootloader → application handoff (normal) |

---

## ROM Bootloader vs Application

The ESP32-S3 ROM bootloader enumerates first through the USB OTG controller
with its own USB personality before jumping to the application. The exact
descriptors depend on chip revision and efuse settings (e.g., `DIS_USB_OTG_DOWNLOAD`).
Common personalities include CDC-ACM + Vendor (for serial/JTAG download) or
simpler CDC-only. This is distinct from the built-in USB Serial/JTAG controller
(GPIO 43/44), which is a separate USB peripheral not connected to the OTG USB port
on most boards.

When the application starts via `tinyusb_driver_install()`, the DWC2 controller
is re-initialized and the device re-enumerates with the application's descriptors.

In Wireshark, this appears as:
1. Device N.1.0 with ROM bootloader descriptors (e.g., CDC+Vendor, ~98 bytes)
2. ~500-900ms gap (bootloader → app handoff)
3. Device N.2.0 with application descriptors (e.g., Audio, 118 bytes)

If the application keeps crashing, the ROM bootloader may re-appear between
crashes, creating a confusing mix of descriptors. The key diagnostic is the
device address: if it keeps incrementing (1.1.0 → 1.2.0 → 1.3.0...), the
chip is resetting repeatedly.

**Distinguishing bootloader enumeration from application crash:**
- Single address change (1.1.0 → 1.2.0) → ROM bootloader → app handoff (normal)
- Repeated cycling with address increments → app crashes → reboot → repeat
- Same address cycling (~180ms gaps, no address change) → host bus reset
  (driver failure, e.g., STALL on mandatory request)

---

## usbaudio.sys Driver Matching

Windows matches the audio driver using **interface class**, not device class:

1. Walk configuration descriptor
2. Find interface descriptors with `bInterfaceClass = 0x01` (Audio)
3. If IAD is present AND device descriptor signals IAD (`0xEF/0x02/0x01`),
   use IAD to group interfaces into an audio function
4. Load `usbaudio.sys` for the audio function
5. StartDevice: send UAC control requests to configure the audio path
6. If all requests succeed, device is ready; if any STALL, Code 10

The device descriptor's `bDeviceClass=0x00` means "class is defined at the
interface level." When an IAD is present but the device descriptor doesn't
signal IAD, Windows may:
- Ignore the IAD and treat interfaces independently (may or may not work)
- Fail to group AudioControl + AudioStreaming into one function (likely fails)
- Reject the configuration entirely (Code 10)

**Callback signatures differ between TinyUSB versions:** The esp-tinyusb v2.2.0
`espressif__tinyusb` managed component uses callback signatures that differ from
older TinyUSB forks and Arduino-style examples:

| Callback | Old (pre-esp-tinyusb v2.x) | Current (v2.2.0+ / ESP-IDF v6.0+) |
|---|---|---|
| Data RX | `void tud_audio_rx_done_pre_read_cb(rhport, n, func_id, ep, alt)` | `bool tud_audio_rx_done_isr(rhport, n, func_id, ep, alt)` |
| Set Entity | `(rhport, req, uint8_t func_id)` | `(rhport, req, uint8_t *pBuff)` |
| Get Entity | `(rhport, req, uint8_t func_id)` | `(rhport, req)` |
| Set IF | `(rhport, req, uint8_t func_id)` | `(rhport, req, uint8_t *pBuff)` |
| Get IF | `(rhport, req, uint8_t func_id)` | `(rhport, req)` |
| Set EP | `(rhport, req, func_id, ep_addr)` | `(rhport, req, uint8_t *pBuff)` |
| Get EP | `(rhport, req, func_id, ep_addr)` | `(rhport, req)` |

If you upgrade esp-tinyusb (e.g., from v2.1.x to v2.2.0 or later), verify the
callback signatures in
`managed_components/espressif__tinyusb/src/class/audio/audio_device.h`.
Always check `main/idf_component.yml` for the currently pinned version.
