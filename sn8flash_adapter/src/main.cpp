#include <Arduino.h>
#include "USB.h"
#include "tusb.h"

// ============================================================
// Pin assignment
// ============================================================
//
// ESP32-S3 GPIO2 TX ----- series resistor -----+---- SWAT
//                                              |
// ESP32-S3 GPIO1 RX ---------------------------+
//
// ESP32-S3 GPIO3 ----- 100R ---- IRLZ34N Gate
//
// IRLZ34N:
//   Source -> ESP32 / Programmer GND
//   Drain  -> Sonix / Target GND
//
// RTS HIGH -> Gate LOW  -> MOSFET OFF -> Target reset
// RTS LOW  -> Gate HIGH -> MOSFET ON  -> Target running
//
// This directly matches the sn8flash defaults (RTS, not inverted).
//

static constexpr int PIN_SN8_TX = 2;
static constexpr int PIN_SN8_RX = 1;
static constexpr int PIN_RESET_GATE = 3;

static constexpr uint32_t DEFAULT_BAUD = 750000;

// ============================================================
// USB CDC + UART
// ============================================================

USBCDC USBSerial;
HardwareSerial SN8Serial(1);

// ============================================================
// Raw TinyUSB write
//
// USBSerial.write() can misbehave for some DTR states, so data going to the
// host is written through TinyUSB directly.
// ============================================================

static void usbWriteRaw(const uint8_t *data, size_t length)
{
    size_t offset = 0;

    while (offset < length)
    {

        uint32_t available = tud_cdc_n_write_available(0);

        if (available == 0)
        {
            tud_cdc_n_write_flush(0);
            taskYIELD();
            continue;
        }

        size_t chunk = length - offset;

        if (chunk > available)
        {
            chunk = available;
        }

        uint32_t written = tud_cdc_n_write(
            0,
            data + offset,
            chunk);

        offset += written;

        tud_cdc_n_write_flush(0);
    }
}

// ============================================================
// Reset control
// ============================================================

static void setTargetRunning(bool running)
{
    digitalWrite(
        PIN_RESET_GATE,
        running ? HIGH : LOW);
}

// ============================================================
// USB CDC Events
// ============================================================

static void usbCdcEvent(
    void *arg,
    esp_event_base_t eventBase,
    int32_t eventId,
    void *eventData)
{
    if (eventBase != ARDUINO_USB_CDC_EVENTS)
    {
        return;
    }

    auto *data =
        static_cast<arduino_usb_cdc_event_data_t *>(eventData);

    switch (eventId)
    {

        // ----------------------------------------------------
        // DTR / RTS
        // ----------------------------------------------------

    case ARDUINO_USB_CDC_LINE_STATE_EVENT:
    {
        // Use RTS with the native sn8flash polarity:
        //
        //   set_reset(true)  -> RTS HIGH -> target ground disconnected
        //   set_reset(false) -> RTS LOW  -> target ground connected

        setTargetRunning(!data->line_state.rts);

        break;
    }

        // ----------------------------------------------------
        // Follow the baud rate selected by the host.
        // ----------------------------------------------------

    case ARDUINO_USB_CDC_LINE_CODING_EVENT:
    {
        const uint32_t baud =
            data->line_coding.bit_rate;

        if (baud >= 300 && baud <= 5000000)
        {
            SN8Serial.updateBaudRate(baud);
        }

        break;
    }

    default:
        break;
    }
}

// ============================================================
// Setup
// ============================================================

void setup()
{
    // --------------------------------------------------------
    // MOSFET
    // --------------------------------------------------------

    // Start with target ground connected.
    digitalWrite(PIN_RESET_GATE, HIGH);
    pinMode(PIN_RESET_GATE, OUTPUT);

    // --------------------------------------------------------
    // UART
    // --------------------------------------------------------

    // Leave headroom because sn8flash sends the connection handshake as a
    // relatively large block.
    SN8Serial.setRxBufferSize(1024);

    SN8Serial.begin(
        DEFAULT_BAUD,
        SERIAL_8N1,
        PIN_SN8_RX,
        PIN_SN8_TX);

    // --------------------------------------------------------
    // USB
    // --------------------------------------------------------

    USBSerial.enableReboot(false);

    USBSerial.setRxBufferSize(1024);

    USB.manufacturerName("SN8Flash");
    USB.productName("SN8Flash ESP32-S3");
    USB.serialNumber("SN8FLASH01");

    USBSerial.onEvent(usbCdcEvent);

    USBSerial.begin();
    USB.begin();
}

// ============================================================
// Bridge
// ============================================================

void loop()
{
    uint8_t buffer[256];

    // --------------------------------------------------------
    // PC -> ESP -> UART TX -> SWAT
    // --------------------------------------------------------

    int usbAvailable = USBSerial.available();

    if (usbAvailable > 0)
    {

        size_t count = static_cast<size_t>(usbAvailable);

        if (count > sizeof(buffer))
        {
            count = sizeof(buffer);
        }

        size_t received =
            USBSerial.read(buffer, count);

        if (received > 0)
        {
            SN8Serial.write(buffer, received);
        }
    }

    // --------------------------------------------------------
    // SWAT -> UART RX -> ESP -> PC
    //
    // This stream contains both:
    //   1. the local TX echo
    //   2. the Sonix response
    //
    // and forwards both to the host.
    // --------------------------------------------------------

    int uartAvailable = SN8Serial.available();

    if (uartAvailable > 0)
    {

        size_t count =
            static_cast<size_t>(uartAvailable);

        if (count > sizeof(buffer))
        {
            count = sizeof(buffer);
        }

        size_t received =
            SN8Serial.read(buffer, count);

        if (received > 0)
        {
            usbWriteRaw(buffer, received);
        }
    }

    taskYIELD();
}
