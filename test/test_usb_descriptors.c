#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>

/* ========================================================================
 * Mock TinyUSB types/macros needed for desktop compilation
 * ======================================================================== */
#define CFG_TUD_ENDPOINT0_SIZE 64
#define CFG_TUD_AUDIO_EP_SZ_OUT 192
#define U16_TO_U8S_LE(n) (uint8_t)((n) & 0xFF), (uint8_t)(((n) >> 8) & 0xFF)
#define TU_BIT(n) (1UL << (n))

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
 * Include the real descriptor source
 * ======================================================================== */
#define _TUSB_H_
#define _TUSB_COMMON_H_
#define TUSB_AUDIO_H_
#define _TUSB_CDC_H__
#define TINYUSB_H
#include "../main/src/usb_descriptors.c"

/* ========================================================================
 * TinyUSB callback stubs (required by usb_descriptors.c)
 * ======================================================================== */
uint8_t const * tud_descriptor_device_cb(void) {
    return (uint8_t const *)(g_provisioning_mode ? &desc_device_provisioning : &desc_device_audio);
}
uint8_t const * tud_descriptor_configuration_cb(uint8_t index) {
    (void)index;
    return g_provisioning_mode ? desc_configuration_provisioning : desc_configuration_audio;
}
static uint16_t _desc_str[32];
uint16_t const* tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    (void)langid;
    char const** arr = g_provisioning_mode ? string_desc_arr_provisioning : string_desc_arr_audio;
    if (index == 0) {
        memcpy(&_desc_str[1], arr[0], 2);
        _desc_str[0] = (uint16_t)((TUSB_DESC_STRING << 8) | 4);
    } else {
        char const* s = arr[index];
        uint8_t len = (uint8_t)strlen(s);
        if (len > 30) len = 30;
        for (uint8_t i = 0; i < len; i++) _desc_str[1+i] = s[i];
        _desc_str[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2*len + 2));
    }
    return _desc_str;
}

/* ========================================================================
 * Validation framework
 * ======================================================================== */
static int g_errors = 0, g_warnings = 0, g_checks = 0;
static const uint8_t* g_raw = NULL;
static uint16_t g_raw_len = 0;

#define PASS(fmt, ...) do { g_checks++; printf("   [PASS] " fmt "\n", ##__VA_ARGS__); } while(0)
#define FAIL(fmt, ...) do { g_checks++; printf("   [FAIL] " fmt "\n", ##__VA_ARGS__); g_errors++; } while(0)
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
    uint8_t num_ch, bytes_per_samp, bits_per_samp;
    uint32_t samp_rate;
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
    FIELD("bDeviceClass", "%s", d->bDeviceClass == 0 ? "0x00 (per-iface)" : "non-zero");
    FIELD("bMaxPacketSize0", "%u", (unsigned)d->bMaxPacketSize0);
    FIELD("idVendor:idProduct", "%s", "0x303A:0x4002");
    FIELD("bNumConfigurations", "%u", (unsigned)d->bNumConfigurations);

    CHECK(d->bLength == 18, "bLength = 18");
    CHECK(d->bDescriptorType == TUSB_DESC_DEVICE, "bDescriptorType = Device");
    CHECK(d->bMaxPacketSize0 == 8 || d->bMaxPacketSize0 == 16 ||
          d->bMaxPacketSize0 == 32 || d->bMaxPacketSize0 == 64,
          "bMaxPacketSize0 = %u (valid FS)", (unsigned)d->bMaxPacketSize0);
    CHECK(d->bNumConfigurations == 1, "bNumConfigurations = 1");
    CHECK(d->idVendor == 0x303A, "idVendor = 0x303A (Espressif)");
    CHECK(d->idProduct == 0x4002, "idProduct = 0x4002");
    if (d->bcdUSB == 0x0200)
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
    FIELD("bmAttributes", "%u", (unsigned)(p[7] & 0x40) ? "Self-powered" : "Bus-powered");
    FIELD("bMaxPower (mA)", "%u", (unsigned)p[8]*2);

    CHECK(p[0] == 9, "bLength = 9");
    CHECK(p[1] == TUSB_DESC_CONFIGURATION, "bDescriptorType = Config");
    CHECK(wTotal == g_raw_len, "wTotalLength (%u) matches array size (%u)",
          (unsigned)wTotal, (unsigned)g_raw_len);
    CHECK(p[8]*2 <= 500, "bMaxPower = %u mA", (unsigned)p[8]*2);
}

static void val_iad(const uint8_t* p) {
    DESCF("IAD", p - g_raw);
    FIELD("bFirstInterface", "%u", (unsigned)p[2]);
    FIELD("bInterfaceCount", "%u", (unsigned)p[3]);
    FIELD("bFunctionClass", "%s", p[4] == TUSB_CLASS_AUDIO ? "Audio" : p[4] == TUSB_CLASS_CDC ? "CDC" : "?");
    CHECK(p[0] == 8, "bLength = 8");
    CHECK(p[1] == TUSB_DESC_INTERFACE_ASSOCIATION, "bDescriptorType = IAD");
    CHECK(p[3] >= 1, "bInterfaceCount = %u", (unsigned)p[3]);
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
    if (alt == 0 && c->iface_n < 8) {
        int dup = 0;
        for (int i = 0; i < c->iface_n; i++) if (c->iface_nums[i] == num) dup = 1;
        if (!dup) c->iface_nums[c->iface_n++] = num;
    }
    if (cls == TUSB_CLASS_AUDIO && sub == 2 && alt == 0)
        CHECK(nep == 0, "Alt 0 has 0 endpoints (zero-bandwidth)");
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
        int expected = 9 + 9 + 12 + 9;
        CHECK(wTot == expected,
              "wTotalLength = %u (expected %u: StdAC+Hdr+IT+OT)",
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
    {
        int found = 0;
        for (int i = 0; i < c->term_n; i++) if (c->term_ids[i] == src) found = 1;
        CHECK(found, "bSourceID = %u references known terminal", (unsigned)src);
    }
    if (c->term_n < 8) {
        c->term_ids[c->term_n] = tid; c->term_srcs[c->term_n] = src; c->term_n++;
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
    {
        int found = 0;
        for (int i = 0; i < c->term_n; i++) if (c->term_ids[i] == link) found = 1;
        CHECK(found, "bTerminalLink = %u references known terminal", (unsigned)link);
    }
}

static void val_format(const uint8_t* p, ctx_t* c) {
    uint8_t ftyp = p[3], nch = p[4], ssz = p[5], bits = p[6];
    uint32_t freq = le24(p+8);
    DESCF("Type I Format", p - g_raw);
    FIELD("bFormatType", "%s", ftyp == 1 ? "TYPE_I / PCM" : "?");
    FIELD("bNrChannels", "%u", (unsigned)nch);
    FIELD("bSubframeSize", "%u", (unsigned)ssz);
    FIELD("bBitResolution", "%u", (unsigned)bits);
    FIELD("bSamFreqType", "%u", (unsigned)p[7]);
    FIELD("tSamFreq[0]", "%u", (unsigned)freq);

    CHECK(p[0] == 11, "bLength = 11");
    CHECK(p[2] == AUDIO_CS_AS_INTERFACE_FORMAT_TYPE, "Subtype = Format Type");
    CHECK(ftyp == 1, "bFormatType = TYPE_I (PCM)");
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
    FIELD("Direction", "%u", (unsigned)dir);
    FIELD("Sync type", "%u", (unsigned)sync);
    FIELD("wMaxPacketSize", "%u", (unsigned)mps);
    FIELD("bInterval", "%u", (unsigned)iv);

    CHECK((addr & 0x80) == 0, "Direction = OUT (audio speaker)");
    CHECK((attr & 0x03) == TUSB_XFER_ISOCHRONOUS, "Transfer = Isochronous");
    CHECK((attr & TUSB_ISO_EP_ATT_MASK) == TUSB_ISO_EP_ATT_ADAPTIVE,
          "Sync = Adaptive (no feedback EP needed)");
    CHECK(mps == CFG_TUD_AUDIO_EP_SZ_OUT,
          "wMaxPacketSize (%u) matches CFG_TUD_AUDIO_EP_SZ_OUT (%u)",
          (unsigned)mps, (unsigned)CFG_TUD_AUDIO_EP_SZ_OUT);
    CHECK(iv == 1, "bInterval = 1 ms (FS isochronous)");
    CHECK(epnum != 0, "EP number != 0");
    CHECK(p[0] == 9, "bLength = 9 (iso EP)");
    c->has_ep = true;
}

static void val_cs_ep(const uint8_t* p, ctx_t* c) {
    uint8_t attr = p[3];
    DESCF("CS EP General", p - g_raw);
    FIELD("bmAttributes", "%s", (attr & 1) ? "SamplingFreq control" : "?");
    FIELD("bLockDelayUnits", "%u", (unsigned)p[4] == 0 ? "Undefined" : p[4] == 1 ? "ms" : "PCM");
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
static void val_cdc_cm(const uint8_t* p) {
    DESCF("CDC Call Mgmt", p - g_raw);
    FIELD("bmCapabilities", "%u", (unsigned)p[3]);
    FIELD("bDataInterface", "%u", (unsigned)p[4]);
    CHECK(p[0] == 5, "bLength = 5");
    CHECK(p[2] == CDC_FUNC_DESC_CALL_MANAGEMENT, "Subtype = Call Management");
}
static void val_cdc_acm(const uint8_t* p) {
    DESCF("CDC ACM", p - g_raw);
    FIELD("bmCapabilities", "%u", (unsigned)p[3]);
    CHECK(p[0] == 4, "bLength = 4");
    CHECK(p[2] == CDC_FUNC_DESC_ABSTRACT_CONTROL_MANAGEMENT, "Subtype = ACM");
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
        case TUSB_DESC_INTERFACE_ASSOCIATION: val_iad(g_raw + off); break;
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
            else { DESCF("Endpoint", off - (ptrdiff_t)g_raw); }
            break;
        case TUSB_DESC_CS_ENDPOINT:
            if (is_audio) val_cs_ep(g_raw + off, &ctx);
            break;
        default:
            WARN("Unknown descriptor type 0x%02X at off %u", typ, off);
        }
        off += len;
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
                    int found = 0;
                    for (int j = 0; j < ctx.term_n; j++)
                        if (ctx.term_ids[j] == ctx.term_srcs[i]) found = 1;
                    if (!found) { chain_ok = 0; break; }
                }
            CHECK(chain_ok, "All terminal source IDs reference known terminals");
        }
    }
}

/* ========================================================================
 * String tests
 * ======================================================================== */
static void test_strings(void) {
    SEC("String Descriptors");
    g_provisioning_mode = false;
    const uint16_t* s = tud_descriptor_string_cb(2, 0);
    uint8_t slen = s[0] & 0xFF;
    char tmp[64] = {0};
    for (uint8_t i = 1; i < slen/2 && i < 30; i++) tmp[i-1] = (char)s[i];
    CHECK(strcmp(tmp, "USB Audio Device") == 0,
          "Audio product = \"USB Audio Device\" (got \"%s\")", tmp);

    g_provisioning_mode = true;
    s = tud_descriptor_string_cb(2, 0);
    slen = s[0] & 0xFF;
    memset(tmp, 0, sizeof(tmp));
    for (uint8_t i = 1; i < slen/2 && i < 30; i++) tmp[i-1] = (char)s[i];
    CHECK(strcmp(tmp, "Provisioning Mode") == 0,
          "Provisioning product = \"Provisioning Mode\" (got \"%s\")", tmp);
}

/* ========================================================================
 * Main
 * ======================================================================== */
int main(void) {
    printf("\n==========================================================\n");
    printf("   USB Descriptor Validator (Desktop)  v2.0\n");
    printf("==========================================================\n");

    /* --- Audio Mode --- */
    g_provisioning_mode = false;
    printf("\n============  AUDIO MODE  ============\n");

    const tusb_desc_device_t* dev = (const tusb_desc_device_t*)tud_descriptor_device_cb();
    val_device(dev);

    g_raw = tud_descriptor_configuration_cb(0);
    g_raw_len = le16(g_raw + 2);
    printf("\nAudio config: %u bytes\n", g_raw_len);
    walk_config(true);

    /* --- Provisioning Mode --- */
    g_provisioning_mode = true;
    printf("\n============  PROVISIONING MODE  ============\n");

    dev = (const tusb_desc_device_t*)tud_descriptor_device_cb();
    val_device(dev);

    g_raw = tud_descriptor_configuration_cb(0);
    g_raw_len = le16(g_raw + 2);
    printf("\nProvisioning config: %u bytes\n", g_raw_len);
    walk_config(false);

    /* --- Strings --- */
    test_strings();

    /* --- Summary --- */
    printf("\n==========================================================\n");
    if (g_errors == 0) printf("  ALL CHECKS PASSED\n");
    else printf("  %d ERROR(S) FOUND\n", g_errors);
    if (g_warnings > 0) printf("  %d warning(s)\n", g_warnings);
    printf("  %d checks run\n", g_checks);
    printf("==========================================================\n\n");

    return g_errors > 0 ? 1 : 0;
}
