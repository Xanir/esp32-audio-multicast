#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>

// Mock TinyUSB and ESP-IDF types/macros needed for compilation
#define CFG_TUD_ENDPOINT0_SIZE 64
#ifndef CFG_TUD_AUDIO_EP_SZ_OUT
#define CFG_TUD_AUDIO_EP_SZ_OUT 192
#endif
#define U16_TO_U8S_LE(n) (uint8_t)((n) & 0xFF), (uint8_t)(((n) >> 8) & 0xFF)
#define TU_BIT(n) (1UL << (n))

typedef struct {
    uint8_t bLength;
    uint8_t bDescriptorType;
    uint16_t bcdUSB;
    uint8_t bDeviceClass;
    uint8_t bDeviceSubClass;
    uint8_t bDeviceProtocol;
    uint8_t bMaxPacketSize0;
    uint16_t idVendor;
    uint16_t idProduct;
    uint16_t bcdDevice;
    uint8_t iManufacturer;
    uint8_t iProduct;
    uint8_t iSerialNumber;
    uint8_t bNumConfigurations;
} tusb_desc_device_t;

#define TUSB_DESC_DEVICE 0x01
#define TUSB_DESC_CONFIGURATION 0x02
#define TUSB_DESC_STRING 0x03
#define TUSB_DESC_INTERFACE 0x04
#define TUSB_DESC_ENDPOINT 0x05
#define TUSB_DESC_INTERFACE_ASSOCIATION 0x0B
#define TUSB_DESC_CS_INTERFACE 0x24
#define TUSB_DESC_CS_ENDPOINT 0x25

#define TUSB_CLASS_AUDIO 0x01
#define TUSB_CLASS_CDC 0x02
#define TUSB_CLASS_CDC_DATA 0x0A
#define TUSB_CLASS_MISC 0xEF
#define MISC_SUBCLASS_COMMON 0x02
#define MISC_PROTOCOL_IAD 0x01

#define TUSB_XFER_BULK 0x02
#define TUSB_XFER_INTERRUPT 0x03
#define TUSB_XFER_ISOCHRONOUS 0x01
#define TUSB_ISO_EP_ATT_ASYNCHRONOUS 0x04
#define TUSB_ISO_EP_ATT_ADAPTIVE     0x08

#define AUDIO_CS_AC_INTERFACE_HEADER 0x01
#define AUDIO_CS_AC_INTERFACE_INPUT_TERMINAL 0x02
#define AUDIO_CS_AC_INTERFACE_OUTPUT_TERMINAL 0x03
#define AUDIO_CS_AS_INTERFACE_AS_GENERAL 0x01
#define AUDIO_CS_AS_INTERFACE_FORMAT_TYPE 0x02
#define AUDIO_CS_EP_SUBTYPE_GENERAL 0x01
#define AUDIO_TERM_TYPE_USB_STREAMING 0x0101
#define AUDIO_TERM_TYPE_OUT_GENERIC_SPEAKER 0x0301

#define CDC_FUNC_DESC_HEADER 0x00
#define CDC_FUNC_DESC_CALL_MANAGEMENT 0x01
#define CDC_FUNC_DESC_ABSTRACT_CONTROL_MANAGEMENT 0x02
#define CDC_FUNC_DESC_UNION 0x06
#define CDC_COMM_SUBCLASS_ABSTRACT_CONTROL_MODEL 0x02
#define CDC_COMM_PROTOCOL_NONE 0x00

#define TUD_CONFIG_DESC_LEN 9
#define TUD_AUDIO_DESC_IAD_LEN 8
#define TUD_AUDIO_DESC_STD_AC_LEN 9
#define TUD_AUDIO_DESC_STD_AS_INT_LEN 9
#define TUD_CDC_DESC_LEN (8+9+5+5+4+5+7+9+7+7)

#define TUD_CONFIG_DESCRIPTOR(config_num, _itfcount, _stridx, _total_len, _attribute, _power_ma) \
  9, TUSB_DESC_CONFIGURATION, U16_TO_U8S_LE(_total_len), _itfcount, config_num, _stridx, TU_BIT(7) | _attribute, (_power_ma)/2

#define TUD_AUDIO_DESC_IAD(_firstitf, _nitfs, _stridx) \
  8, TUSB_DESC_INTERFACE_ASSOCIATION, _firstitf, _nitfs, TUSB_CLASS_AUDIO, 0x00, 0x00, _stridx

#define TUD_AUDIO_DESC_STD_AC(_itfnum, _nEPs, _stridx) \
  9, TUSB_DESC_INTERFACE, _itfnum, 0, _nEPs, TUSB_CLASS_AUDIO, 0x01, 0x00, _stridx

#define TUD_AUDIO_DESC_STD_AS_INT(_itfnum, _altset, _nEPs, _stridx) \
  9, TUSB_DESC_INTERFACE, _itfnum, _altset, _nEPs, TUSB_CLASS_AUDIO, 0x02, 0x00, _stridx

#define TUD_CDC_DESCRIPTOR(_itfnum, _stridx, _ep_notif, _ep_notif_size, _epout, _epin, _epsize) \
  8, TUSB_DESC_INTERFACE_ASSOCIATION, _itfnum, 2, TUSB_CLASS_CDC, CDC_COMM_SUBCLASS_ABSTRACT_CONTROL_MODEL, CDC_COMM_PROTOCOL_NONE, 0, \
  9, TUSB_DESC_INTERFACE, _itfnum, 0, 1, TUSB_CLASS_CDC, CDC_COMM_SUBCLASS_ABSTRACT_CONTROL_MODEL, CDC_COMM_PROTOCOL_NONE, _stridx, \
  5, TUSB_DESC_CS_INTERFACE, CDC_FUNC_DESC_HEADER, U16_TO_U8S_LE(0x0120), \
  5, TUSB_DESC_CS_INTERFACE, CDC_FUNC_DESC_CALL_MANAGEMENT, 0, (uint8_t)((_itfnum) + 1), \
  4, TUSB_DESC_CS_INTERFACE, CDC_FUNC_DESC_ABSTRACT_CONTROL_MANAGEMENT, 6, \
  5, TUSB_DESC_CS_INTERFACE, CDC_FUNC_DESC_UNION, _itfnum, (uint8_t)((_itfnum) + 1), \
  7, TUSB_DESC_ENDPOINT, _ep_notif, TUSB_XFER_INTERRUPT, U16_TO_U8S_LE(_ep_notif_size), 1, \
  9, TUSB_DESC_INTERFACE, (uint8_t)((_itfnum)+1), 0, 2, TUSB_CLASS_CDC_DATA, 0, 0, 0, \
  7, TUSB_DESC_ENDPOINT, _epout, TUSB_XFER_BULK, U16_TO_U8S_LE(_epsize), 0, \
  7, TUSB_DESC_ENDPOINT, _epin, TUSB_XFER_BULK, U16_TO_U8S_LE(_epsize), 0

// Include the source file directly for testing
// Redefine guards to prevent including real headers
#define _TUSB_H_
#define _TUSB_COMMON_H_
#define TUSB_AUDIO_H_
#define _TUSB_CDC_H__
#define TINYUSB_H

#include "../main/src/usb_descriptors.c"

// Implementation of TinyUSB callbacks for testing
uint8_t const * tud_descriptor_device_cb(void) {
    return (uint8_t const *)(g_provisioning_mode ? &desc_device_provisioning : &desc_device_audio);
}

uint8_t const * tud_descriptor_configuration_cb(uint8_t index) {
    (void)index;
    return g_provisioning_mode ? desc_configuration_provisioning : desc_configuration_audio;
}

// Minimal string descriptor implementation for testing
static uint16_t _desc_str[32];
uint16_t const* tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    (void) langid;
    char const** str_arr = g_provisioning_mode ? string_desc_arr_provisioning : string_desc_arr_audio;
    if (index == 0) {
        memcpy(&_desc_str[1], str_arr[0], 2);
        _desc_str[0] = (uint16_t)((TUSB_DESC_STRING << 8) | 4);
    } else {
        char const* str = str_arr[index];
        uint8_t len = (uint8_t)strlen(str);
        if (len > 30) len = 30;
        for (uint8_t i = 0; i < len; i++) _desc_str[1+i] = str[i];
        _desc_str[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2*len + 2));
    }
    return _desc_str;
}

void test_audio_mode() {
    printf("Testing Audio Mode (GPIO 18 HIGH)...\n");
    g_provisioning_mode = false;

    // Check Device Descriptor
    const tusb_desc_device_t* dev = (const tusb_desc_device_t*)tud_descriptor_device_cb();
    assert(dev->bDeviceClass == 0x00);
    assert(dev->idProduct == 0x4002);
    
    // Check Configuration Descriptor
    const uint8_t* config = tud_descriptor_configuration_cb(0);
    uint16_t total_len = config[2] | (config[3] << 8);
    assert(total_len == CONFIG_AUDIO_TOTAL_LEN);
    
    // Check that it's an Audio device (check the IAD at offset 9)
    assert(config[9+4] == TUSB_CLASS_AUDIO);

    printf("Audio Mode OK!\n");
}

void test_provisioning_mode() {
    printf("Testing Provisioning Mode (GPIO 18 LOW)...\n");
    g_provisioning_mode = true;

    // Check Device Descriptor
    const tusb_desc_device_t* dev = (const tusb_desc_device_t*)tud_descriptor_device_cb();
    assert(dev->bDeviceClass == TUSB_CLASS_MISC);
    assert(dev->idProduct == 0x4002);
    
    // Check Configuration Descriptor
    const uint8_t* config = tud_descriptor_configuration_cb(0);
    uint16_t total_len = config[2] | (config[3] << 8);
    assert(total_len == CONFIG_PROVISIONING_TOTAL_LEN);
    
    // Check that it's a CDC device (check the IAD at offset 9)
    assert(config[9+4] == TUSB_CLASS_CDC);

    printf("Provisioning Mode OK!\n");
}

void test_strings() {
    printf("Testing String Descriptors...\n");
    
    // Test Audio Strings
    g_provisioning_mode = false;
    const uint16_t* str2 = tud_descriptor_string_cb(2, 0);
    assert((str2[0] >> 8) == TUSB_DESC_STRING);
    // Index 2: "USB Audio Device"
    assert(str2[1] == 'U');
    
    // Test Provisioning Strings
    g_provisioning_mode = true;
    const uint16_t* str2_p = tud_descriptor_string_cb(2, 0);
    // Index 2: "Provisioning Mode"
    assert(str2_p[1] == 'P');

    printf("String Descriptors OK!\n");
}

int main() {
    printf("Starting USB Descriptor Desktop Tests...\n\n");
    
    test_audio_mode();
    test_provisioning_mode();
    test_strings();
    
    printf("\nAll tests passed successfully!\n");
    return 0;
}
