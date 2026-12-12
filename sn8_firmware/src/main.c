#include <stdint.h>

#include "sn8f5703a.h"

#ifndef HEATER_OUTPUT_ENABLED
#define HEATER_OUTPUT_ENABLED 0
#endif

#ifndef FLASH_WRITE_ENABLED
#define FLASH_WRITE_ENABLED 0
#endif

#ifndef ESP_EXECUTOR_MODE
#define ESP_EXECUTOR_MODE 0
#endif

#define LCD_FRAME_BYTES          26u
#define TM1729_WRITE_ADDRESS     0x7Cu
#define ADC_HUMIDITY_CHANNEL     0u
#define ADC_TEMPERATURE_CHANNEL  5u
#define SETTINGS_ADDRESS         0x1FC0u
#define SETTINGS_MARKER          0xAAu

#define STATE_STANDBY  2u
#define STATE_RUNNING  3u
#define STATE_FAULT    5u

#define FIELD_UNITS       0u
#define FIELD_TARGET      1u
#define FIELD_DURATION    2u
#define FIELD_MATERIAL    3u
#define FIELD_LED_MODE    4u
#define FIELD_NONE        5u

#define GLYPH_0      0x5Fu
#define GLYPH_1      0x06u
#define GLYPH_E      0x79u
#define GLYPH_R      0x60u
#define GLYPH_BLANK  0x00u

/* Timer0: 16 MHz / 12, reload F560 = approximately 2.04 ms. */
#define TIMER0_RELOAD_H 0xF5u
#define TIMER0_RELOAD_L 0x60u

#define FIELD_TIMEOUT_SECONDS       12u
#define BACKLIGHT_TIMEOUT_SECONDS   45u
#define TEMP_DISPLAY_STABLE_SAMPLES 5u
#define BUZZER_CARRIER_DIVIDER       4u
#define BUZZER_NORMAL_ON_TICKS       7u
#define BUZZER_FAULT_ON_TICKS       35u
#define BUZZER_GAP_TICKS            5u
#define BUZZER_NORMAL_PULSES        1u
#define BUZZER_FAULT_PULSES         6u

/* Standalone builds retain the direct 3.3 V software UART.  Executor builds
 * use a fixed-size, full-duplex SPI-like process image instead. */
#define LINK_SYNC_REQUEST   0xA5u
#define LINK_SYNC_RESPONSE  0x5Au
#if ESP_EXECUTOR_MODE
#define LINK_VERSION        3u
#define LINK_REQUEST_BYTES  32u
#define LINK_RESPONSE_BYTES 32u
#else
#define LINK_VERSION        1u
#define LINK_REQUEST_BYTES  8u
#define LINK_RESPONSE_BYTES 20u
#endif
#define LINK_BIT_TICKS      139u
#define LINK_HALF_BIT_TICKS 69u

#define LINK_CMD_STATUS       0u
#define LINK_CMD_START        1u
#define LINK_CMD_STOP         2u
#define LINK_CMD_SET_TARGET   3u
#define LINK_CMD_SET_DURATION 4u
#define LINK_CMD_SET_MATERIAL 5u
#define LINK_CMD_SET_LED      6u
#define LINK_CMD_SET_UNIT     7u
#define LINK_CMD_SET_CLOSE    8u

#if ESP_EXECUTOR_MODE
#define EXEC_LINK_TIMEOUT_100MS 15u
#define EXEC_COOLDOWN_SECONDS 60u
#define EXEC_OUTPUT_FLAG_FAN       0x01u
#define EXEC_OUTPUT_FLAG_BACKLIGHT 0x02u
#define EXEC_OUTPUT_FLAG_ACTIVE    0x04u
#define EXEC_CONTROL_CLEAR_FAULT   0x01u
#endif

static const __code uint16_t temperature_thresholds_c[61] = {
    3532, 3509, 3486, 3463, 3438, 3413, 3387, 3361, 3334, 3307,
    3279, 3250, 3221, 3191, 3161, 3130, 3099, 3068, 3036, 3003,
    2970, 2937, 2904, 2870, 2835, 2801, 2766, 2731, 2695, 2659,
    2623, 2587, 2551, 2515, 2478, 2441, 2405, 2368, 2331, 2294,
    2258, 2221, 2184, 2148, 2111, 2075, 2039, 2003, 1967, 1932,
    1896, 1861, 1826, 1792, 1757, 1723, 1690, 1656, 1623, 1591,
    1558
};

static const __code uint16_t humidity_thresholds[76] = {
    196, 218, 243, 270, 300, 332, 368, 408, 451, 498,
    550, 606, 666, 731, 802, 877, 957, 1042, 1131, 1226,
    1326, 1427, 1534, 1645, 1758, 1853, 1950, 2048, 2141, 2238,
    2334, 2429, 2522, 2612, 2702, 2773, 2844, 2913, 2979, 3043,
    3103, 3163, 3218, 3272, 3322, 3374, 3425, 3471, 3513, 3556,
    3593, 3628, 3664, 3693, 3724, 3747, 3768, 3788, 3807, 3826,
    3842, 3858, 3873, 3888, 3901, 3912, 3923, 3932, 3942, 3951,
    3959, 3967, 3974, 3982, 3988, 3995
};

static const __code uint8_t glyphs[37] = {
    0x5F, 0x06, 0x6B, 0x2F, 0x36, 0x3D, 0x7D, 0x07, 0x7F, 0x3F,
    0x77, 0x7C, 0x59, 0x6E, 0x79, 0x71, 0x5D, 0x76, 0x40, 0x0E,
    0x7A, 0x58, 0x65, 0x64, 0x6C, 0x73, 0x37, 0x60, 0x3D, 0x51,
    0x5E, 0x4C, 0x3A, 0x56, 0x3E, 0x29, 0x00
};

static const __code uint8_t material_glyphs[24] = {
    0x73, 0x58, 0x77, 0x00, /* PLA  */
    0x73, 0x79, 0x51, 0x5D, /* PETG */
    0x51, 0x73, 0x5E, 0x00, /* TPU  */
    0x77, 0x7F, 0x3D, 0x00, /* ABS  */
    0x73, 0x77, 0x00, 0x00, /* PA   */
    0x73, 0x59, 0x00, 0x00  /* PC   */
};

static const __code uint16_t led_bounce[16] = {
    0xFE7F, 0xFC3F, 0xF81F, 0xF00F, 0xE007, 0xC003, 0x8001, 0x0000,
    0x8001, 0xC003, 0xE007, 0xF00F, 0xF81F, 0xFC3F, 0xFE7F, 0xFFFF
};

static const __code uint8_t default_presets[6] = {50u, 50u, 55u, 55u, 65u, 65u};

static __xdata uint8_t lcd_frame[LCD_FRAME_BYTES];
static __xdata uint8_t presets[6];
static __xdata uint8_t link_request[LINK_REQUEST_BYTES];
static __xdata uint16_t raw_temperature_adc;
static __xdata uint16_t raw_humidity_adc;
#if ESP_EXECUTOR_MODE
static __xdata uint8_t executor_button_counts[4];
static __xdata uint16_t executor_led_word;
static __xdata uint16_t executor_uptime_seconds;
static volatile __xdata uint8_t link_response[LINK_RESPONSE_BYTES];
#endif

/* Keep the 32-byte ISP buffer in upper indirectly-addressed IRAM, away from globals. */
#if FLASH_WRITE_ENABLED
__idata __at (0x60) uint8_t isp_page_buffer[32];
#endif

static volatile __data uint8_t flag_10ms;
static volatile __data uint8_t flag_100ms;
static volatile __data uint8_t flag_1s;
static volatile __data uint8_t heater_phase;
static volatile __data uint8_t heater_duty;
static volatile __data uint8_t main_heartbeat;
static volatile __data uint8_t buzzer_envelope_ticks;
static volatile __data uint8_t buzzer_pulses_remaining;
static volatile __data uint8_t buzzer_carrier_enabled;
static volatile __data uint8_t buzzer_phase;
static volatile __data uint8_t blink_phase;

static __data uint8_t system_state;
static __data uint8_t selected_field;
static __data uint8_t unit_fahrenheit;
static __data uint8_t target_c;
static __data uint8_t duration_hours;
static __data uint8_t material_index;
static __data uint8_t led_mode;
static __data uint8_t close_mode;
static __data uint8_t time_hours;
static __data uint8_t time_minutes;
static __data uint8_t time_seconds;
static __data uint8_t measured_c;
static __data uint8_t humidity_rh;
static __data uint8_t sensor_humidity_rh;
static __data uint8_t sensor_valid;
static __data uint8_t sensor_bad_count;
static __data uint8_t fault_code;
static __data uint8_t settings_dirty_seconds;
static __data uint8_t display_sleep;
static __data uint8_t power_tap_pending;
static __data uint8_t power_tap_window_100ms;
static __data uint8_t led_step;
static __data uint8_t led_update_divider;
static __data uint8_t ui_inactivity_seconds;
static __data uint8_t target_reached;
static __data uint8_t heat_elapsed_seconds;
static __data uint8_t heat_start_temperature;
static __xdata int16_t pid_integral;
static __xdata int16_t pid_integral_term;
static __xdata int16_t pid_derivative_term;
static __xdata int16_t pid_previous_error;
static __xdata uint16_t filtered_temperature_adc;
static __xdata uint8_t temperature_filter_ready;
static __xdata uint8_t displayed_c;
static __xdata uint8_t display_candidate_c;
static __xdata uint8_t display_candidate_samples;
static __data uint8_t pid_divider;
#if ESP_EXECUTOR_MODE
static volatile __data uint8_t executor_link_age_100ms;
static volatile __data uint8_t executor_frame_ready;
static volatile __data uint8_t executor_frame_aborts;
static __data uint8_t executor_crc_errors;
static __data uint8_t executor_output_flags;
static __data uint8_t executor_target_c;
static __data uint8_t executor_cooldown_seconds;
static __data uint8_t executor_button_raw;
static __data uint8_t executor_last_sequence;
static __data uint8_t executor_last_result;
static __data uint8_t executor_last_beep_event;
static __data uint8_t executor_last_control_event;
#endif

static void watchdog_kick(void)
{
    WDTR = 0x5Au;
}

/* Called before SDCC initializes C variables: establish safe physical levels first. */
unsigned char __sdcc_external_startup(void)
{
    CKCON = 0x70u;
    CLKSEL = 0x06u;
    CLKCMD = 0x69u;
    CKCON = 0x11u;

    IEN0 = 0x00u;
    IEN2 = 0x00u;

    P0 = 0x8Cu;
#if ESP_EXECUTOR_MODE
    P1 = 0xFBu; /* MISO low before C initialization; all input latches remain high. */
#else
    P1 = 0xFFu;
#endif
    P2 = 0xF3u; /* heater off, fan/backlight initially off */

#if ESP_EXECUTOR_MODE
    /* P0.2 CS and P0.3 CLK are inputs; the other P0 pins keep stock roles. */
    P0M = 0xF3u;
#else
    P0M = 0xFFu;
#endif
#if ESP_EXECUTOR_MODE
    P0UR = 0xF7u; /* Keep only the CS pull-up; CLK has no pull-up/back-power path. */
#else
    P0UR = 0xFFu;
#endif
    P1M = 0x05u;
    /* P1.2 idles high as UART TX / SPI MISO. P1.7 is a digital input with a
     * pull-up, so direct wiring remains safe while the ESP boots or does OTA. */
#if ESP_EXECUTOR_MODE
    P1UR = 0x7Fu; /* MOSI has no pull-up; MISO is actively held low while idle. */
#else
    P1UR = 0xFFu;
#endif
    P1CON = 0x00u;
    P2M = 0x1Cu;
    P2UR = 0x1Eu;
    P2CON = 0x21u;

    HEATER_N = 1;
    FAN = 0;
    BACKLIGHT = 0;
    BUZZER = 0;
    RH_ENABLE = 0;
    watchdog_kick();
    return 0;
}

static void bus_delay(void)
{
    __asm
        nop
        nop
        nop
    __endasm;
}

#if !ESP_EXECUTOR_MODE
static void link_timer_start_period(uint8_t ticks)
{
    TR1 = 0;
    TF1 = 0;
    TMOD = (TMOD & 0x0Fu) | 0x20u; /* Timer 1 mode 2, fcpu/12. */
    TH1 = (uint8_t)(0u - ticks);
    TL1 = (uint8_t)(0u - ticks);
    TR1 = 1;
}

static void link_timer_next_period(void)
{
    while (!TF1) { }
    TF1 = 0;
}

static uint8_t link_wait_for_start(void)
{
    /* A full 16-bit Timer-1 interval is about 49 ms. The ESP32 inserts a
     * deliberate gap between request bytes, so this is a generous timeout. */
    TR1 = 0;
    TF1 = 0;
    TMOD = (TMOD & 0x0Fu) | 0x10u; /* Timer 1 mode 1, fcpu/12. */
    TH1 = 0x00u;
    TL1 = 0x00u;
    TR1 = 1;
    while (ESP_LINK_RX && !TF1) watchdog_kick();
    TR1 = 0;
    if (TF1) {
        TF1 = 0;
        return 0u;
    }
    return 1u;
}

static uint8_t link_read_byte(uint8_t *value)
{
    uint8_t i;
    uint8_t result = 0u;
    uint8_t interrupts_were_enabled = EA;

    EA = 0;
    link_timer_start_period(LINK_HALF_BIT_TICKS);
    link_timer_next_period();
    if (ESP_LINK_RX) {
        TR1 = 0;
        EA = interrupts_were_enabled;
        return 0u;
    }
    link_timer_start_period(LINK_BIT_TICKS);
    for (i = 0u; i < 8u; ++i) {
        link_timer_next_period();
        if (ESP_LINK_RX) result |= (uint8_t)(1u << i);
    }
    link_timer_next_period();
    TR1 = 0;
    if (!ESP_LINK_RX) {
        EA = interrupts_were_enabled;
        return 0u;
    }
    EA = interrupts_were_enabled;
    *value = result;
    return 1u;
}

static void link_write_byte(uint8_t value)
{
    uint8_t i;
    uint8_t interrupts_were_enabled = EA;

    EA = 0;
    ESP_LINK_TX = 0;
    link_timer_start_period(LINK_BIT_TICKS);
    link_timer_next_period();
    for (i = 0u; i < 8u; ++i) {
        ESP_LINK_TX = value & 0x01u;
        value >>= 1;
        link_timer_next_period();
    }
    ESP_LINK_TX = 1;
    link_timer_next_period();
    TR1 = 0;
    EA = interrupts_were_enabled;
}

static void link_write_checked(uint8_t value, uint8_t *checksum)
{
    link_write_byte(value);
    *checksum ^= value;
}
#endif

static void tm1729_start(void)
{
    TM1729_SDA = 1;
    TM1729_SCL = 1;
    bus_delay();
    TM1729_SDA = 0;
    bus_delay();
    TM1729_SCL = 0;
}

static void tm1729_stop(void)
{
    TM1729_SCL = 1;
    bus_delay();
    TM1729_SDA = 0;
    bus_delay();
    TM1729_SDA = 1;
    bus_delay();
    TM1729_SDA = 0;
    TM1729_SCL = 0;
}

static void tm1729_write_byte(uint8_t value)
{
    uint8_t count;
    for (count = 0u; count < 8u; ++count) {
        TM1729_SCL = 0;
        TM1729_SDA = (value & 0x80u) ? 1 : 0;
        TM1729_SCL = 1;
        value <<= 1;
    }
    TM1729_SCL = 0;
    TM1729_SDA = 0;
    bus_delay();
    TM1729_SCL = 1;
    bus_delay();
    TM1729_SCL = 0;
}

static void tm1729_address(void)
{
    tm1729_start();
    tm1729_write_byte(TM1729_WRITE_ADDRESS);
}

static void tm1729_init(void)
{
    static const __code uint8_t commands[5] = {0xEA, 0xA2, 0xF0, 0xFC, 0xC8};
    uint8_t i;
    tm1729_stop();
    tm1729_address();
    for (i = 0u; i < 5u; ++i) tm1729_write_byte(commands[i]);
    tm1729_stop();
}

static void tm1729_write_frame(void)
{
    uint8_t i;
    tm1729_address();
    tm1729_write_byte(0u);
    for (i = 0u; i < LCD_FRAME_BYTES; ++i) tm1729_write_byte(lcd_frame[i]);
    tm1729_stop();
}

static void hc595_write(uint16_t word)
{
    uint8_t count;
    HC595_LATCH = 0;
    for (count = 0u; count < 16u; ++count) {
        HC595_CLOCK = 0;
        HC595_DATA = (word & 0x8000u) ? 1 : 0;
        HC595_CLOCK = 1;
        word <<= 1;
    }
    HC595_LATCH = 0;
    HC595_LATCH = 1;
}

static void adc_init(void)
{
    ADM = ADM_ADENB | ADC_TEMPERATURE_CHANNEL;
    ADR = 0x40u;
    VREFH = 0x03u;
}

static uint16_t adc_convert(uint8_t channel)
{
    uint16_t result;
    ADM = (ADM & 0xF0u) | channel;
    ADM |= ADM_ADS;
    while ((ADM & ADM_EOC) == 0u) {
        watchdog_kick();
    }
    ADM &= (uint8_t)~ADM_EOC;
    result = ((uint16_t)ADB << 4);
    result |= (uint16_t)(ADR & 0x0Fu);
    return result;
}

static uint16_t adc_trimmed_mean(uint8_t channel)
{
    uint8_t i;
    uint16_t sample;
    uint16_t sum = 0u;
    uint16_t minimum = 0xFFFFu;
    uint16_t maximum = 0u;
    for (i = 0u; i < 5u; ++i) {
        sample = adc_convert(channel);
        sum += sample;
        if (sample < minimum) minimum = sample;
        if (sample > maximum) maximum = sample;
    }
    return (sum - minimum - maximum) / 3u;
}

static uint8_t temperature_from_adc(uint16_t raw)
{
    uint8_t i;
    uint16_t cold;
    if (raw >= 3532u) {
        cold = 229u - ((raw * 9u) / 152u);
        return (cold > 20u) ? 20u : (uint8_t)cold;
    }
    for (i = 0u; i < 61u; ++i) {
        if (raw > temperature_thresholds_c[i]) return (uint8_t)(20u + i);
    }
    return 80u;
}

static uint8_t humidity_from_adc(uint16_t raw, uint8_t temperature)
{
    uint8_t i;
    int16_t value;
    if (temperature < 15u) return 66u;
    if (temperature >= 76u) return 12u;
    for (i = 0u; i < 76u; ++i) {
        if (raw <= humidity_thresholds[i]) break;
    }
    /* The stock lookup intentionally retains the previous value above its table. */
    if (i >= 76u) return humidity_rh;
    value = (int16_t)(30u + i);
    if (temperature < 25u) value += ((25 - temperature) * 4u) / 10u;
    else value -= ((temperature - 25u) * 4u) / 10u;
    if (value < 0) value = 0;
    if (value > 99) value = 99;
    return (uint8_t)value;
}

static uint8_t display_temperature(uint8_t celsius)
{
    if (!unit_fahrenheit) return celsius;
    return (uint8_t)(((uint16_t)celsius * 9u) / 5u + 32u);
}

static void frame_clear(void)
{
    uint8_t i;
    for (i = 0u; i < LCD_FRAME_BYTES; ++i) lcd_frame[i] = 0u;
}

static void frame_put_two(uint8_t ones_index, uint8_t value)
{
    lcd_frame[ones_index] = glyphs[value % 10u];
    lcd_frame[ones_index + 1u] = glyphs[(value / 10u) % 10u];
}

/* The TM1729 time fields are tens-first; temperature and RH are ones-first. */
static void frame_put_time_pair(uint8_t tens_index, uint8_t value)
{
    lcd_frame[tens_index] = glyphs[(value / 10u) % 10u];
    lcd_frame[tens_index + 1u] = glyphs[value % 10u];
}

static void frame_put_three(uint8_t ones_index, uint8_t value)
{
    frame_put_two(ones_index, value);
    lcd_frame[ones_index + 2u] = (value >= 100u) ? glyphs[value / 100u] : GLYPH_BLANK;
}

static void compose_frame(void)
{
    uint8_t i;
    uint8_t base;
    uint8_t shown;

    frame_clear();

    /* Stock state 2 is the appliance-off state: only the touch Start icon remains. */
    if (system_state == STATE_STANDBY && display_sleep) {
        lcd_frame[10] = 0x04u;
        return;
    }

    if (close_mode) {
        lcd_frame[0] = 0x59u;
        lcd_frame[1] = 0x58u;
        lcd_frame[2] = 0x5Fu;
        lcd_frame[3] = 0x3Du;
        lcd_frame[4] = 0x79u;
    } else {
        frame_put_time_pair(0u, time_hours);
        frame_put_time_pair(2u, time_minutes);
        frame_put_time_pair(4u, time_seconds);
        lcd_frame[2] |= 0x80u;
        lcd_frame[3] |= 0x80u;
        lcd_frame[4] |= 0x80u;
        lcd_frame[5] |= 0x80u;
    }

    base = material_index * 4u;
    for (i = 0u; i < 4u; ++i) lcd_frame[6u + i] = material_glyphs[base + i];

    /* Four capacitive-control icons are visible throughout the active UI. */
    lcd_frame[0] |= 0x80u;
    lcd_frame[6] |= 0x80u;
    lcd_frame[7] |= 0x80u;
    lcd_frame[10] |= 0x0Cu;

    frame_put_two(11u, humidity_rh);
    lcd_frame[10] |= 0x30u;

    shown = display_temperature(target_c);
    frame_put_three(13u, shown);

    if (system_state == STATE_FAULT) {
        lcd_frame[18] = 0x80u | GLYPH_E;
        lcd_frame[17] = GLYPH_R;
        lcd_frame[16] = fault_code ? glyphs[fault_code] : GLYPH_1;
    } else {
        shown = display_temperature(displayed_c);
        frame_put_three(16u, shown);
        lcd_frame[18] |= 0x80u;
    }

    if (unit_fahrenheit) lcd_frame[11] |= 0x80u;
    else lcd_frame[12] |= 0x80u;

    /* The five field markers remain solid except for the selected blinking field. */
    lcd_frame[17] |= 0x80u;
    lcd_frame[16] |= 0x80u;
    lcd_frame[15] |= 0x80u;
    lcd_frame[14] |= 0x80u;
    lcd_frame[13] |= 0x80u;
    if (selected_field != FIELD_NONE && blink_phase) {
        if (selected_field == FIELD_UNITS) lcd_frame[17] &= 0x7Fu;
        else if (selected_field == FIELD_TARGET) lcd_frame[16] &= 0x7Fu;
        else if (selected_field == FIELD_DURATION) lcd_frame[15] &= 0x7Fu;
        else if (selected_field == FIELD_MATERIAL) lcd_frame[14] &= 0x7Fu;
        else lcd_frame[13] &= 0x7Fu;
    }

    if (led_mode == 1u) lcd_frame[8] |= 0x80u;
    else if (led_mode == 2u) lcd_frame[9] |= 0x80u;
}

/* A normal process-image beep begins immediately after its SPI frame.  Keep it
 * inside the approximately 17 ms between frames so Timer2 is never interrupted
 * by the next software-SPI transaction.  Repeated fault bursts stay long. */
static void beep(uint8_t pulse_count)
{
    buzzer_pulses_remaining = pulse_count;
    buzzer_carrier_enabled = 1u;
    buzzer_envelope_ticks = (pulse_count == BUZZER_NORMAL_PULSES) ?
                            BUZZER_NORMAL_ON_TICKS : BUZZER_FAULT_ON_TICKS;
    buzzer_phase = 0u;
}

static void force_outputs_safe(void)
{
    heater_duty = 0u;
    HEATER_N = 1;
    FAN = 0;
}

static void enter_fault(uint8_t code)
{
    system_state = STATE_FAULT;
    fault_code = code;
    force_outputs_safe();
    BACKLIGHT = 1;
    beep(BUZZER_FAULT_PULSES);
}

static void begin_run(void)
{
    if (!sensor_valid) {
        enter_fault(1u);
        return;
    }
    system_state = STATE_RUNNING;
    time_hours = duration_hours;
    time_minutes = 0u;
    time_seconds = 0u;
    heat_elapsed_seconds = 0u;
    heat_start_temperature = measured_c;
    pid_integral = 0;
    pid_integral_term = 0;
    pid_derivative_term = 0;
    pid_previous_error = 0;
    pid_divider = 0u;
    selected_field = FIELD_NONE;
    ui_inactivity_seconds = 0u;
    target_reached = 0u;
    display_sleep = 0u;
    FAN = 1;
    BACKLIGHT = 1;
    beep(BUZZER_NORMAL_PULSES);
}

static void stop_run(void)
{
    system_state = STATE_STANDBY;
    force_outputs_safe();
    BACKLIGHT = 0;
    hc595_write(0xFFFFu);
    display_sleep = 1u;
    ui_inactivity_seconds = 0u;
    selected_field = FIELD_NONE;
    target_reached = 0u;
    time_hours = duration_hours;
    time_minutes = 0u;
    time_seconds = 0u;
    beep(BUZZER_NORMAL_PULSES);
}

static void finish_run(void)
{
    system_state = STATE_STANDBY;
    force_outputs_safe();
    BACKLIGHT = 0;
    hc595_write(0xFFFFu);
    display_sleep = 1u;
    ui_inactivity_seconds = 0u;
    selected_field = FIELD_NONE;
    target_reached = 0u;
    time_hours = 0u;
    time_minutes = 0u;
    time_seconds = 0u;
}

static void mark_settings_changed(void)
{
    settings_dirty_seconds = 1u;
    target_c = presets[material_index];
}

static void edit_up(void)
{
    if (selected_field == FIELD_UNITS) unit_fahrenheit ^= 1u;
    else if (selected_field == FIELD_TARGET) {
        if (presets[material_index] < 70u) ++presets[material_index];
    } else if (selected_field == FIELD_DURATION) {
        if (close_mode) { close_mode = 0u; duration_hours = 0u; }
        else if (duration_hours < 99u) ++duration_hours;
        else close_mode = 1u;
        time_hours = duration_hours;
        time_minutes = 0u;
        time_seconds = 0u;
    } else if (selected_field == FIELD_MATERIAL) {
        material_index = (material_index >= 5u) ? 0u : material_index + 1u;
    } else {
        led_mode = (led_mode >= 2u) ? 0u : led_mode + 1u;
    }
    mark_settings_changed();
}

static void edit_down(void)
{
    if (selected_field == FIELD_UNITS) unit_fahrenheit ^= 1u;
    else if (selected_field == FIELD_TARGET) {
        if (presets[material_index] > 35u) --presets[material_index];
    } else if (selected_field == FIELD_DURATION) {
        if (close_mode) { close_mode = 0u; duration_hours = 99u; }
        else if (duration_hours > 0u) --duration_hours;
        else close_mode = 1u;
        time_hours = duration_hours;
        time_minutes = 0u;
        time_seconds = 0u;
    } else if (selected_field == FIELD_MATERIAL) {
        material_index = (material_index == 0u) ? 5u : material_index - 1u;
    } else {
        led_mode = (led_mode == 0u) ? 2u : led_mode - 1u;
    }
    mark_settings_changed();
}

static void handle_button_event(uint8_t event)
{
    ui_inactivity_seconds = 0u;
    if (system_state == STATE_RUNNING || system_state == STATE_FAULT) BACKLIGHT = 1;

    if (system_state == STATE_FAULT) {
        if (event != 0u && sensor_valid && measured_c < 75u) stop_run();
        return;
    }
    if (event == 1u) {
        /* The stock appliance UI requires two Start/Stop releases about 200 ms apart. */
        if (!power_tap_pending) {
            power_tap_pending = 1u;
            power_tap_window_100ms = 8u;
            beep(BUZZER_NORMAL_PULSES);
            return;
        }
        power_tap_pending = 0u;
        power_tap_window_100ms = 0u;
        if (system_state == STATE_RUNNING) stop_run();
        else begin_run();
    } else if (system_state == STATE_RUNNING) {
        power_tap_pending = 0u;
        power_tap_window_100ms = 0u;
        if ((event == 2u || event == 4u) && selected_field == FIELD_NONE) {
            selected_field = FIELD_TARGET;
        }
        else if (event == 2u) edit_down();
        else if (event == 3u) {
            /* User-preferred first visible option: PV/unit, then SV, time, material, LED. */
            if (selected_field == FIELD_NONE) selected_field = FIELD_UNITS;
            else selected_field = (selected_field >= FIELD_LED_MODE) ? FIELD_UNITS : selected_field + 1u;
        }
        else if (event == 4u) edit_up();
        beep(BUZZER_NORMAL_PULSES);
    }
}

#if ESP_EXECUTOR_MODE
static uint8_t link_crc8(const volatile __xdata uint8_t *data, uint8_t length)
{
    uint8_t crc = 0u;
    uint8_t byte_index;
    uint8_t bit_index;
    for (byte_index = 0u; byte_index < length; ++byte_index) {
        crc ^= data[byte_index];
        for (bit_index = 0u; bit_index < 8u; ++bit_index) {
            crc = (crc & 0x80u) ? (uint8_t)((crc << 1) ^ 0x07u) : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

/* Mode 0, MSB first.  INT1 starts every transaction on falling CS.  Every
 * clock wait is bounded: a broken master can never trap the MCU in this ISR
 * and bypass the local heater gate indefinitely. */
void spi_cs_isr(void) __interrupt(2)
{
    uint8_t byte_index;
    uint8_t bit_mask;
    uint8_t tx_byte;
    uint8_t rx_byte;
    uint8_t guard;

    EX1 = 0;
    if (SPI_CS || executor_frame_ready) goto frame_abort;

    for (byte_index = 0u; byte_index < LINK_REQUEST_BYTES; ++byte_index) {
        tx_byte = link_response[byte_index];
        rx_byte = 0u;
        for (bit_mask = 0x80u; bit_mask; bit_mask >>= 1) {
            ESP_LINK_TX = (tx_byte & bit_mask) ? 1 : 0;
            guard = 255u;
            while (!SPI_CLOCK) {
                if (SPI_CS || !--guard) goto frame_abort;
            }
            rx_byte <<= 1;
            if (ESP_LINK_RX) rx_byte |= 0x01u;
            guard = 255u;
            while (SPI_CLOCK) {
                if (SPI_CS || !--guard) goto frame_abort;
            }
        }
        link_request[byte_index] = rx_byte;
    }
    ESP_LINK_TX = 0;
    executor_frame_ready = 1u;
    return; /* EX1 stays disabled until main validates and consumes the frame. */

frame_abort:
    ESP_LINK_TX = 0;
    heater_duty = 0u;
    HEATER_N = 1;
    ++executor_frame_aborts;
    IE1 = 0;
    EX1 = 1;
}

static uint8_t link_apply_process_image(void)
{
    uint8_t output_flags = link_request[5];
    uint8_t ui_flags = link_request[16];
    uint8_t control_flags = link_request[21];
    uint8_t result = 0u;

    if ((output_flags & 0xF8u) || (ui_flags & 0xF0u) ||
        (control_flags & 0xFEu) || link_request[8] < 35u ||
        link_request[8] > 70u || link_request[11] < 35u ||
        link_request[11] > 70u || link_request[15] > 5u ||
        link_request[17] > FIELD_NONE || link_request[19] > 6u ||
        link_request[22] > 2u) return 2u;

    /* Only a complete, versioned, range-checked and CRC-checked process image
     * renews the independent SN8 heater heartbeat. */
    executor_link_age_100ms = 0u;
    executor_last_sequence = link_request[2];
    executor_output_flags = output_flags;
    executor_target_c = link_request[8];
    executor_led_word = (uint16_t)link_request[6] | ((uint16_t)link_request[7] << 8);

    displayed_c = link_request[9];
    humidity_rh = link_request[10];
    target_c = link_request[11];
    time_hours = link_request[12];
    time_minutes = link_request[13];
    time_seconds = link_request[14];
    material_index = link_request[15];
    unit_fahrenheit = (ui_flags & 0x01u) ? 1u : 0u;
    close_mode = (ui_flags & 0x02u) ? 1u : 0u;
    display_sleep = (ui_flags & 0x04u) ? 1u : 0u;
    target_reached = (ui_flags & 0x08u) ? 1u : 0u;
    selected_field = link_request[17];
    led_mode = link_request[22];
    BACKLIGHT = (output_flags & EXEC_OUTPUT_FLAG_BACKLIGHT) ? 1 : 0;

    if (link_request[18] != executor_last_beep_event) {
        executor_last_beep_event = link_request[18];
        if (link_request[19]) beep(link_request[19]);
    }
    if (link_request[20] != executor_last_control_event) {
        executor_last_control_event = link_request[20];
        if (control_flags & EXEC_CONTROL_CLEAR_FAULT) {
            if (!sensor_valid || measured_c >= 75u) result = 4u;
            else {
                fault_code = 0u;
                system_state = STATE_STANDBY;
                heater_duty = 0u;
                HEATER_N = 1;
                FAN = 0;
            }
        }
    }

    if (!(output_flags & EXEC_OUTPUT_FLAG_ACTIVE)) {
        heater_duty = 0u;
        HEATER_N = 1;
        FAN = (output_flags & EXEC_OUTPUT_FLAG_FAN) ? 1 : 0;
        if (system_state != STATE_FAULT) system_state = STATE_STANDBY;
    } else if (system_state == STATE_FAULT || !sensor_valid || measured_c >= 80u ||
               measured_c >= (uint8_t)(executor_target_c + 10u)) {
        heater_duty = 0u;
        HEATER_N = 1;
        FAN = 1;
        result = 4u;
    } else {
        system_state = STATE_RUNNING;
        FAN = (output_flags & EXEC_OUTPUT_FLAG_FAN) ? 1 : 0;
        heater_duty = FAN ? link_request[4] : 0u;
        if (heater_duty) executor_cooldown_seconds = EXEC_COOLDOWN_SECONDS;
    }

    if (system_state != STATE_FAULT) hc595_write(executor_led_word);
    return result;
}

static void link_prepare_response(void)
{
    uint8_t flags = 0x40u;

    if (sensor_valid) flags |= 0x01u;
    if (system_state == STATE_FAULT) flags |= 0x02u;
    if (FAN) flags |= 0x04u;
    if (BACKLIGHT) flags |= 0x08u;
    if (heater_duty) flags |= 0x10u;
    if (executor_link_age_100ms < EXEC_LINK_TIMEOUT_100MS) flags |= 0x20u;

    link_response[0] = LINK_SYNC_RESPONSE;
    link_response[1] = LINK_VERSION;
    link_response[2] = executor_last_sequence;
    link_response[3] = system_state;
    link_response[4] = flags;
    link_response[5] = (uint8_t)raw_temperature_adc;
    link_response[6] = (uint8_t)(raw_temperature_adc >> 8);
    link_response[7] = (uint8_t)raw_humidity_adc;
    link_response[8] = (uint8_t)(raw_humidity_adc >> 8);
    link_response[9] = measured_c;
    link_response[10] = sensor_humidity_rh;
    link_response[11] = heater_duty;
    link_response[12] = fault_code;
    link_response[13] = executor_link_age_100ms;
    link_response[14] = executor_button_raw;
    link_response[15] = executor_button_counts[0];
    link_response[16] = executor_button_counts[1];
    link_response[17] = executor_button_counts[2];
    link_response[18] = executor_button_counts[3];
    link_response[19] = executor_output_flags;
    link_response[20] = (uint8_t)executor_led_word;
    link_response[21] = (uint8_t)(executor_led_word >> 8);
    link_response[22] = (uint8_t)executor_uptime_seconds;
    link_response[23] = (uint8_t)(executor_uptime_seconds >> 8);
    link_response[24] = executor_target_c;
    link_response[25] = displayed_c;
    link_response[26] = display_sleep;
    link_response[27] = selected_field;
    link_response[28] = executor_last_result;
    link_response[29] = executor_crc_errors;
    link_response[30] = executor_frame_aborts;
    link_response[31] = link_crc8(link_response, LINK_RESPONSE_BYTES - 1u);
}

static void spi_link_init(void)
{
    EX1 = 0;
    ESP_LINK_TX = 0;
    executor_frame_ready = 0u;
    /* Explicit falling-edge INT1 selection for active-low CS. */
    PEDGE = (PEDGE & 0xF3u) | 0x08u;
    link_prepare_response();
    IE1 = 0;
    EX1 = 1;
}
#else
static uint8_t link_apply_command(uint8_t command, uint8_t value)
{
    ui_inactivity_seconds = 0u;
    if (system_state == STATE_RUNNING || system_state == STATE_FAULT) BACKLIGHT = 1;

    if (command == LINK_CMD_STATUS) return 0u;
    if (command == LINK_CMD_START) {
        if (system_state != STATE_RUNNING) begin_run();
        return 0u;
    }
    if (command == LINK_CMD_STOP) {
        if (system_state != STATE_STANDBY) stop_run();
        return 0u;
    }
    if (command == LINK_CMD_SET_TARGET) {
        if (value < 35u || value > 70u) return 2u;
        presets[material_index] = value;
        mark_settings_changed();
        return 0u;
    }
    if (command == LINK_CMD_SET_DURATION) {
        if (value > 99u) return 2u;
        close_mode = 0u;
        duration_hours = value;
        if (system_state != STATE_RUNNING) {
            time_hours = value;
            time_minutes = 0u;
            time_seconds = 0u;
        }
        mark_settings_changed();
        return 0u;
    }
    if (command == LINK_CMD_SET_MATERIAL) {
        if (value > 5u) return 2u;
        material_index = value;
        mark_settings_changed();
        return 0u;
    }
    if (command == LINK_CMD_SET_LED) {
        if (value > 2u) return 2u;
        led_mode = value;
        mark_settings_changed();
        return 0u;
    }
    if (command == LINK_CMD_SET_UNIT) {
        if (value > 1u) return 2u;
        unit_fahrenheit = value;
        mark_settings_changed();
        return 0u;
    }
    if (command == LINK_CMD_SET_CLOSE) {
        if (value > 1u) return 2u;
        close_mode = value;
        if (!close_mode && system_state != STATE_RUNNING) {
            time_hours = duration_hours;
            time_minutes = 0u;
            time_seconds = 0u;
        }
        mark_settings_changed();
        return 0u;
    }
    return 1u;
}

static void link_send_status(uint8_t sequence, uint8_t result)
{
    uint8_t checksum = 0u;
    uint8_t flags = 0u;

    if (sensor_valid) flags |= 0x01u;
    if (system_state == STATE_RUNNING) flags |= 0x02u;
    if (system_state == STATE_FAULT) flags |= 0x04u;
    if (unit_fahrenheit) flags |= 0x08u;
    if (close_mode) flags |= 0x10u;
    if (target_reached) flags |= 0x20u;
    if (BACKLIGHT) flags |= 0x40u;
    if (FAN) flags |= 0x80u;

    link_write_checked(LINK_SYNC_RESPONSE, &checksum);
    link_write_checked(LINK_VERSION, &checksum);
    link_write_checked(sequence, &checksum);
    link_write_checked(system_state, &checksum);
    link_write_checked(flags, &checksum);
    link_write_checked(measured_c, &checksum);
    link_write_checked(displayed_c, &checksum);
    link_write_checked(humidity_rh, &checksum);
    link_write_checked(target_c, &checksum);
    link_write_checked(duration_hours, &checksum);
    link_write_checked(material_index, &checksum);
    link_write_checked(led_mode, &checksum);
    link_write_checked(time_hours, &checksum);
    link_write_checked(time_minutes, &checksum);
    link_write_checked(time_seconds, &checksum);
    link_write_checked(heater_duty, &checksum);
    link_write_checked(fault_code, &checksum);
    link_write_checked(selected_field, &checksum);
    link_write_checked(result, &checksum);
    link_write_byte(checksum);
}
#endif

static void link_service(void)
{
#if ESP_EXECUTOR_MODE
    if (!executor_frame_ready) return;
    EX1 = 0;
    if (link_request[0] != LINK_SYNC_REQUEST) executor_last_result = 2u;
    else if (link_request[1] != LINK_VERSION) executor_last_result = 3u;
    else if (link_crc8(link_request, LINK_REQUEST_BYTES - 1u) !=
             link_request[LINK_REQUEST_BYTES - 1u]) {
        ++executor_crc_errors;
        executor_last_result = 5u;
    } else {
        executor_last_result = link_apply_process_image();
    }
    link_prepare_response();
    executor_frame_ready = 0u;
    IE1 = 0;
    EX1 = 1;
#else
    uint8_t i;
    uint8_t checksum = 0u;
    uint8_t result;

    if (ESP_LINK_RX) return;
    if (!link_read_byte(&link_request[0])) return;
    if (link_request[0] != LINK_SYNC_REQUEST) return;

    checksum = link_request[0];
    for (i = 1u; i < LINK_REQUEST_BYTES; ++i) {
        if (!link_wait_for_start() || !link_read_byte(&link_request[i])) return;
        if (i < LINK_REQUEST_BYTES - 1u) checksum ^= link_request[i];
    }
    if (checksum != link_request[LINK_REQUEST_BYTES - 1u]) return;
    if (link_request[1] != LINK_VERSION) result = 3u;
    else result = link_apply_command(link_request[2], link_request[4]);
    link_send_status(link_request[3], result);
#endif
}

static void scan_buttons(void)
{
    static uint8_t stable = 0x0Fu;
    static uint8_t candidate = 0x0Fu;
    static uint8_t debounce = 0u;
    uint8_t sample = 0u;
    uint8_t released;

    if (BUTTON_START_STOP) sample |= 0x01u;
    if (BUTTON_DOWN) sample |= 0x02u;
    if (BUTTON_ENTER) sample |= 0x04u;
    if (BUTTON_UP) sample |= 0x08u;
#if ESP_EXECUTOR_MODE
    executor_button_raw = (uint8_t)(~sample) & 0x0Fu;
#endif

    if (sample != candidate) {
        candidate = sample;
        debounce = 0u;
        return;
    }
    if (debounce < 3u) {
        ++debounce;
        return;
    }
    if (stable == sample) return;
    if (system_state == STATE_RUNNING || system_state == STATE_FAULT) {
        ui_inactivity_seconds = 0u;
        BACKLIGHT = 1;
    }
    released = (uint8_t)(sample & (uint8_t)~stable);
    stable = sample;
#if ESP_EXECUTOR_MODE
    if (released & 0x01u) ++executor_button_counts[0];
    if (released & 0x02u) ++executor_button_counts[1];
    if (released & 0x04u) ++executor_button_counts[2];
    if (released & 0x08u) ++executor_button_counts[3];
#else
    if (released & 0x01u) handle_button_event(1u);
    else if (released & 0x02u) handle_button_event(2u);
    else if (released & 0x04u) handle_button_event(3u);
    else if (released & 0x08u) handle_button_event(4u);
#endif
}

static void load_settings(void)
{
    const __code uint8_t *saved = (const __code uint8_t *)SETTINGS_ADDRESS;
    uint8_t i;
    led_mode = 0u;
    duration_hours = 6u;
    material_index = 0u;
    unit_fahrenheit = 0u;
    for (i = 0u; i < 6u; ++i) presets[i] = default_presets[i];

    if (saved[0] == SETTINGS_MARKER && saved[1] <= 2u && saved[2] <= 99u &&
        saved[3] <= 5u && saved[4] <= 1u) {
        led_mode = saved[1];
        duration_hours = saved[2];
        material_index = saved[3];
        unit_fahrenheit = saved[4];
        for (i = 0u; i < 6u; ++i) {
            if (saved[5u + i] >= 35u && saved[5u + i] <= 70u) presets[i] = saved[5u + i];
        }
    }
    target_c = presets[material_index];
    time_hours = duration_hours;
}

static void save_settings(void)
{
#if FLASH_WRITE_ENABLED
    uint8_t i;
    for (i = 0u; i < 32u; ++i) isp_page_buffer[i] = 0xFFu;
    isp_page_buffer[0] = SETTINGS_MARKER;
    isp_page_buffer[1] = led_mode;
    isp_page_buffer[2] = duration_hours;
    isp_page_buffer[3] = material_index;
    isp_page_buffer[4] = unit_fahrenheit;
    for (i = 0u; i < 6u; ++i) isp_page_buffer[5u + i] = presets[i];

    EA = 0;
    HEATER_N = 1;
    FAN = 0;
    watchdog_kick();
    PERAM = 0x60u;
    PEROML = 0xC0u;
    PEROMH = 0x1Fu;
    PEROML = 0xCAu;
    PECMD = 0x5Au;
    __asm
        nop
        nop
    __endasm;
    EA = 1;
#endif
}

static void update_stable_display_temperature(uint8_t candidate)
{
    if (candidate == displayed_c) {
        display_candidate_c = candidate;
        display_candidate_samples = 0u;
    } else if (candidate != display_candidate_c) {
        display_candidate_c = candidate;
        display_candidate_samples = 1u;
    } else {
        if (display_candidate_samples < TEMP_DISPLAY_STABLE_SAMPLES) {
            ++display_candidate_samples;
        }
        if (display_candidate_samples >= TEMP_DISPLAY_STABLE_SAMPLES) {
            displayed_c = candidate;
            display_candidate_samples = 0u;
        }
    }
}

static void sample_sensors(void)
{
    uint16_t delta;
    uint8_t instant_c;

    raw_temperature_adc = adc_trimmed_mean(ADC_TEMPERATURE_CHANNEL);
    if (raw_temperature_adc < 1558u || raw_temperature_adc >= 3871u) {
        if (sensor_bad_count < 3u) ++sensor_bad_count;
        if (sensor_bad_count >= 3u) {
            sensor_valid = 0u;
            enter_fault(1u);
        }
    } else {
        sensor_bad_count = 0u;
        sensor_valid = 1u;
        instant_c = temperature_from_adc(raw_temperature_adc);
        /* Never let display filtering delay the absolute over-temperature trip. */
        if (instant_c >= 80u) {
            enter_fault(1u);
        } else {
            if (!temperature_filter_ready) {
                filtered_temperature_adc = raw_temperature_adc;
                temperature_filter_ready = 1u;
                measured_c = instant_c;
                displayed_c = instant_c;
                display_candidate_c = instant_c;
                display_candidate_samples = 0u;
            } else {
                if (raw_temperature_adc > filtered_temperature_adc) {
                    delta = raw_temperature_adc - filtered_temperature_adc;
                    filtered_temperature_adc += (uint16_t)((delta + 3u) / 4u);
                } else {
                    delta = filtered_temperature_adc - raw_temperature_adc;
                    filtered_temperature_adc -= (uint16_t)((delta + 3u) / 4u);
                }
                measured_c = temperature_from_adc(filtered_temperature_adc);
#if ESP_EXECUTOR_MODE
                /* The S3 owns the user-visible process value while its
                 * versioned, CRC-checked heartbeat is healthy. Keep sampling
                 * locally for every safety gate, but do not race the S3 by
                 * overwriting displayed_c between process images. On link
                 * timeout, fall back to the independently filtered SN8 value. */
                if (executor_link_age_100ms >= EXEC_LINK_TIMEOUT_100MS) {
                    update_stable_display_temperature(measured_c);
                }
#else
                update_stable_display_temperature(measured_c);
#endif
            }
            if (measured_c >= 80u) enter_fault(1u);
        }
    }

    RH_ENABLE = 1;
    raw_humidity_adc = adc_trimmed_mean(ADC_HUMIDITY_CHANNEL);
    RH_ENABLE = 0;
    if (sensor_valid) {
        sensor_humidity_rh = humidity_from_adc(raw_humidity_adc, measured_c);
#if !ESP_EXECUTOR_MODE
        humidity_rh = sensor_humidity_rh;
#endif
    }
}

static void update_heater_control(void)
{
    int16_t error;
    int16_t output;

    if (system_state != STATE_RUNNING || !sensor_valid || !FAN) {
        heater_duty = 0u;
        HEATER_N = 1;
        return;
    }
    if (measured_c >= 80u || measured_c >= (uint8_t)(target_c + 10u)) {
        enter_fault(1u);
        return;
    }

    error = (int16_t)target_c - (int16_t)measured_c;
    if (error >= 6) {
        heater_duty = 255u;
        pid_integral = 0;
        pid_integral_term = 0;
        pid_derivative_term = 0;
        pid_previous_error = error;
        pid_divider = 0u;
        return;
    }
    if (error <= -3) {
        heater_duty = 0u;
        return;
    }

    /* Stock applies the previously calculated I/D terms, then refreshes them. */
    output = error * 150 + pid_integral_term + pid_derivative_term;
    if (output < 0) output = 0;
    if (output > 255) output = 255;
    heater_duty = (uint8_t)output;

    if (++pid_divider >= 20u) {
        pid_divider = 0u;
        pid_integral += error;
        if (pid_integral > 200) pid_integral = 200;
        if (pid_integral < -200) pid_integral = -200;
        pid_integral_term = pid_integral * 5;
        if (pid_integral_term > 255) pid_integral_term = 255;
        if (pid_integral_term < -255) pid_integral_term = -255;
        pid_derivative_term = (error - pid_previous_error) * 8;
        if (pid_derivative_term > 255) pid_derivative_term = 255;
        if (pid_derivative_term < -255) pid_derivative_term = -255;
        pid_previous_error = error;
    }
}

static void update_led_ring(void)
{
    static uint16_t rotate_word = 0xE738u;
    static uint8_t last_mode = 0xFFu;
    uint8_t mode1_rate;
    if (system_state == STATE_STANDBY) {
        last_mode = 0xFFu;
        led_update_divider = 0u;
        target_reached = 0u;
        hc595_write(0xFFFFu);
    } else if (system_state == STATE_FAULT) {
        hc595_write(blink_phase ? 0x0000u : 0xFFFFu);
    } else {
        if (last_mode != led_mode) {
            last_mode = led_mode;
            led_update_divider = 0u;
            led_step = 0u;
            rotate_word = 0xE738u;
        }
        if (led_mode == 0u) {
            led_update_divider = 0u;
            hc595_write(0xFFFFu);
        } else if (target_reached) {
            led_update_divider = 0u;
            hc595_write(0x0000u);
        } else if (led_mode == 1u) {
            /* Recovered stock rate slows the default chase as target approaches. */
            mode1_rate = (uint8_t)(((uint16_t)measured_c * 10u) / target_c + 1u);
            if (++led_update_divider >= mode1_rate) {
                led_update_divider = 0u;
                hc595_write(led_bounce[led_step & 0x0Fu]);
                ++led_step;
            }
        } else {
            if (++led_update_divider >= 3u) {
                led_update_divider = 0u;
                hc595_write(rotate_word);
                rotate_word = (uint16_t)((rotate_word << 1) | (rotate_word >> 15));
            }
        }

        if (!target_reached && measured_c >= target_c) target_reached = 1u;
        else if (target_reached && (uint8_t)(measured_c + 2u) < target_c) target_reached = 0u;
    }
}

static void update_countdown_and_safety(void)
{
    if (system_state != STATE_RUNNING) return;

    if (heat_elapsed_seconds < 255u) ++heat_elapsed_seconds;
    if (heat_elapsed_seconds == 180u && target_c > (uint8_t)(heat_start_temperature + 5u) &&
        measured_c < (uint8_t)(heat_start_temperature + 2u)) {
        enter_fault(1u);
        return;
    }

    if (close_mode || selected_field == FIELD_DURATION) return;
    if (time_seconds > 0u) --time_seconds;
    else if (time_minutes > 0u) { time_seconds = 59u; --time_minutes; }
    else if (time_hours > 0u) { time_seconds = 59u; time_minutes = 59u; --time_hours; }
    else finish_run();
}

static void timer0_init(void)
{
    TMOD = (TMOD & 0xF0u) | 0x01u;
    TH0 = TIMER0_RELOAD_H;
    TL0 = TIMER0_RELOAD_L;
    TF0 = 0;
    ET0 = 1;
    EA = 1;
    TR0 = 1;
}

/* Keep the stock FFC0 Timer2 reload but halve its carrier per device feedback. */
static void timer2_init(void)
{
    T2CON = 0x01u;
    TH2 = 0xFFu;
    TL2 = 0xC0u;
    TF2 = 0;
    ET2 = 1;
}

void timer2_isr(void) __interrupt(5)
{
    TF2 = 0;
    TH2 = 0xFFu;
    TL2 = 0xC0u;
    if (buzzer_carrier_enabled && buzzer_pulses_remaining) {
        if (++buzzer_phase >= BUZZER_CARRIER_DIVIDER) {
            buzzer_phase = 0u;
            BUZZER = !BUZZER;
        }
    } else {
        buzzer_phase = 0u;
        BUZZER = 0;
    }
}

void timer0_isr(void) __interrupt(1)
{
    static uint8_t tick_10ms;
    static uint8_t tick_100ms;
    static uint16_t tick_1s;

    TH0 = TIMER0_RELOAD_H;
    TL0 = TIMER0_RELOAD_L;

    if (main_heartbeat < 255u) ++main_heartbeat;
    if (buzzer_envelope_ticks) {
        --buzzer_envelope_ticks;
        if (!buzzer_envelope_ticks) {
            if (buzzer_carrier_enabled) {
                buzzer_carrier_enabled = 0u;
                buzzer_phase = 0u;
                BUZZER = 0;
                if (buzzer_pulses_remaining) --buzzer_pulses_remaining;
                if (buzzer_pulses_remaining) buzzer_envelope_ticks = BUZZER_GAP_TICKS;
            } else if (buzzer_pulses_remaining) {
                buzzer_carrier_enabled = 1u;
                /* Only a multi-pulse fault alert can reach this branch. */
                buzzer_envelope_ticks = BUZZER_FAULT_ON_TICKS;
            }
        }
    }

    ++heater_phase; /* natural 8-bit wrap gives a roughly 0.52-second window */
#if HEATER_OUTPUT_ENABLED
#if ESP_EXECUTOR_MODE
    if (system_state == STATE_RUNNING && sensor_valid && FAN && main_heartbeat < 100u &&
        executor_link_age_100ms < EXEC_LINK_TIMEOUT_100MS && measured_c < 80u &&
        measured_c < (uint8_t)(executor_target_c + 10u) &&
        heater_duty != 0u && heater_phase < heater_duty) HEATER_N = 0;
    else HEATER_N = 1;
#else
    if (system_state == STATE_RUNNING && sensor_valid && FAN && main_heartbeat < 100u &&
        heater_duty != 0u && heater_phase < heater_duty) HEATER_N = 0;
    else HEATER_N = 1;
#endif
#else
    HEATER_N = 1;
#endif

    if (++tick_10ms >= 5u) {
        tick_10ms = 0u;
        flag_10ms = 1u;
    }
    if (++tick_100ms >= 49u) {
        tick_100ms = 0u;
        flag_100ms = 1u;
        blink_phase = (uint8_t)((tick_1s >> 8) & 1u);
    }
    if (++tick_1s >= 490u) {
        tick_1s = 0u;
        flag_1s = 1u;
    }
}

void main(void)
{
    /* Reserve 0x60..0x7F for ISP data; all calls/interrupts use upper IRAM. */
    SP = 0x7Fu;
    system_state = STATE_STANDBY;
    selected_field = FIELD_NONE;
    display_sleep = 1u;
    measured_c = 20u;
    displayed_c = 20u;
    display_candidate_c = 20u;
    humidity_rh = 30u;
    sensor_humidity_rh = 30u;
#if ESP_EXECUTOR_MODE
    fault_code = 0u;
    executor_link_age_100ms = 255u;
    executor_target_c = 50u;
    executor_led_word = 0xFFFFu;
#else
    fault_code = 1u;
#endif
    HEATER_N = 1;
    FAN = 0;
    BACKLIGHT = 0;
#if ESP_EXECUTOR_MODE
    ESP_LINK_TX = 0;
#else
    ESP_LINK_TX = 1;
#endif

    load_settings();
    adc_init();
    timer2_init();
    tm1729_init();
    hc595_write(0xFFFFu);
    sample_sensors();
    compose_frame();
    tm1729_write_frame();
#if ESP_EXECUTOR_MODE
    spi_link_init();
#endif
    timer0_init();

    for (;;) {
        main_heartbeat = 0u;
        watchdog_kick();
        link_service();

#if ESP_EXECUTOR_MODE
        if (flag_10ms) {
            flag_10ms = 0u;
            scan_buttons();
        }
        if (flag_100ms) {
            flag_100ms = 0u;
            if (executor_link_age_100ms < 255u) ++executor_link_age_100ms;
            if (system_state == STATE_RUNNING && heater_duty) {
                executor_cooldown_seconds = EXEC_COOLDOWN_SECONDS;
            }
            sample_sensors();
            if (system_state == STATE_RUNNING && sensor_valid &&
                measured_c >= (uint8_t)(executor_target_c + 10u)) {
                enter_fault(1u);
            }
            if (executor_link_age_100ms >= EXEC_LINK_TIMEOUT_100MS) {
                heater_duty = 0u;
                HEATER_N = 1;
                if (system_state != STATE_FAULT) system_state = STATE_STANDBY;
                BACKLIGHT = 0;
                executor_led_word = 0xFFFFu;
                FAN = executor_cooldown_seconds ? 1 : 0;
            }
            if (system_state == STATE_FAULT) {
                heater_duty = 0u;
                HEATER_N = 1;
                if (executor_cooldown_seconds) FAN = 1;
                hc595_write(blink_phase ? 0x0000u : 0xFFFFu);
            } else {
                hc595_write(executor_led_word);
            }
            compose_frame();
            tm1729_write_frame();
        }
        if (flag_1s) {
            flag_1s = 0u;
            ++executor_uptime_seconds;
            if (executor_cooldown_seconds) {
                --executor_cooldown_seconds;
                if (!executor_cooldown_seconds &&
                    executor_link_age_100ms >= EXEC_LINK_TIMEOUT_100MS) FAN = 0;
            }
        }
#else
        if (flag_10ms) {
            flag_10ms = 0u;
            scan_buttons();
        }
        if (flag_100ms) {
            flag_100ms = 0u;
            if (power_tap_pending) {
                if (power_tap_window_100ms) --power_tap_window_100ms;
                if (!power_tap_window_100ms) power_tap_pending = 0u;
            }
            sample_sensors();
            update_heater_control();
            update_led_ring();
            compose_frame();
            tm1729_write_frame();
        }
        if (flag_1s) {
            flag_1s = 0u;
            if (system_state == STATE_RUNNING) {
                if (ui_inactivity_seconds < 255u) ++ui_inactivity_seconds;
                if (ui_inactivity_seconds >= FIELD_TIMEOUT_SECONDS) selected_field = FIELD_NONE;
                if (ui_inactivity_seconds >= BACKLIGHT_TIMEOUT_SECONDS) BACKLIGHT = 0;
            } else {
                ui_inactivity_seconds = 0u;
            }
            update_countdown_and_safety();
            if (settings_dirty_seconds) {
                if (settings_dirty_seconds < 4u) ++settings_dirty_seconds;
                if (settings_dirty_seconds >= 4u && system_state == STATE_STANDBY) {
                    save_settings();
                    settings_dirty_seconds = 0u;
                }
            }
        }

        if (system_state != STATE_RUNNING) {
            heater_duty = 0u;
            HEATER_N = 1;
        }
#endif
    }
}
