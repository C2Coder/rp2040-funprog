// USB descriptors. The HID feature reports (IDs 0xaa-0xae) follow the funprog
// protocol used by minichlink, as in cnlohr/esp32s2-cookbook and cnlohr/rv003usb.
#include "tusb.h"

// Same VID/PID as the rv003usb funprog, so minichlink finds it without arguments.
#define USB_VID 0x1206
#define USB_PID 0x5D10

static const tusb_desc_device_t desc_device = {
	.bLength            = sizeof(tusb_desc_device_t),
	.bDescriptorType    = TUSB_DESC_DEVICE,
	.bcdUSB             = 0x0200,
	.bDeviceClass       = 0x00,
	.bDeviceSubClass    = 0x00,
	.bDeviceProtocol    = 0x00,
	.bMaxPacketSize0    = CFG_TUD_ENDPOINT0_SIZE,
	.idVendor           = USB_VID,
	.idProduct          = USB_PID,
	.bcdDevice          = 0x0100,
	.iManufacturer      = 0x01,
	.iProduct           = 0x02,
	.iSerialNumber      = 0x03,
	.bNumConfigurations = 0x01,
};

const uint8_t *tud_descriptor_device_cb(void)
{
	return (const uint8_t *)&desc_device;
}

#define FUNPROG_FEATURE(count, id) \
	HID_REPORT_COUNT ( count ), \
	HID_REPORT_ID    ( id ) \
	HID_USAGE        ( HID_USAGE_DESKTOP_POINTER ), \
	HID_FEATURE      ( HID_DATA | HID_VARIABLE | HID_ABSOLUTE )

static const uint8_t desc_hid_report[] = {
	HID_USAGE_PAGE_N ( 0xff00, 2 ),
	HID_USAGE        ( 0x00 ),
	HID_REPORT_SIZE  ( 8 ),
	HID_COLLECTION   ( HID_COLLECTION_APPLICATION ),
		FUNPROG_FEATURE( 7, 0xaa ),
		FUNPROG_FEATURE( 63, 0xab ),
		FUNPROG_FEATURE( 127, 0xac ),
		FUNPROG_FEATURE( 78, 0xad ),
		HID_REPORT_COUNT_N ( 263, 2 ),
		HID_REPORT_ID    ( 0xae )
		HID_USAGE        ( HID_USAGE_DESKTOP_POINTER ),
		HID_FEATURE      ( HID_DATA | HID_VARIABLE | HID_ABSOLUTE ),
	HID_COLLECTION_END
};

const uint8_t *tud_hid_descriptor_report_cb(uint8_t instance)
{
	(void)instance;
	return desc_hid_report;
}

#define EPNUM_HID 0x81
#define CONFIG_TOTAL_LEN (TUD_CONFIG_DESC_LEN + TUD_HID_DESC_LEN)

static const uint8_t desc_configuration[] = {
	TUD_CONFIG_DESCRIPTOR(1, 1, 0, CONFIG_TOTAL_LEN, 0x00, 100),
	TUD_HID_DESCRIPTOR(0, 0, HID_ITF_PROTOCOL_NONE, sizeof(desc_hid_report), EPNUM_HID, 64, 10),
};

const uint8_t *tud_descriptor_configuration_cb(uint8_t index)
{
	(void)index;
	return desc_configuration;
}

static const char *string_desc[] = {
	NULL,
	"c2coder",
	"RP2040 funprog",
	"RP2040-funprog",
};

static uint16_t desc_str[32];

const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t langid)
{
	(void)langid;
	uint8_t len;

	if (index == 0) {
		desc_str[1] = 0x0409;
		len = 1;
	} else {
		if (index >= sizeof(string_desc) / sizeof(string_desc[0])) return NULL;
		const char *s = string_desc[index];
		len = strlen(s);
		if (len > 31) len = 31;
		for (uint8_t i = 0; i < len; i++) desc_str[1 + i] = s[i];
	}

	desc_str[0] = (TUSB_DESC_STRING << 8) | (2 * len + 2);
	return desc_str;
}
