# Test Updates — Missing Descriptor Validations

This file catalogs all gaps in `test/test_usb_descriptors.c` coverage,
organized by USB descriptor type. Each entry describes **what** is missing,
**why** it matters (what real-world bug it catches), and **how** to add it.

Status tags:
- ✅ **Done** — already implemented in the test file
- 🔴 **TODO** — not yet implemented

---

## USB Audio Descriptor Tests

### 1. Device Descriptor (`val_device`)

| ID | What | Why It Matters | Status |
|----|------|---------------|--------|
| A-DEV-01 | `bcdDevice` field validation | Ensures release number is sensible (≥ 0x0100). Catches copy-paste errors when changing descriptor versions. | ✅ Done |
| A-DEV-02 | String index validity (`iManufacturer`, `iProduct`, `iSerialNumber` > 0) | Prevents dangling string references. If an index is 0 but we declared strings, the host sees "no string" for fields we intended to populate. | ✅ Done |
| A-DEV-03 | `bcdUSB` minimum (≥ 0x0110 for UAC 1.0) | UAC 1.0 requires USB 1.1+. A value of 0x0100 (USB 1.0) would be invalid. Previously only WARNed for 2.00. | ✅ Done |

### 2. Configuration Header (`val_config_hdr`)

| ID | What | Why It Matters | Status |
|----|------|---------------|--------|
| A-CFG-01 | `bConfigurationValue` ≥ 1 | Must be non-zero per USB spec. Value 0 means "not configured." | ✅ Done |
| A-CFG-02 | `bmAttributes` reserved bit 7 must be set | USB 1.1 requires bit 7 = 1. If cleared, some hosts reject the descriptor. Our descriptor has 0x80 (bit 7 set), but this was never validated. | ✅ Done |
| A-CFG-03 | `bNumInterfaces` ≥ 1 | Sanity check. Value 0 means an empty configuration. | ✅ Done |

### 3. IAD (`val_iad`)

| ID | What | Why It Matters | Status |
|----|------|---------------|--------|
| A-IAD-01 | `bFunctionClass` = Audio (0x01) for audio mode | Catches if the wrong descriptor set is served (e.g., CDC IAD in audio mode). Previously only DISPLAYED, not CHECKED. | ✅ Done |
| A-IAD-02 | `bFunctionSubClass` = 0x00 for audio | UAC 1.0 uses subclass 0x00 in the IAD (the real subclass is in the interface descriptors). | ✅ Done |
| A-IAD-03 | `bFirstInterface` + `bInterfaceCount` match actual interfaces in the config | Walk interfaces, verify the count and starting number match. Prevents mismatched IAD claims. | ✅ Done |

### 4. Audio Control Interface (`val_iface` + AC validators)

| ID | What | Why It Matters | Status |
|----|------|---------------|--------|
| A-AC-01 | `bInterfaceSubClass` = 1 (Control) or 2 (Streaming) for audio class | Previously only displayed, not CHECKed. A wrong subclass value could cause the wrong CS descriptor parser to fire. | ✅ Done |
| A-AC-02 | Duplicate interface/alt detection | Tracks interface+alt pairs; ensures no two descriptors claim the same (bInterfaceNumber, bAlternateSetting). | ✅ Done |
| A-AC-03 | Input Terminal: `wTerminalType` = USB Streaming (0x0101) | Only displayed, never CHECKed. Wrong type would silently break topology. | ✅ Done |
| A-AC-04 | Output Terminal: `wTerminalType` = Generic Speaker (0x0301) | Only displayed, never CHECKed. | ✅ Done |
| A-AC-05 | Feature Unit: `bSourceID` references known terminal/unit | Validates the chain IT→FU→OT. Currently only checked at Output Terminal, not Feature Unit. | ✅ Done |
| A-AC-06 | Feature Unit: `bmaControls` has Mute+Volume bits (0x03) for master + each channel | Verifies that all bmaControls entries have Mute (bit 0) and Volume (bit 1) set. Windows requires these for usbaudio.sys compatibility. | ✅ Done |
| A-AC-07 | Feature Unit: `bLength` formula = `7 + (channels+1) × bControlSize` | For 2-ch with bControlSize=1: 7+3=10. Catches off-by-one errors in the descriptor byte count. | ✅ Done |
| A-AC-08 | Output Terminal: `bSourceID` matches Feature Unit ID | Chain integrity: IT(1)→FU(2)→OT(3), so OT's bSourceID should be 2. Partially covered but could be made explicit. | ✅ Done |

### 5. Audio Streaming Interface (`val_format`, `val_as_gen`)

| ID | What | Why It Matters | Status |
|----|------|---------------|--------|
| A-AS-01 | Format descriptor `bLength` formula = `8 + 3 × bSamFreqType` | For bSamFreqType=1: 8+3=11. Catches truncated or overlong format descriptors. | ✅ Done |
| A-AS-02 | `bSamFreqType` ≥ 1 | Must have at least one sample rate. Value 0 means "continuous" which UAC 1.0 Type I doesn't support. | ✅ Done |
| A-AS-03 | Alt 1 of AS has `bNumEndpoints` ≥ 1 | Operational alt setting must have an endpoint. Zero endpoints on alt 1 = no data path. | ✅ Done |
| A-AS-04 | CS AS General: `bDelay` ≥ 1 frame | The spec recommends ≥ 1 frame delay for proper buffering. | ✅ Done |

### 6. Audio Endpoint (`val_ep`, `val_cs_ep`)

| ID | What | Why It Matters | Status |
|----|------|---------------|--------|
| A-EP-01 | `wMaxPacketSize` formula: `sample_rate × channels × bytes_per_sample / 1000` | For 48kHz stereo 16-bit: 48000×2×2/1000 = 192. Currently only checks against `CFG_TUD_AUDIO_EP_SZ_OUT`. Adding the formula check catches config mismatches where the flag was changed but the descriptor wasn't updated. | ✅ Done |
| A-EP-02 | `bRefresh` = 0 and `bSynchAddress` = 0 for adaptive OUT | Adaptive endpoints don't use synchronization feedback, so these must be 0. Non-zero values would confuse the host. | ✅ Done |
| A-EP-03 | CS Endpoint: `bmAttributes` bit 0 set (sampling frequency control) | Requires that the endpoint supports GET_CUR/SET_CUR SAMPLING FREQ. Windows won't enumerate without this. | ✅ Done (already checked) |

### 7. Cross-Descriptor (Audio-specific)

| ID | What | Why It Matters | Status |
|----|------|---------------|--------|
| A-X-01 | Endpoint address uniqueness (no two EPs share the same number+direction) | Both audio and provisioning modes share the DWC2 endpoint pool. EP1 OUT (0x01) in audio mode must not collide with EP1 IN (0x81). Different directions allow same EP number, but we should validate. | ✅ Done |
| A-X-02 | Interface count from IAD matches actual unique interface numbers | IAD says bInterfaceCount=2. Walk should find exactly 2 unique interface numbers (0 for AC, 1 for AS with 2 alts). | ✅ Done |
| A-X-03 | Terminal chain integrity (IT→FU→OT) | Currently checks source IDs reference known terminals. Could add explicit check for IT(1)→FU(source=1, id=2)→OT(source=2, id=3). | ✅ Done |

### 8. Compile-Time (`_Static_assert` in `usb_descriptors.c`)

| ID | What | Why It Matters | Status |
|----|------|---------------|--------|
| A-CT-01 | `_Static_assert(CFG_TUD_AUDIO_EP_SZ_OUT == 48000 * 2 * 2 / 1000)` | Catches mismatch between the `-D` flag and the sample rate formula at compile time. If someone changes the sample rate or channel count without updating the EP size, the build fails immediately instead of producing a broken descriptor. | ✅ Done |
| A-CT-02 | `_Static_assert(sizeof(desc_configuration_audio) == CONFIG_AUDIO_TOTAL_LEN)` | Already present — validates the array size matches the computed total. | ✅ Done |

### 9. String Descriptors (`test_strings`)

| ID | What | Why It Matters | Status |
|----|------|---------------|--------|
| A-STR-01 | Language ID string (index 0) has correct format | The first string must encode the supported language(s). Currently only tested indirectly. | ✅ Done |
| A-STR-02 | All string indices referenced by descriptors exist | Walk device + config descriptors, collect all non-zero string indices, verify each references a valid entry in the string array. | ✅ Done |
| A-STR-03 | String count matches `string_descriptor_count=5` | `string_desc_arr_audio` has 5 entries, `tinyusb_driver_install` passes count=5. If they drift apart, strings break silently. | ✅ Done |

---

## CDC Descriptor Tests

### 10. CDC Endpoints (`walk_config` non-audio path)

| ID | What | Why It Matters | Status |
|----|------|---------------|--------|
| C-EP-01 | CDC Notification EP: direction = IN, transfer = Interrupt | The CDC notification endpoint (0x81) must be IN and Interrupt. Not validated at all — the non-audio endpoint path just prints a label. | ✅ Done |
| C-EP-02 | CDC Notification EP: `wMaxPacketSize` ≥ 8 | Minimum for FS interrupt endpoints. | ✅ Done |
| C-EP-03 | CDC Data OUT EP (0x02): direction = OUT, transfer = Bulk | Bulk OUT endpoint for host-to-device data. | ✅ Done |
| C-EP-04 | CDC Data IN EP (0x82): direction = IN, transfer = Bulk | Bulk IN endpoint for device-to-host data. | ✅ Done |
| C-EP-05 | CDC Data EPs: `wMaxPacketSize` ≥ 8 (FS minimum for bulk) | FS bulk endpoints typically use 64 bytes. | ✅ Done |

### 11. CDC-Specific Fields

| ID | What | Why It Matters | Status |
|----|------|---------------|--------|
| C-CDC-01 | CDC ACM: `bmCapabilities` = 0x06 (line coding + serial state) | Verifies the ACM descriptor advertises the correct feature set. | ✅ Done |
| C-CDC-02 | CDC Call Management: `bDataInterface` references valid interface | Should point to the CDC Data interface (interface 1). | ✅ Done |

---

## Summary

| Category | ✅ Done | 🔴 TODO |
|---|---|---|
| Device Descriptor | 3 | 0 |
| Configuration Header | 3 | 0 |
| IAD | 3 | 0 |
| Audio Control Interface | 8 | 0 |
| Audio Streaming Interface | 4 | 0 |
| Audio Endpoint | 3 | 0 |
| Cross-Descriptor (Audio) | 3 | 0 |
| Compile-Time | 2 | 0 |
| String Descriptors | 3 | 0 |
| CDC Endpoints | 5 | 0 |
| CDC Fields | 2 | 0 |
| **Total** | **39** | **0** |

## Priority Order (Audio)

For fixing the most impactful bugs first:

All items are now ✅ Done.
