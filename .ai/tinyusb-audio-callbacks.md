# TinyUSB Audio Callbacks — Reference

How TinyUSB audio callbacks work in esp-tinyusb v2.2.0, what names are expected,
how they get linked, and what happens when they're wrong.

---

## Callback Registration Mechanism

TinyUSB uses **C-linkage weak symbols** for all callbacks. The library declares
each callback as `extern "C"` with `__attribute__((weak))`. At link time:

- If the application defines a function with the **exact same C-linkage name**,
  the linker replaces the weak default.
- If the application defines the function in a `.cpp` file **without** `extern "C"`,
  the C++ mangled name doesn't match the C symbol → weak default is used → **silent failure**.
- If the application defines the function with a **different name**, even by one
  character, it becomes an orphan — the weak default stays in place → **silent failure**.

**There is no runtime registration API.** Callbacks are connected purely by
symbol name matching at link time.

---

## Known Callback Names (esp-tinyusb v2.2.0 / ESP-IDF v6.0+)

These are the callback names used by the esp-tinyusb v2.2.0 audio driver.
Names vary between the upstream TinyUSB and the ESP-IDF managed component.

### Control Callbacks (affect enumeration — STALL on mismatch causes Code 10)

**UAC 1.0 vs UAC 2.0 dispatch:** This TinyUSB stack is UAC 2.0-oriented, but
our descriptors advertise UAC 1.0 (`bInterfaceProtocol=0x00`). The dispatch
in `audiod_control_request()` checks the `bmRequestType.recipient` field:

| Recipient | wIndex high byte | Callback called | UAC 1.0 request examples |
|---|---|---|---|
| INTERFACE (entityID=0) | `0x00` | `*_req_itf_cb` | SAMPLING FREQ on AS interface |
| INTERFACE (entityID≠0) | entity ID | `*_req_entity_cb` | MUTE, VOLUME on Feature Unit |
| ENDPOINT | endpoint addr | `*_req_ep_cb` | (rare in UAC 1.0; fallback) |

**In UAC 1.0, SAMPLING FREQUENCY is an interface-level control on the
AudioStreaming interface** — it dispatches to `*_req_itf_cb` with entityID=0.
The EP callbacks are never called for SAMPLING FREQ in UAC 1.0.

| Callback | Signature | Purpose | Mandatory? |
|---|---|---|---|
| `tud_audio_set_req_entity_cb` | `bool(uint8_t rhport, tusb_control_request_t const*, uint8_t* pBuff)` | SET_CUR/SET_MIN/SET_MAX on Feature Unit (Mute, Volume) | **Yes for Windows** |
| `tud_audio_get_req_entity_cb` | `bool(uint8_t rhport, tusb_control_request_t const*)` | GET_CUR/GET_MIN/GET_MAX on Feature Unit | **Yes for Windows** |
| `tud_audio_set_req_itf_cb` | `bool(uint8_t rhport, tusb_control_request_t const*, uint8_t* pBuff)` | Interface-level controls (SAMPLING FREQ in UAC 1.0) | **MANDATORY for UAC 1.0** |
| `tud_audio_get_req_itf_cb` | `bool(uint8_t rhport, tusb_control_request_t const*)` | Interface-level controls (SAMPLING FREQ in UAC 1.0) | **MANDATORY for UAC 1.0** |
| `tud_audio_set_req_ep_cb` | `bool(uint8_t rhport, tusb_control_request_t const*, uint8_t* pBuff)` | SAMPLING FREQ (fallback if host targets EP) | Optional (fallback) |
| `tud_audio_get_req_ep_cb` | `bool(uint8_t rhport, tusb_control_request_t const*)` | SAMPLING FREQ (fallback if host targets EP) | Optional (fallback) |

**Return value semantics:**
- `true` → callback handled the request (even if no data was sent)
- `false` → callback didn't handle it → TinyUSB checks internal handlers → if none, **STALL**

A STALL on a mandatory request (SAMPLING FREQ) causes Windows to fail the
device with Code 10 and bus-reset it.

**`pBuff` parameter (SET callbacks only):** The `uint8_t *pBuff` parameter
in `tud_audio_set_req_ep_cb`, `tud_audio_set_req_itf_cb`, and
`tud_audio_set_req_entity_cb` points to TinyUSB's internal control transfer
buffer containing the data sent by the host. For UAC 1.0 SET_CUR requests:
- The data is already received when the callback fires
- You can read `pBuff[0..len-1]` to inspect what the host sent
- You do NOT need to call `tud_control_xfer()` to ACK — returning `true`
  tells TinyUSB the request was handled and it sends the status phase
- If you need to handle different request sizes, the request length is in
  `p_request->wLength`

### Data Callback (affects streaming, NOT enumeration)

| Callback | Signature | Purpose |
|---|---|---|
| `tud_audio_rx_done_isr` | `bool(uint8_t rhport, uint16_t n_bytes_received, uint8_t func_id, uint8_t ep_out, uint8_t cur_alt_setting)` | Notified when audio OUT data arrives; app reads via `tud_audio_read()` |

**Callback name (esp-tinyusb v2.2.0+):** The `espressif__tinyusb` managed component
(at v2.2.0+) uses the name `tud_audio_rx_done_isr`. Older esp-tinyusb versions
and some upstream TinyUSB forks used `tud_audio_rx_done_pre_read_cb`. The
`_isr` suffix is a naming convention only — see below.

**ISR vs Task context in ESP-IDF:** In upstream TinyUSB, `tud_audio_rx_done_isr`
runs in the DCD ISR handler. In ESP-IDF, the TinyUSB stack is processed by a
FreeRTOS task (via `tusb_run_task()`), which calls `tud_int_handler()` from task
context. This means:
- Blocking operations (`xSemaphoreTake` with `portMAX_DELAY`) ARE safe
- `ESP_LOG*` calls ARE safe
- Stack allocation (~192 bytes) IS safe
- The `_isr` suffix is a naming convention only — ESP-IDF never runs this
  callback from a hardware ISR

If you port this project to a different platform where TinyUSB runs in true
ISR context, replace all blocking calls with `FromISR` variants.

**Return value:**
- `true` → data was consumed (driver may release FIFO buffer)
- `false` → data was NOT consumed (driver keeps the buffer intact)

**How to verify the callback name at build time:** Find the weak symbol
declared in the managed component:
```
managed_components/espressif__tinyusb/src/class/audio/audio_device.h
```
Search the header for `tud_audio_rx_done` to see the exact name.

---

## Critical Constants Used in Callbacks

These TinyUSB constants are expected to be defined in the ESP-IDF TinyUSB
audio headers. If they're undefined, the callback code won't compile.

| Constant | Expected Value | Used In |
|---|---|---|
| `AUDIO_CS_REQ_CUR` | `0x01` | Checking if request is GET_CUR/SET_CUR |
| `AUDIO_CS_CTRL_SAM_FREQ` | `0x01` | Control selector for sampling frequency |
| `AUDIO_FU_CTRL_MUTE` | `0x01` | Control selector for mute |
| `AUDIO_FU_CTRL_VOLUME` | `0x02` | Control selector for volume |
| `tud_control_xfer()` | (function) | Sends control transfer response to host |

---

## Mandatory UAC 1.0 Control Requests (Windows usbaudio.sys)

After SET_CONFIGURATION, Windows sends these requests. If any STALL, the
device gets Code 10.

### Sampling Frequency (AS Interface)

In UAC 1.0, Sampling Frequency is on the AudioStreaming INTERFACE, not the
endpoint. TinyUSB dispatches it to `*_req_itf_cb` (entityID=0 in wIndex high byte).

| Request | bRequest | Target | Our Handler | Data Size |
|---|---|---|---|---|
| SET_INTERFACE (alt 1) | N/A | Interface 1 | Handled by TinyUSB internally | 0 bytes |
| GET_CUR SAMPLING FREQ | 0x01 | AS Interface 1 | `tud_audio_get_req_itf_cb` | 3 bytes (LE24) |
| SET_CUR SAMPLING FREQ | 0x01 | AS Interface 1 | `tud_audio_set_req_itf_cb` | 3 bytes (LE24) |

### Feature Unit Controls (FU ID 2)

| Request | bRequest | Target | Our Handler | Data Size |
|---|---|---|---|---|
| GET_CUR MUTE | 0x01 | FU ID 2 | `tud_audio_get_req_entity_cb` | 1 byte |
| GET_CUR VOLUME | 0x01 | FU ID 2 | `tud_audio_get_req_entity_cb` | 2 bytes (LE16) |
| GET_MIN VOLUME | 0x02 | FU ID 2 | `tud_audio_get_req_entity_cb` | 2 bytes (LE16) |
| GET_MAX VOLUME | 0x03 | FU ID 2 | `tud_audio_get_req_entity_cb` | 2 bytes (LE16) |
| GET_RES VOLUME | 0x04 | FU ID 2 | `tud_audio_get_req_entity_cb` | 2 bytes (LE16) |

**IMPORTANT:** Windows `usbaudio.sys` queries GET_MIN/GET_MAX/GET_RES for Volume
(bRequest=2, 3, 4). If these STALL, the device gets Code 10 even though GET_CUR
MUTE and GET_CUR VOLUME succeed. Volume values are 16-bit signed integers in
1/256 dB units (0 = 0 dB, -25600 = -100 dB, 256 = 1 dB resolution).

The Feature Unit ID (2) must match the `bUnitID` in the Feature Unit descriptor.
Our descriptor chain: IT(1) → FU(2) → OT(3).

---

## Common Failure Modes

| Symptom | Likely Cause |
|---|---|
| Code 10, device re-enumerates | Control callback STALLs mandatory request (SAMPLING FREQ, MUTE, or VOLUME CUR/MIN/MAX/RES) |
| Code 10 despite GET_CUR MUTE + VOLUME succeeding | Volume GET_MIN/GET_MAX/GET_RES (bRequest=2,3,4) STALL — see `handle_fu_get()` non-CUR guard |
| Code 10 despite all entity callbacks correct | SAMPLING FREQ in wrong callback — UAC 1.0 dispatches to `*_req_itf_cb`, not `*_req_ep_cb` |
| `[Malformed Packet]` on GET_CUR MUTE in Wireshark | Likely false positive — Wireshark USBAUDIO dissector is UAC 2.0-oriented; actual fault is elsewhere |
| Device enumerates but no audio data | `tud_audio_rx_done_*` callback name mismatch → weak default used |
| Callback not called despite correct name | Missing `extern "C"` → C++ name mangling |
| `tud_control_xfer` returns false | Request doesn't match what the callback expects (check wValue, wIndex, bRequest) |

### Redefinition error at compile time

| Symptom | Likely Cause |
|---|---|
| `error: redefinition of 'bool tud_audio_*_cb(...)'` | Duplicate callback definition in the same file — usually from accidental copy-paste during refactoring |
| `error: redefinition of 'bool tud_audio_get_req_itf_cb'` | Two copies of the same callback exist (e.g., one original, one from a second refactoring pass) |
| `error: 'tud_audio_*_cb' was not declared in this scope` | Callback declared with one signature but defined with a different one (e.g., adding/removing `uint8_t* pBuff` where it doesn't belong) |

**Fix:** Remove the duplicate definition, keeping only the correct one. Before adding a new callback definition, grep the file for any existing definition of the same name. The GET callbacks (`_get_req_*_cb`) have **2 parameters** only — never add a `pBuff` parameter to them.

**Prevention:** When refactoring callbacks, always remove the old definition before adding the new one. Use `grep` to verify no duplicate exists.

---

## Extern "C" Linkage Patterns

TinyUSB callbacks must have C linkage (no C++ name mangling). There are two approaches:

### Pattern A: `extern "C"` block (wrapping multiple functions)

```cpp
extern "C" {

bool tud_audio_rx_done_isr(...) {
    // ...
}

bool tud_audio_set_req_entity_cb(...) {
    // ...
}

} // extern "C"
```

**Risk:** If you miss the closing brace, or add new functions after it, those functions silently get C++ linkage.

### Pattern B: `extern "C"` prefix on each definition (used by this project)

```cpp
extern "C" bool tud_audio_set_req_entity_cb(uint8_t rhport, tusb_control_request_t const * p_request, uint8_t *pBuff)
{
    // ...
}

extern "C" bool tud_audio_get_req_entity_cb(uint8_t rhport, tusb_control_request_t const * p_request)
{
    // ...
}
```

**Advantage:** Each callback is explicitly marked — no ambiguity about which functions have C linkage. New callbacks can't accidentally fall outside the block.

**Note:** If using Pattern A with a `.cpp` file, all callback definitions MUST be physically inside the `extern "C" { }` block. A function defined after the closing `}` has C++ linkage even if declarations inside the block say `extern "C"`. The project uses Pattern B for all control callbacks.

---

## WARNING: non-CUR STALL Causes Code 10

**OUTDATED CLAIM (do not repeat):** Earlier versions of this doc claimed that
GET_MIN/GET_MAX/GET_RES STALLs are "benign for usbaudio.sys." This is FALSE.
Windows `usbaudio.sys` DOES query GET_MIN (bRequest=2), GET_MAX (bRequest=3),
and GET_RES (bRequest=4) for Volume control, and a STALL on any of these causes
Code 10 (`CM_PROB_FAILED_START`).

**All four UAC 1.0 Volume GET requests are mandatory:**

| Request | bRequest | Response | Value (this project) |
|---------|----------|----------|---------------------|
| GET_CUR | 0x01 | Current volume (int16 LE) | 0 dB (0x0000) |
| GET_MIN | 0x02 | Minimum volume (int16 LE) | -100 dB (-25600 = 0x9C00) |
| GET_MAX | 0x03 | Maximum volume (int16 LE) | 0 dB (0x0000) |
| GET_RES | 0x04 | Resolution step (uint16 LE) | 1 dB (256 = 0x0100) |

Volume values are in **1/256 dB units** (UAC 1.0 §5.2.2.3.2). Do NOT use a
blanket guard like `if (req->bRequest != AUDIO_CS_REQ_CUR) return false;` —
it kills MIN/MAX/RES requests silently.

**Use per-control-request dispatching instead:**
```cpp
switch (cs) {
case AUDIO_FU_CTRL_MUTE:
    if (req->bRequest != AUDIO_CS_REQ_CUR) return false; // MUTE only supports CUR
    // ... handle GET_CUR
case AUDIO_FU_CTRL_VOLUME:
    if (req->bRequest == AUDIO_CS_REQ_CUR) { /* GET_CUR */ }
    else if (req->bRequest == 2) { /* GET_MIN */ }
    else if (req->bRequest == 3) { /* GET_MAX */ }
    else if (req->bRequest == 4) { /* GET_RES */ }
    else return false;
}
```

SET handlers should similarly accept bRequest=2 (SET_MIN), 3 (SET_MAX), 4 (SET_RES)
for Volume. Return `true` to acknowledge (data is already received by TinyUSB).

---

## Feature Unit wizardIndex (entity ID) extraction

**Feature Unit wizardIndex (entity ID) extraction:** The entity ID for Feature Unit
control requests is in `(p_request->wIndex >> 8) & 0xFF`. In the old callback API,
this was also passed as a separate `func_id` parameter. In the new API, only `wIndex`
is available. Always extract entity ID from `wIndex`:
