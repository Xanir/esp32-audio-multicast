#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>

// Host-side test — Unity test framework
#include <unity.h>

/* ========================================================================
 * Mock TinyUSB types/macros for host-side test compilation
 * ======================================================================== */
#define CFG_TUD_ENDPOINT0_SIZE 64
#define CFG_TUD_AUDIO_EP_SZ_OUT 192
#define U16_TO_U8S_LE(n) (uint8_t)((n) & 0xFF), (uint8_t)(((n) >> 8) & 0xFF)
#define TU_BIT(n) (1UL << (n))

/* Audio format constants for cross-validating wMaxPacketSize formula */
#include "../main/include/audio_config.h"

typedef struct {
    uint8_t bLength;  uint8_t bDescriptorType;  uint16_t bcdUSB;
    uint8_t bDeviceClass; uint8_t bDeviceSubClass; uint8_t bDeviceProtocol;
    uint8_t bMaxPacketSize0;
    uint16_t idVendor; uint16_t idProduct; uint16_t bcdDevice;
    uint8_t iManufacturer; uint8_t iProduct; uint8_t iSerialNumber;
    uint8_t bNumConfigurations;
} tusb_desc_device_t;

#define TUSB_DESC_DEVICE                0x01
#define TUSB_DESC_CONFIGURATION         0x02
#define TUSB_DESC_STRING                0x03
#define TUSB_DESC_INTERFACE             0x04
#define TUSB_DESC_ENDPOINT              0x05
#define TUSB_DESC_INTERFACE_ASSOCIATION 0x0B
#define TUSB_DESC_CS_INTERFACE          0x24
#define TUSB_DESC_CS_ENDPOINT           0x25

#define TUSB_CLASS_AUDIO     0x01
#define TUSB_CLASS_CDC       0x02
#define TUSB_CLASS_CDC_DATA  0x0A
#define TUSB_CLASS_MISC      0xEF
#define MISC_SUBCLASS_COMMON 0x02
#define MISC_PROTOCOL_IAD    0x01

#define TUSB_XFER_ISOCHRONOUS   0x01
#define TUSB_XFER_BULK          0x02
#define TUSB_XFER_INTERRUPT     0x03
#define TUSB_ISO_EP_ATT_ASYNCHRONOUS 0x04
#define TUSB_ISO_EP_ATT_ADAPTIVE      0x08
#define TUSB_ISO_EP_ATT_MASK          0x0C

#define AUDIO_CS_AC_INTERFACE_HEADER          0x01
#define AUDIO_CS_AC_INTERFACE_INPUT_TERMINAL  0x02
#define AUDIO_CS_AC_INTERFACE_OUTPUT_TERMINAL 0x03
#define AUDIO_CS_AC_INTERFACE_FEATURE_UNIT    0x06
#define AUDIO_CS_AS_INTERFACE_AS_GENERAL      0x01
#define AUDIO_CS_AS_INTERFACE_FORMAT_TYPE     0x02
#define AUDIO_CS_EP_SUBTYPE_GENERAL           0x01

#define AUDIO_TERM_TYPE_USB_STREAMING       0x0101
#define AUDIO_TERM_TYPE_OUT_GENERIC_SPEAKER 0x0301

#define CDC_FUNC_DESC_HEADER                     0x00
#define CDC_FUNC_DESC_CALL_MANAGEMENT            0x01
#define CDC_FUNC_DESC_ABSTRACT_CONTROL_MANAGEMENT 0x02
#define CDC_FUNC_DESC_UNION                      0x06
#define CDC_COMM_SUBCLASS_ABSTRACT_CONTROL_MODEL 0x02
#define CDC_COMM_PROTOCOL_NONE                   0x00

#define TUD_CONFIG_DESC_LEN        9
#define TUD_AUDIO_DESC_IAD_LEN     8
#define TUD_AUDIO_DESC_STD_AC_LEN  9
#define TUD_AUDIO_DESC_STD_AS_INT_LEN 9
#define TUD_CDC_DESC_LEN           (8+9+5+5+4+5+7+9+7+7)

#define TUD_CONFIG_DESCRIPTOR(cfg,itf,str,len,attr,pwr) \
  9, TUSB_DESC_CONFIGURATION, U16_TO_U8S_LE(len), itf, cfg, str, TU_BIT(7)|attr, (pwr)/2
#define TUD_AUDIO_DESC_IAD(first,n,str) \
  8, TUSB_DESC_INTERFACE_ASSOCIATION, first, n, TUSB_CLASS_AUDIO, 0x00, 0x00, str
#define TUD_AUDIO_DESC_STD_AC(num,ep,str) \
  9, TUSB_DESC_INTERFACE, num, 0, ep, TUSB_CLASS_AUDIO, 0x01, 0x00, str
#define TUD_AUDIO_DESC_STD_AS_INT(num,alt,ep,str) \
  9, TUSB_DESC_INTERFACE, num, alt, ep, TUSB_CLASS_AUDIO, 0x02, 0x00, str
#define TUD_CDC_DESCRIPTOR(itf,str,epn,epnsz,epo,epi,epsz) \
  8, TUSB_DESC_INTERFACE_ASSOCIATION, itf, 2, TUSB_CLASS_CDC, CDC_COMM_SUBCLASS_ABSTRACT_CONTROL_MODEL, CDC_COMM_PROTOCOL_NONE, 0, \
  9, TUSB_DESC_INTERFACE, itf, 0, 1, TUSB_CLASS_CDC, CDC_COMM_SUBCLASS_ABSTRACT_CONTROL_MODEL, CDC_COMM_PROTOCOL_NONE, str, \
  5, TUSB_DESC_CS_INTERFACE, CDC_FUNC_DESC_HEADER, U16_TO_U8S_LE(0x0120), \
  5, TUSB_DESC_CS_INTERFACE, CDC_FUNC_DESC_CALL_MANAGEMENT, 0, (uint8_t)((itf)+1), \
  4, TUSB_DESC_CS_INTERFACE, CDC_FUNC_DESC_ABSTRACT_CONTROL_MANAGEMENT, 6, \
  5, TUSB_DESC_CS_INTERFACE, CDC_FUNC_DESC_UNION, itf, (uint8_t)((itf)+1), \
  7, TUSB_DESC_ENDPOINT, epn, TUSB_XFER_INTERRUPT, U16_TO_U8S_LE(epnsz), 1, \
  9, TUSB_DESC_INTERFACE, (uint8_t)((itf)+1), 0, 2, TUSB_CLASS_CDC_DATA, 0, 0, 0, \
  7, TUSB_DESC_ENDPOINT, epo, TUSB_XFER_BULK, U16_TO_U8S_LE(epsz), 0, \
  7, TUSB_DESC_ENDPOINT, epi, TUSB_XFER_BULK, U16_TO_U8S_LE(epsz), 0

/* ========================================================================
 * Size constants — validated by _Static_assert in usb_descriptors.c
 * Used in place of sizeof() for extern arrays in host-side builds.
 * ======================================================================== */
#define DESC_AUDIO_LEN     118   // CONFIG_AUDIO_TOTAL_LEN
#define DESC_PROV_LEN       75   // CONFIG_PROVISIONING_TOTAL_LEN
#define STRING_ARR_COUNT      5   // string_desc_arr_* array size

/* ========================================================================
 * Descriptor data source — included directly in both modes.
 * (Host-side test builds don't compile the main component separately,
 * so there are no duplicate symbol issues.)
 * ======================================================================== */
#define _TUSB_H_
#define _TUSB_COMMON_H_
#define TUSB_AUDIO_H_
#define _TUSB_CDC_H__
#define TINYUSB_H
#include "../../main/src/usb_descriptors.c"

/* ========================================================================
 * Descriptor callbacks are now in usb_descriptors.c (was esp_tinyusb wrapper).
 * No stubs needed here.
 * ======================================================================== */

/* ========================================================================
 * Validation framework — hybrid: verbose output + Unity assertion tracking
 * ======================================================================== */
static int g_errors = 0, g_warnings = 0, g_checks = 0;
static int g_suite_errors = 0;       /* errors in current test suite */
static const uint8_t* g_raw = NULL;
static uint16_t g_raw_len = 0;

/* NOTE: We cannot use Unity assertion macros inside CHECK/FAIL because Unity
 * uses longjmp (UNITY_FAIL_AND_BAIL) to abort tests on first failure, which
 * would stop all remaining checks. Instead, we track failures with our own
 * counter and call TEST_FAIL() at the end of each test suite if any failures
 * occurred. This preserves the full verbose output while keeping Unity's
 * test-case counter accurate. */
#define PASS(fmt, ...) do { g_checks++; printf("   [PASS] " fmt "\n", ##__VA_ARGS__); } while(0)
#define FAIL(fmt, ...) do { g_checks++; printf("   [FAIL] " fmt "\n", ##__VA_ARGS__); g_errors++; g_suite_errors++; } while(0)
#define WARN(fmt, ...) do { printf("   [WARN] " fmt "\n", ##__VA_ARGS__); g_warnings++; } while(0)
#define CHECK(cond, fmt, ...) do { if (cond) PASS(fmt, ##__VA_ARGS__); else FAIL(fmt, ##__VA_ARGS__); } while(0)

#define SEC(title) printf("\n -- %s --\n", title)
#define DESCF(t, off) printf(" %-18s @ offset %td\n", t, off)
#define FIELD(n,f,v)  printf("   %-20s " f "\n", n, v)

static inline uint16_t le16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static inline uint32_t le24(const uint8_t* p) { return (uint32_t)(p[0] | (p[1] << 8) | (p[2] << 16)); }

typedef struct {
    uint8_t term_ids[8], term_srcs[8];  int term_n;
    uint8_t iface_nums[8];              int iface_n;
    uint8_t iface_alt_iface[8];         // for duplicate (iface, alt) detection
    uint8_t iface_alt_alt[8];           int iface_alt_n;
    uint8_t num_ch, bytes_per_samp, bits_per_samp;
    uint32_t samp_rate;
    uint8_t fu_id;                      // Feature Unit ID (terminal chain integrity)
    bool     has_format, has_ep, has_cs_ep;
} ctx_t;

static void ctx_init(ctx_t* c) { memset(c, 0, sizeof(*c)); }

/* ========================================================================
 * Descriptor validators
 * ======================================================================== */

static void val_device(const tusb_desc_device_t* d) {
    SEC("Device Descriptor");
    FIELD("bLength", "%s", "18");
    FIELD("bDescriptorType", "%s", "Device (0x01)");
    FIELD("bcdUSB", "%s", d->bcdUSB == 0x0110 ? "1.10 (FS)" : d->bcdUSB == 0x0200 ? "2.00" : "?");
    FIELD("bDeviceClass", "%s", d->bDeviceClass == TUSB_CLASS_MISC ? "0xEF (IAD)" : d->bDeviceClass == 0 ? "0x00 (per-iface)" : "?");
    FIELD("bMaxPacketSize0", "%u", (unsigned)d->bMaxPacketSize0);
    FIELD("bcdDevice", "0x%04x", (unsigned)d->bcdDevice);
    FIELD("idVendor", "0x%04x", (unsigned)d->idVendor);
    FIELD("idProduct", "0x%04x", (unsigned)d->idProduct);
    FIELD("bNumConfigurations", "%u", (unsigned)d->bNumConfigurations);

    CHECK(d->bLength == 18, "bLength = 18");
    CHECK(d->bDescriptorType == TUSB_DESC_DEVICE, "bDescriptorType = Device");
    CHECK(d->bMaxPacketSize0 == 8 || d->bMaxPacketSize0 == 16 ||
          d->bMaxPacketSize0 == 32 || d->bMaxPacketSize0 == 64,
          "bMaxPacketSize0 = %u (valid FS)", (unsigned)d->bMaxPacketSize0);
    CHECK(d->bNumConfigurations == 1, "bNumConfigurations = 1");
    CHECK(d->idVendor == 0x303A, "idVendor = 0x303A (Espressif)");
    CHECK(d->idProduct == 0x4002, "idProduct = 0x4002");
    CHECK(d->bcdDevice >= 0x0100,
          "bcdDevice = 0x%04x (sensible release number)", (unsigned)d->bcdDevice);
    // Both audio and provisioning modes use IAD signaling (0xEF/0x02/0x01)
    // because both config descriptors contain an IAD. Windows needs explicit
    // IAD signaling (bDeviceClass=0xEF) to recognize the IAD and load the
    // correct class driver (usbaudio.sys) instead of usbccgp.sys.

    CHECK(d->bDeviceClass == TUSB_CLASS_MISC &&
          d->bDeviceSubClass == MISC_SUBCLASS_COMMON &&
          d->bDeviceProtocol == MISC_PROTOCOL_IAD,
          "Device class = 0xEF/0x02/0x01 (IAD signaling for audio mode)");

    // NOTE: Previously used 0x00/0x00/0x00 which intermittently caused Windows
    // to match USB\\COMPOSITE (usbccgp.sys) instead of USB\\Class_01 (usbaudio.sys),
    // especially on USB 3.0 (xHCI) controllers. IAD signaling makes the behavior
    // consistent across host controllers.
    // String indices: 0 means no string, but we define strings for manuf/product/serial
    CHECK(d->iManufacturer > 0 && d->iProduct > 0 && d->iSerialNumber > 0,
          "String indices set (manuf=%u prod=%u serial=%u)",
          (unsigned)d->iManufacturer, (unsigned)d->iProduct, (unsigned)d->iSerialNumber);
    if (d->bcdUSB < 0x0110)
        FAIL("bcdUSB = 0x%04x (must be >= 1.10 for UAC 1.0)", (unsigned)d->bcdUSB);
    else if (d->bcdUSB == 0x0200)
        WARN("bcdUSB = 2.00: for FS-only audio, 0x0110 avoids HS assumptions");
    else if (d->bcdUSB == 0x0110)
        PASS("bcdUSB = 1.10 (FS-only, correct for full-speed audio)");
}

static void val_config_hdr(const uint8_t* p) {
    SEC("Configuration Header");
    uint16_t wTotal = le16(p+2);
    FIELD("bLength", "%s", "9");
    FIELD("bDescriptorType", "%s", "Config (0x02)");
    FIELD("wTotalLength", "%u", (unsigned)wTotal);
    FIELD("bNumInterfaces", "%u", (unsigned)p[4]);
    FIELD("bmAttributes", "%s", (p[7] & 0x40) ? "Self-powered" : "Bus-powered");
    FIELD("bMaxPower (mA)", "%u", (unsigned)p[8]*2);

    CHECK(p[0] == 9, "bLength = 9");
    CHECK(p[1] == TUSB_DESC_CONFIGURATION, "bDescriptorType = Config");
    CHECK(wTotal == g_raw_len, "wTotalLength (%u) matches array size (%u)",
          (unsigned)wTotal, (unsigned)g_raw_len);
    CHECK(p[8]*2 <= 500, "bMaxPower = %u mA", (unsigned)p[8]*2);
    CHECK(p[4] >= 1, "bNumInterfaces = %u", (unsigned)p[4]);
    CHECK(p[5] >= 1, "bConfigurationValue = %u", (unsigned)p[5]);
    // USB 1.1: bmAttributes bit 7 is reserved and must be 1
    CHECK(p[7] & 0x80,
          "bmAttributes bit 7 set (reserved, required for USB 1.1)");
}

static void val_iad(const uint8_t* p, bool is_audio) {
    DESCF("IAD", p - g_raw);
    FIELD("bFirstInterface", "%u", (unsigned)p[2]);
    FIELD("bInterfaceCount", "%u", (unsigned)p[3]);
    FIELD("bFunctionClass", "%s", p[4] == TUSB_CLASS_AUDIO ? "Audio" : p[4] == TUSB_CLASS_CDC ? "CDC" : "?");
    CHECK(p[0] == 8, "bLength = 8");
    CHECK(p[1] == TUSB_DESC_INTERFACE_ASSOCIATION, "bDescriptorType = IAD");
    CHECK(p[3] >= 1, "bInterfaceCount = %u", (unsigned)p[3]);
    CHECK(p[6] == 0x00,
          "IAD bFunctionProtocol = 0x%02x (expected 0x00 for UAC 1.0; 0x20 = UAC 2.0 MISMATCH)",
          (unsigned)p[6]);
    // Validate function class matches the descriptor set being tested
    if (is_audio) {
        CHECK(p[4] == TUSB_CLASS_AUDIO,
              "IAD bFunctionClass = 0x%02x (expected Audio=0x01)", (unsigned)p[4]);
        CHECK(p[5] == 0x00,
              "IAD bFunctionSubClass = 0x%02x (expected 0x00 for UAC)", (unsigned)p[5]);
    } else {
        CHECK(p[4] == TUSB_CLASS_CDC,
              "IAD bFunctionClass = 0x%02x (expected CDC=0x02)", (unsigned)p[4]);
        CHECK(p[5] == CDC_COMM_SUBCLASS_ABSTRACT_CONTROL_MODEL,
              "IAD bFunctionSubClass = 0x%02x (expected ACM=0x02)", (unsigned)p[5]);
    }
}

static void val_iface(const uint8_t* p, ctx_t* c) {
    uint8_t num = p[2], alt = p[3], nep = p[4], cls = p[5], sub = p[6];
    DESCF("Interface", p - g_raw);
    FIELD("bInterfaceNumber", "%u", (unsigned)num);
    FIELD("bAlternateSetting", "%u", (unsigned)alt);
    FIELD("bNumEndpoints", "%u", (unsigned)nep);
    FIELD("bInterfaceClass", "%s", cls == TUSB_CLASS_AUDIO ? "Audio" : cls == TUSB_CLASS_CDC ? "CDC" : cls == TUSB_CLASS_CDC_DATA ? "CDC Data" : "?");
    FIELD("bInterfaceSubClass", "%s", (cls == TUSB_CLASS_AUDIO && sub == 1) ? "Control" : (cls == TUSB_CLASS_AUDIO && sub == 2) ? "Streaming" : "?");

    CHECK(p[0] == 9, "bLength = 9");
    CHECK(p[1] == TUSB_DESC_INTERFACE, "bDescriptorType = Interface");

    // A-AC-02: Detect duplicate (interface number, alt setting) pairs
    {
        int dup = 0;
        for (int i = 0; i < c->iface_alt_n; i++)
            if (c->iface_alt_iface[i] == num && c->iface_alt_alt[i] == alt)
                { dup = 1; break; }
        CHECK(!dup,
              "IF #%u alt %u not duplicated", (unsigned)num, (unsigned)alt);
        if (c->iface_alt_n < 8) {
            c->iface_alt_iface[c->iface_alt_n] = num;
            c->iface_alt_alt[c->iface_alt_n] = alt;
            c->iface_alt_n++;
        }
    }

    if (cls == TUSB_CLASS_AUDIO) {
        CHECK(sub == 1 || sub == 2,
              "IF #%u bInterfaceSubClass = %u (expected 1=Control or 2=Streaming)",
              (unsigned)num, (unsigned)sub);
        CHECK(p[7] == 0x00,
              "IF #%u bInterfaceProtocol = 0x%02x (expected 0x00 for UAC 1.0)",
              (unsigned)num, (unsigned)p[7]);
    }
    if (alt == 0 && c->iface_n < 8) {
        int dup = 0;
        for (int i = 0; i < c->iface_n; i++) if (c->iface_nums[i] == num) dup = 1;
        if (!dup) c->iface_nums[c->iface_n++] = num;
    }
    if (cls == TUSB_CLASS_AUDIO && sub == 2 && alt == 0)
        CHECK(nep == 0, "Alt 0 has 0 endpoints (zero-bandwidth)");
    if (cls == TUSB_CLASS_AUDIO && sub == 2 && alt > 0)
        CHECK(nep >= 1,
              "Alt %u has %u endpoints (expected >= 1 for operational alt)",
              (unsigned)alt, (unsigned)nep);
}

static void val_cs_ac_hdr(const uint8_t* p, ctx_t* c) { (void)c;
    uint16_t adc = le16(p+3), wTot = le16(p+5);
    uint8_t nCol = p[7], ifNr = p[8];
    DESCF("CS AC Header", p - g_raw);
    FIELD("bcdADC", "%s", adc == 0x0100 ? "1.00 (UAC 1.0)" : "?");
    FIELD("wTotalLength", "%u", (unsigned)wTot);
    FIELD("bInCollection", "%u", (unsigned)nCol);
    FIELD("baInterfaceNr[0]", "%u", (unsigned)ifNr);

    CHECK(p[0] == 9, "bLength = 9");
    CHECK(p[1] == TUSB_DESC_CS_INTERFACE && p[2] == AUDIO_CS_AC_INTERFACE_HEADER,
          "bDescriptor = CS AC Header");
    CHECK(adc == 0x0100, "bcdADC = 1.00 (UAC 1.0)");
    CHECK(nCol >= 1, "bInCollection = %u", (unsigned)nCol);
    {
        // UAC 1.0: wTotalLength = class-specific AC descriptors only.
        // Header(9) + InputTerminal(12) + FeatureUnit(10) + OutputTerminal(9) = 40.
        int expected = 9 + 12 + 10 + 9;
        CHECK(wTot == expected,
              "wTotalLength = %u (expected %u: Hdr+IT+FU+OT, class-specific only)",
              (unsigned)wTot, expected);
    }
}

static void val_in_term(const uint8_t* p, ctx_t* c) {
    uint8_t tid = p[3], nch = p[7];
    uint16_t ttyp = le16(p+4), chcfg = le16(p+8);
    DESCF("Input Terminal", p - g_raw);
    FIELD("bTerminalID", "%u", (unsigned)tid);
    FIELD("wTerminalType", "%s", ttyp == AUDIO_TERM_TYPE_USB_STREAMING ? "USB Streaming (0x0101)" : "?");
    FIELD("bNrChannels", "%u", (unsigned)nch);
    FIELD("wChannelConfig", "%s", chcfg == 0x0003 ? "0x0003 (L+R)" : "?");

    CHECK(p[0] == 12, "bLength = 12");
    CHECK(p[2] == AUDIO_CS_AC_INTERFACE_INPUT_TERMINAL, "Subtype = Input Terminal");
    CHECK(tid > 0, "bTerminalID = %u", (unsigned)tid);
    CHECK(ttyp == AUDIO_TERM_TYPE_USB_STREAMING,
          "wTerminalType = USB Streaming (0x%04x)", (unsigned)ttyp);
    CHECK(nch >= 1 && nch <= 8, "bNrChannels = %u", (unsigned)nch);
    CHECK(chcfg == 0x0003, "wChannelConfig = L+R (0x0003) for stereo");
    if (c->term_n < 8) {
        c->term_ids[c->term_n] = tid; c->term_srcs[c->term_n] = 0; c->term_n++;
    }
    c->num_ch = nch;
}

static void val_out_term(const uint8_t* p, ctx_t* c) {
    uint8_t tid = p[3], src = p[7];
    uint16_t ttyp = le16(p+4);
    DESCF("Output Terminal", p - g_raw);
    FIELD("bTerminalID", "%u", (unsigned)tid);
    FIELD("wTerminalType", "%s", ttyp == AUDIO_TERM_TYPE_OUT_GENERIC_SPEAKER ? "Speaker (0x0301)" : "?");
    FIELD("bSourceID", "%u", (unsigned)src);

    CHECK(p[0] == 9, "bLength = 9");
    CHECK(p[2] == AUDIO_CS_AC_INTERFACE_OUTPUT_TERMINAL, "Subtype = Output Terminal");
    CHECK(tid > 0, "bTerminalID = %u", (unsigned)tid);
    CHECK(ttyp == AUDIO_TERM_TYPE_OUT_GENERIC_SPEAKER,
          "wTerminalType = Speaker (0x%04x)", (unsigned)ttyp);
    {
        int found = (src == c->fu_id);
        for (int i = 0; i < c->term_n; i++) if (c->term_ids[i] == src) found = 1;
        CHECK(found, "bSourceID = %u references known terminal or unit", (unsigned)src);
        // A-AC-08: OT bSourceID should match Feature Unit ID
        if (c->fu_id > 0) {
            CHECK(src == c->fu_id,
                  "OT bSourceID = %u matches Feature Unit ID %u",
                  (unsigned)src, (unsigned)c->fu_id);
        }
    }
    if (c->term_n < 8) {
        c->term_ids[c->term_n] = tid; c->term_srcs[c->term_n] = src; c->term_n++;
    }
}

static void val_feature_unit(const uint8_t* p, ctx_t* c) {
    uint8_t uid = p[3], src = p[4], ctrl_sz = p[5];
    unsigned num_ctrls;
    DESCF("Feature Unit", p - g_raw);
    FIELD("bUnitID", "%u", (unsigned)uid);
    FIELD("bSourceID", "%u", (unsigned)src);
    FIELD("bControlSize", "%u", (unsigned)ctrl_sz);
    CHECK(p[2] == AUDIO_CS_AC_INTERFACE_FEATURE_UNIT, "Subtype = Feature Unit");
    CHECK(uid > 0, "bUnitID = %u", (unsigned)uid);

    // A-AC-05: bSourceID references a known terminal
    if (c->term_n > 0) {
        int found = 0;
        for (int i = 0; i < c->term_n; i++)
            if (c->term_ids[i] == src) { found = 1; break; }
        CHECK(found,
              "FU bSourceID = %u references known terminal", (unsigned)src);
    }
    c->fu_id = uid;

    // bLength = 7 + num_ctrls * ctrl_sz  =>  num_ctrls = (bLength - 7) / ctrl_sz
    CHECK(ctrl_sz >= 1, "bControlSize >= 1");
    if (ctrl_sz > 0) {
        num_ctrls = (p[0] - 7) / ctrl_sz;
        CHECK(num_ctrls >= 1, "At least one bmaControls entry (master)");
        FIELD("num bmaControls entries", "%u", num_ctrls);
        // Validate bLength formula: 7 + (channels+1) * bControlSize
        if (c->num_ch > 0) {
            unsigned expected_len = (unsigned)(7 + (c->num_ch + 1) * ctrl_sz);
            CHECK(p[0] == expected_len,
                  "bLength = %u (expected 7 + (ch+1)*ctrl_sz = 7 + (%u+1)*%u = %u)",
                  (unsigned)p[0], (unsigned)c->num_ch, (unsigned)ctrl_sz, expected_len);
        } else {
            CHECK(p[0] >= 9, "bLength = %u (>= 9 for FU, num_ch unknown yet)", (unsigned)p[0]);
        }
        // Check every control entry has Mute (bit 0) + Volume (bit 1) set
        for (unsigned i = 0; i < num_ctrls; i++) {
            uint8_t ctrl_byte = p[6 + i * ctrl_sz];
            const char* ch_label;
            char ch_buf[16];
            if (i == 0) {
                ch_label = "master";
            } else {
                snprintf(ch_buf, sizeof(ch_buf), "ch %u", (unsigned)(i - 1));
                ch_label = ch_buf;
            }
            CHECK((ctrl_byte & 0x03) == 0x03,
                  "bmaControls[%u] (%s) has Mute+Volume bits (0x%02x & 0x03 == 0x%02x)",
                  i, ch_label,
                  (unsigned)ctrl_byte, (unsigned)(ctrl_byte & 0x03));
        }
    }
}

static void val_as_gen(const uint8_t* p, ctx_t* c) {
    uint8_t link = p[3];
    uint16_t fmt = le16(p+5);
    DESCF("CS AS General", p - g_raw);
    FIELD("bTerminalLink", "%u", (unsigned)link);
    FIELD("bDelay (frames)", "%u", (unsigned)p[4]);
    FIELD("wFormatTag", "%s", fmt == 0x0001 ? "PCM (0x0001)" : "?");

    CHECK(p[0] == 7, "bLength = 7");
    CHECK(p[2] == AUDIO_CS_AS_INTERFACE_AS_GENERAL, "Subtype = AS General");
    CHECK(fmt == 0x0001, "wFormatTag = PCM");
    CHECK(p[4] >= 1, "bDelay = %u (expected >= 1 frame)", (unsigned)p[4]);
    {
        int found = 0;
        for (int i = 0; i < c->term_n; i++) if (c->term_ids[i] == link) found = 1;
        CHECK(found, "bTerminalLink = %u references known terminal", (unsigned)link);
    }
}

static void val_format(const uint8_t* p, ctx_t* c) {
    uint8_t ftyp = p[3], nch = p[4], ssz = p[5], bits = p[6];
    uint8_t sam_freq_type = p[7];
    uint32_t freq = le24(p+8);
    DESCF("Type I Format", p - g_raw);
    FIELD("bFormatType", "%s", ftyp == 1 ? "TYPE_I / PCM" : "?");
    FIELD("bNrChannels", "%u", (unsigned)nch);
    FIELD("bSubframeSize", "%u", (unsigned)ssz);
    FIELD("bBitResolution", "%u", (unsigned)bits);
    FIELD("bSamFreqType", "%u", (unsigned)sam_freq_type);
    FIELD("tSamFreq[0]", "%u", (unsigned)freq);

    CHECK(p[2] == AUDIO_CS_AS_INTERFACE_FORMAT_TYPE, "Subtype = Format Type");
    CHECK(ftyp == 1, "bFormatType = TYPE_I (PCM)");
    CHECK(sam_freq_type >= 1,
          "bSamFreqType = %u (must be >= 1; 0 = continuous range, unsupported for Type I)",
          (unsigned)sam_freq_type);
    CHECK(p[0] == 8 + 3 * sam_freq_type,
          "bLength = %u (expected 8 + 3 * bSamFreqType = 8 + 3 * %u = %u)",
          (unsigned)p[0], (unsigned)sam_freq_type, (unsigned)(8 + 3 * sam_freq_type));
    CHECK(nch == c->num_ch, "bNrChannels (%u) matches Input Terminal (%u)",
          (unsigned)nch, (unsigned)c->num_ch);
    CHECK(nch == 2, "bNrChannels = 2 (stereo)");
    CHECK(ssz == 2, "bSubframeSize = 2 bytes (16-bit)");
    CHECK(bits == 16, "bBitResolution = 16 bits");
    CHECK(bits <= ssz*8, "bBitResolution <= bSubframeSize*8");
    CHECK(freq == 48000, "tSamFreq = 48000 Hz (matches SAMPLE_RATE)");
    c->samp_rate = freq; c->num_ch = nch;
    c->bytes_per_samp = ssz; c->bits_per_samp = bits;
    c->has_format = true;
}

static void val_ep(const uint8_t* p, ctx_t* c) {
    uint8_t addr = p[2], attr = p[3];
    uint16_t mps = le16(p+4);
    uint8_t iv = p[6], epnum = addr & 0x0F;
    const char* dir = (addr & 0x80) ? "IN" : "OUT";
    const char* sync = "?";
    if ((attr & 0x03) == TUSB_XFER_ISOCHRONOUS) {
        switch (attr & TUSB_ISO_EP_ATT_MASK) {
            case TUSB_ISO_EP_ATT_ADAPTIVE:      sync = "Adaptive"; break;
            case TUSB_ISO_EP_ATT_ASYNCHRONOUS:  sync = "Async"; break;
        }
    }

    DESCF("Endpoint", p - g_raw);
    FIELD("bEndpointAddress", "%u", (unsigned)addr);
    FIELD("Direction", "%s", dir);
    FIELD("Sync type", "%s", sync);
    FIELD("wMaxPacketSize", "%u", (unsigned)mps);
    FIELD("bInterval", "%u", (unsigned)iv);

    CHECK((addr & 0x80) == 0, "Direction = OUT (audio speaker)");
    CHECK((attr & 0x03) == TUSB_XFER_ISOCHRONOUS, "Transfer = Isochronous");
    CHECK((attr & TUSB_ISO_EP_ATT_MASK) == TUSB_ISO_EP_ATT_ADAPTIVE,
          "Sync = Adaptive (no feedback EP needed)");
    CHECK(mps == CFG_TUD_AUDIO_EP_SZ_OUT,
          "wMaxPacketSize (%u) matches CFG_TUD_AUDIO_EP_SZ_OUT (%u)",
          (unsigned)mps, (unsigned)CFG_TUD_AUDIO_EP_SZ_OUT);
    {
        unsigned expected_ep_sz = (unsigned)(AUDIO_SAMPLE_RATE * AUDIO_CHANNELS
                                              * (AUDIO_BIT_DEPTH / 8) / 1000);
        CHECK(mps == expected_ep_sz,
              "wMaxPacketSize (%u) matches audio format formula"
              " (%u \u00d7 %u \u00d7 %u / 1000 = %u)",
              (unsigned)mps, AUDIO_SAMPLE_RATE, AUDIO_CHANNELS,
              (unsigned)(AUDIO_BIT_DEPTH / 8), expected_ep_sz);
    }
    CHECK(iv == 1, "bInterval = 1 ms (FS isochronous)");
    CHECK(p[7] == 0, "bRefresh = 0 (no rate feedback for adaptive)");
    CHECK(p[8] == 0, "bSynchAddress = 0 (no synch endpoint for adaptive)");
    CHECK(epnum != 0, "EP number != 0");
    CHECK(p[0] == 9, "bLength = 9 (iso EP)");
    c->has_ep = true;
}

static void val_cs_ep(const uint8_t* p, ctx_t* c) {
    uint8_t attr = p[3];
    DESCF("CS EP General", p - g_raw);
    FIELD("bmAttributes", "%s", (attr & 1) ? "SamplingFreq control" : "?");
    FIELD("bLockDelayUnits", "%s", (unsigned)p[4] == 0 ? "Undefined" : p[4] == 1 ? "ms" : "PCM");
    FIELD("wLockDelay", "%u", (unsigned)le16(p+5));

    CHECK(p[0] == 7, "bLength = 7");
    CHECK(p[1] == TUSB_DESC_CS_ENDPOINT, "bDescriptorType = CS Endpoint");
    CHECK(p[2] == AUDIO_CS_EP_SUBTYPE_GENERAL, "Subtype = EP General");
    CHECK(attr & 1, "Sampling frequency control enabled");
    c->has_cs_ep = true;
}


/* --- CDC validators --- */
static void val_cdc_hdr(const uint8_t* p) {
    DESCF("CDC Header Func", p - g_raw);
    FIELD("bcdCDC", "%u", (unsigned)le16(p+3));
    CHECK(p[0] == 5, "bLength = 5");
    CHECK(p[2] == CDC_FUNC_DESC_HEADER, "Subtype = Header");
    CHECK(le16(p+3) >= 0x0110, "bcdCDC >= 1.10");
}

/* CDC endpoint validator: checks direction, transfer type, and size */
static void val_cdc_ep(const uint8_t* p) {
    uint8_t addr = p[2], attr = p[3];
    uint16_t mps = le16(p+4);
    uint8_t epnum = addr & 0x0F;
    bool is_in = (addr & 0x80) != 0;
    uint8_t xfer = attr & 0x03;
    DESCF("CDC Endpoint", p - g_raw);
    FIELD("bEndpointAddress", "0x%02x", (unsigned)addr);
    FIELD("Direction", "%s", is_in ? "IN" : "OUT");
    FIELD("Transfer type", "%s", xfer == TUSB_XFER_INTERRUPT ? "Interrupt" :
                               xfer == TUSB_XFER_BULK ? "Bulk" : "?");
    FIELD("wMaxPacketSize", "%u", (unsigned)mps);
    CHECK(p[0] == 7, "bLength = 7 (CDC EPs are 7 bytes)");
    CHECK(p[1] == TUSB_DESC_ENDPOINT, "bDescriptorType = Endpoint");
    CHECK(epnum != 0, "EP number != 0");
    CHECK(mps >= 8, "wMaxPacketSize (%u) >= 8 (minimum for FS)", (unsigned)mps);

    // Validate specific endpoints
    if (addr == 0x81) {
        // CDC Notification EP
        CHECK(is_in, "Notify EP direction = IN");
        CHECK(xfer == TUSB_XFER_INTERRUPT, "Notify EP transfer = Interrupt");
    } else if (addr == 0x02) {
        // CDC Data OUT EP
        CHECK(!is_in, "Data OUT EP direction = OUT");
        CHECK(xfer == TUSB_XFER_BULK, "Data OUT EP transfer = Bulk");
    } else if (addr == 0x82) {
        // CDC Data IN EP
        CHECK(is_in, "Data IN EP direction = IN");
        CHECK(xfer == TUSB_XFER_BULK, "Data IN EP transfer = Bulk");
    }
}
static void val_cdc_cm(const uint8_t* p) {
    DESCF("CDC Call Mgmt", p - g_raw);
    FIELD("bmCapabilities", "%u", (unsigned)p[3]);
    FIELD("bDataInterface", "%u", (unsigned)p[4]);
    CHECK(p[0] == 5, "bLength = 5");
    CHECK(p[2] == CDC_FUNC_DESC_CALL_MANAGEMENT, "Subtype = Call Management");
    // C-CDC-02: bDataInterface should reference a valid interface (typically 1)
    CHECK(p[4] == 1, "bDataInterface = 1 (CDC Data interface)");
}
static void val_cdc_acm(const uint8_t* p) {
    DESCF("CDC ACM", p - g_raw);
    FIELD("bmCapabilities", "%u", (unsigned)p[3]);
    CHECK(p[0] == 4, "bLength = 4");
    CHECK(p[2] == CDC_FUNC_DESC_ABSTRACT_CONTROL_MANAGEMENT, "Subtype = ACM");
    // C-CDC-01: bmCapabilities = 0x06 (line coding + serial state)
    CHECK(p[3] == 0x06,
          "bmCapabilities = 0x%02x (expected 0x06: line coding + serial state)",
          (unsigned)p[3]);
}
static void val_cdc_union(const uint8_t* p) {
    uint8_t ctrl = p[3], sub = p[4];
    DESCF("CDC Union", p - g_raw);
    FIELD("bControlInterface", "%u", (unsigned)ctrl);
    FIELD("bSubordinateInterface", "%u", (unsigned)sub);
    CHECK(p[0] == 5, "bLength = 5");
    CHECK(p[2] == CDC_FUNC_DESC_UNION, "Subtype = Union");
    CHECK(sub == ctrl + 1, "Data iface (%u) = Control iface (%u) + 1", (unsigned)sub, (unsigned)ctrl);
}

/* ========================================================================
 * Config descriptor walker
 * ======================================================================== */
static void walk_config(bool is_audio) {
    ctx_t ctx; ctx_init(&ctx);
    uint16_t off = 9;
    uint8_t cur_iface_subclass = 0;  /* 0=unknown, 1=AC, 2=AS */
    uint8_t iad_first_iface = 0, iad_iface_count = 0;
    bool    iad_found = false;
    uint8_t ep_addrs[8];             int ep_n = 0;

    val_config_hdr(g_raw);

    while (off < g_raw_len) {
        uint8_t len = g_raw[off];
        uint8_t typ = g_raw[off + 1];

        if (off + len > g_raw_len) {
            FAIL("Descriptor at off %u claims len %u, exceeds total %u", off, len, g_raw_len);
            return;
        }
        if (len < 2) { FAIL("Invalid bLength %u at off %u", len, off); return; }

        switch (typ) {
        case TUSB_DESC_INTERFACE_ASSOCIATION:
            iad_first_iface = g_raw[off + 2];
            iad_iface_count = g_raw[off + 3];
            iad_found = true;
            val_iad(g_raw + off, is_audio);
            break;
        case TUSB_DESC_INTERFACE:
            val_iface(g_raw + off, &ctx);
            /* track subclass to disambiguate AC vs AS CS descriptors */
            if (g_raw[off+5] == TUSB_CLASS_AUDIO)
                cur_iface_subclass = g_raw[off+6];
            break;
        case TUSB_DESC_CS_INTERFACE:
            if (is_audio) {
                if (cur_iface_subclass == 1) {  /* Audio Control */
                    switch (g_raw[off + 2]) {
                    case AUDIO_CS_AC_INTERFACE_HEADER:         val_cs_ac_hdr(g_raw+off, &ctx); break;
                    case AUDIO_CS_AC_INTERFACE_INPUT_TERMINAL:  val_in_term(g_raw+off, &ctx); break;
                    case AUDIO_CS_AC_INTERFACE_FEATURE_UNIT:    val_feature_unit(g_raw+off, &ctx); break;
                    case AUDIO_CS_AC_INTERFACE_OUTPUT_TERMINAL: val_out_term(g_raw+off, &ctx); break;
                    default: printf("   [INFO] Unhandled AC CS subtype 0x%02X at off %u\n", g_raw[off+2], off); break;
                    }
                } else if (cur_iface_subclass == 2) {  /* Audio Streaming */
                    switch (g_raw[off + 2]) {
                    case AUDIO_CS_AS_INTERFACE_AS_GENERAL:  val_as_gen(g_raw+off, &ctx); break;
                    case AUDIO_CS_AS_INTERFACE_FORMAT_TYPE: val_format(g_raw+off, &ctx); break;
                    default: printf("   [INFO] Unhandled AS CS subtype 0x%02X at off %u\n", g_raw[off+2], off); break;
                    }
                } else {
                    printf("   [INFO] CS descriptor 0x%02X before interface at off %u\n", g_raw[off+2], off);
                }
            } else {
                switch (g_raw[off + 2]) {
                case CDC_FUNC_DESC_HEADER:                     val_cdc_hdr(g_raw+off); break;
                case CDC_FUNC_DESC_CALL_MANAGEMENT:             val_cdc_cm(g_raw+off); break;
                case CDC_FUNC_DESC_ABSTRACT_CONTROL_MANAGEMENT: val_cdc_acm(g_raw+off); break;
                case CDC_FUNC_DESC_UNION:                       val_cdc_union(g_raw+off); break;
                default: printf("   [INFO] Unhandled CDC subtype 0x%02X at off %u\n", g_raw[off+2], off); break;
                }
            }
            break;
        case TUSB_DESC_ENDPOINT:
            if (is_audio) val_ep(g_raw + off, &ctx);
            else { val_cdc_ep(g_raw + off); }
            // A-X-01: Check endpoint address uniqueness
            {
                uint8_t ep_addr = g_raw[off + 2];
                int dup = 0;
                for (int i = 0; i < ep_n; i++)
                    if (ep_addrs[i] == ep_addr) { dup = 1; break; }
                CHECK(!dup,
                      "Endpoint address 0x%02x is unique", (unsigned)ep_addr);
                if (ep_n < 8) ep_addrs[ep_n++] = ep_addr;
            }
            break;
        case TUSB_DESC_CS_ENDPOINT:
            if (is_audio) val_cs_ep(g_raw + off, &ctx);
            break;
        default:
            WARN("Unknown descriptor type 0x%02X at off %u", typ, off);
        }
        off += len;
    }

    // Validate IAD bFirstInterface + bInterfaceCount match actual interfaces
    CHECK(iad_found, "IAD present");
    if (iad_found && ctx.iface_n > 0) {
        uint8_t min_iface = ctx.iface_nums[0];
        for (int i = 1; i < ctx.iface_n; i++)
            if (ctx.iface_nums[i] < min_iface)
                min_iface = ctx.iface_nums[i];
        CHECK(min_iface == iad_first_iface,
              "IAD bFirstInterface (%u) matches lowest interface number (%u)",
              (unsigned)iad_first_iface, (unsigned)min_iface);
        CHECK((unsigned)ctx.iface_n == (unsigned)iad_iface_count,
              "IAD bInterfaceCount (%u) matches number of unique interfaces (%d)",
              (unsigned)iad_iface_count, ctx.iface_n);
    }

    if (is_audio) {
        CHECK(ctx.has_format, "Format Type descriptor present");
        CHECK(ctx.has_ep, "Endpoint descriptor present");
        CHECK(ctx.has_cs_ep, "CS EP descriptor present");
        CHECK(ctx.term_n >= 2, "Terminal chain present (IT + OT)");
        if (ctx.term_n >= 2) {
            int chain_ok = 1;
            for (int i = 0; i < ctx.term_n; i++)
                if (ctx.term_srcs[i] != 0) {
                    int found = (ctx.term_srcs[i] == ctx.fu_id);
                    for (int j = 0; j < ctx.term_n; j++)
                        if (ctx.term_ids[j] == ctx.term_srcs[i]) found = 1;
                    if (!found) { chain_ok = 0; break; }
                }
            CHECK(chain_ok, "All terminal source IDs reference known terminals or units");
        }
    }
}

/* ========================================================================
 * String tests
 * ======================================================================== */
static void test_strings(void) {
    SEC("String Descriptors");

    // Helper lambda: get string content (skipping language ID bLength/bDescriptorType)
    // Returns pointer to static buffer
    static char _strbuf[64];

    // --- Audio mode strings ---
    g_provisioning_mode = false;
    {
        // Check string array size
        unsigned arr_sz = STRING_ARR_COUNT;
        CHECK(arr_sz == 5, "Audio string array has %u entries (expected 5)", arr_sz);

        // A-STR-01: Language ID string (index 0) format
        const uint16_t* s0 = tud_descriptor_string_cb(0, 0);
        uint8_t s0_len = s0[0] & 0xFF;
        uint8_t s0_type = (s0[0] >> 8) & 0xFF;
        CHECK(s0_len == 4, "String[0] bLength = %u (expected 4 for language ID)",
              (unsigned)s0_len);
        CHECK(s0_type == TUSB_DESC_STRING,
              "String[0] bDescriptorType = 0x%02x (expected STRING=0x03)",
              (unsigned)s0_type);
        CHECK(s0[1] == 0x0409,
              "String[0] wLANGID[0] = 0x%04x (expected 0x0409 = English US)",
              (unsigned)s0[1]);

        // A-STR-02: Verify all referenced descriptor string indices exist
        // Device descriptor references: iManufacturer=1, iProduct=2, iSerialNumber=3
        const char** audio_arr = string_desc_arr_audio;
        CHECK(audio_arr[1] != NULL, "String[1] (Manufacturer) is not NULL");
        CHECK(strlen(audio_arr[1]) > 0, "String[1] (Manufacturer) is non-empty");
        CHECK(audio_arr[2] != NULL, "String[2] (Product) is not NULL");
        CHECK(strlen(audio_arr[2]) > 0, "String[2] (Product) is non-empty");
        CHECK(audio_arr[3] != NULL, "String[3] (Serial) is not NULL");

        // Verify product string content
        const uint16_t* s2 = tud_descriptor_string_cb(2, 0);
        uint8_t s2_len = s2[0] & 0xFF;
        memset(_strbuf, 0, sizeof(_strbuf));
        for (uint8_t i = 1; i < s2_len / 2 && i < 30; i++)
            _strbuf[i - 1] = (char)s2[i];
        CHECK(strcmp(_strbuf, "USB Audio Device") == 0,
              "Audio product = \"USB Audio Device\" (got \"%s\")", _strbuf);
    }

    // --- Provisioning mode strings ---
    g_provisioning_mode = true;
    {
        unsigned arr_sz = STRING_ARR_COUNT;
        CHECK(arr_sz == 5, "Provisioning string array has %u entries (expected 5)", arr_sz);

        // A-STR-02: Verify referenced string indices exist
        const char** prov_arr = string_desc_arr_provisioning;
        CHECK(prov_arr[1] != NULL, "String[1] (Manufacturer) is not NULL");
        CHECK(strlen(prov_arr[1]) > 0, "String[1] (Manufacturer) is non-empty");
        CHECK(prov_arr[2] != NULL, "String[2] (Product) is not NULL");
        CHECK(strlen(prov_arr[2]) > 0, "String[2] (Product) is non-empty");
        CHECK(prov_arr[3] != NULL, "String[3] (Serial) is not NULL");
        CHECK(prov_arr[4] != NULL, "String[4] (CDC Interface) is not NULL");

        // Verify product string content
        const uint16_t* s2 = tud_descriptor_string_cb(2, 0);
        uint8_t s2_len = s2[0] & 0xFF;
        memset(_strbuf, 0, sizeof(_strbuf));
        for (uint8_t i = 1; i < s2_len / 2 && i < 30; i++)
            _strbuf[i - 1] = (char)s2[i];
        CHECK(strcmp(_strbuf, "Provisioning Mode") == 0,
              "Provisioning product = \"Provisioning Mode\" (got \"%s\")", _strbuf);
    }
}

/* ========================================================================
 * setUp / tearDown stubs (strong symbols) — required by Unity during linking.
 * MinGW ld with --gc-sections may drop weak symbols from unity_config.o,
 * so these are defined here to guarantee they're available at link time.
 * ======================================================================== */
void setUp(void) { }
void tearDown(void) { }
void suiteSetUp(void) { }
int suiteTearDown(int num_failures) { return num_failures; }

/* ========================================================================
 * Test functions — each called via RUN_TEST() so Unity tracks them.
 * ======================================================================== */

static void test_audio_suite(void) {
    g_suite_errors = 0;
    g_provisioning_mode = false;
    printf("\n"); SEC("Audio Descriptors");
    val_device(&desc_device_audio);
    g_raw = desc_configuration_audio;
    g_raw_len = DESC_AUDIO_LEN;
    walk_config(true);
    test_strings();
    if (g_suite_errors > 0) TEST_FAIL();
}

static void test_provisioning_suite(void) {
    g_suite_errors = 0;
    g_provisioning_mode = true;
    printf("\n"); SEC("Provisioning (CDC) Descriptors");
    val_device(&desc_device_provisioning);
    g_raw = desc_configuration_provisioning;
    g_raw_len = DESC_PROV_LEN;
    walk_config(false);
    test_strings();
    if (g_suite_errors > 0) TEST_FAIL();
}

/* ========================================================================
 * Test entry point — ESP32 uses app_main(), native uses main().
 * Both call RUN_TEST for each suite so Unity's counter is accurate.
 * ESP_PLATFORM is defined by ESP-IDF toolchain.
 * ======================================================================== */
#ifdef ESP_PLATFORM
void app_main(void) {
#else
int main(void) {
#endif
    UNITY_BEGIN();
    RUN_TEST(test_audio_suite);
    RUN_TEST(test_provisioning_suite);

    // Custom detailed summary
    printf("\n========================================\n");
    printf("TOTAL: %d checks, %d passed, %d FAILED, %d warnings\n",
           g_checks, g_checks - g_errors, g_errors, g_warnings);
    printf("========================================\n");

    UNITY_END();
#ifndef ESP_PLATFORM
    return g_errors > 0 ? 1 : 0;
#endif
}
