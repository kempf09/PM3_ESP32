// THROWAWAY: proves that an ESP32-S3 can read a Concept2 PM3 through USB, and records what it says.
// It sends only commands that read. It never resets, stops or changes a workout.
#include <stdio.h>
#include "csafe.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "usb/usb_helpers.h"
#include "usb/usb_host.h"

#define CONCEPT2_VID 0x17A4
#define REPLY_TIMEOUT_MS 500
#define GAP_MS 50  // minimum time between frames in the Concept2 specification

static const struct { const char *name; uint32_t every_ms; uint8_t n, cmd[8]; } FRAMES[] = {
    {"FAST", 200, 6, {0x1A, 4, 0x8D, 0xBF, 0xA0, 0xA3}},                 // workout state, stroke state, screen time + distance
    {"MAIN", 500, 7, {0xA0, 0xA1, 0xA3, 0xA6, 0xA7, 0xB0, 0xB4}},        // time, distance, kcal, pace, rate, heart rate, watts
    {"SLOW", 2000, 7, {0x1A, 5, 0x89, 0xC1, 0x8E, 0x9F, 0xCF}},          // type, drag, interval type + count, rest
};
#define NFRAMES (sizeof FRAMES / sizeof FRAMES[0])

// Ways to send a report, in the order that we try them.
static const struct { const char *name; uint8_t id, payload; bool pad; } MODES[] = {
    {"report 2, padded to 121 bytes", 2, 120, true},
    {"report 1, padded to 21 bytes", 1, 20, true},
    {"report 2, not padded", 2, 120, false},
};
#define NMODES (sizeof MODES / sizeof MODES[0])

static const char *STATES[] = {"WAIT_TO_BEGIN", "ROWING", "COUNTDOWN_PAUSE", "INTERVAL_REST", "INTERVAL_WORK_TIME",
    "INTERVAL_WORK_DIST", "REST_END_TO_WORK_TIME", "REST_END_TO_WORK_DIST", "WORK_TIME_TO_REST", "WORK_DIST_TO_REST",
    "END", "TERMINATED", "LOGGED", "REARM"};

static usb_host_client_handle_t client;
static usb_device_handle_t dev;
static uint8_t new_addr;
static volatile bool gone, out_busy, in_busy;
static usb_transfer_t *in, *out;
static uint8_t ep_in, ep_out, itf;
static uint16_t mps_in;

static uint8_t rx[128];
static volatile int rx_len;
static pm_t pm;
static size_t mode;
static bool mode_ok;

static uint32_t ms(void) { return esp_timer_get_time() / 1000; }

static void hex(const uint8_t *p, int n) {
    for (int i = 0; i < n; i++) printf("%02X", p[i]);
}

static void on_event(const usb_host_client_event_msg_t *e, void *arg) {
    if (e->event == USB_HOST_CLIENT_EVENT_NEW_DEV && !dev) new_addr = e->new_dev.address;
    if (e->event == USB_HOST_CLIENT_EVENT_DEV_GONE) gone = true;
}

static void on_out(usb_transfer_t *t) {
    out_busy = false;
    if (t->status != USB_TRANSFER_STATUS_COMPLETED) printf("# OUT status %d\n", t->status);
}

static void on_in(usb_transfer_t *t) {
    in_busy = false;
    if (t->status == USB_TRANSFER_STATUS_COMPLETED) {
        int n = t->actual_num_bytes < (int)sizeof rx ? t->actual_num_bytes : (int)sizeof rx;
        memcpy(rx, t->data_buffer, n);
        rx_len = n;
    } else {
        printf("# IN status %d\n", t->status);
    }
}

static void pump(uint32_t wait_ms) { usb_host_client_handle_events(client, pdMS_TO_TICKS(wait_ms)); }

static bool open_pm(void) {
    const usb_device_desc_t *d;
    const usb_config_desc_t *c;
    usb_device_info_t info;
    if (usb_host_device_open(client, new_addr, &dev) != ESP_OK) return false;
    ESP_ERROR_CHECK(usb_host_get_device_descriptor(dev, &d));
    ESP_ERROR_CHECK(usb_host_get_active_config_descriptor(dev, &c));
    ESP_ERROR_CHECK(usb_host_device_info(dev, &info));
    // The serial number is private, so do not print it.
    printf("\n# DEVICE %04X:%04X version %04X, control packet %d, speed %s, declares %d mA\n", d->idVendor, d->idProduct,
           d->bcdDevice, d->bMaxPacketSize0, info.speed == USB_SPEED_FULL ? "full" : "low", c->bMaxPower * 2);
    if (info.str_desc_product) { printf("# Product: "); usb_print_string_descriptor(info.str_desc_product); }
    printf("# CONFIG "); hex(c->val, c->wTotalLength); printf("\n");
    if (d->idVendor != CONCEPT2_VID) { printf("# This is not a Concept2 monitor. Ignored.\n"); return false; }

    int off = 0;
    bool hid = false;
    ep_in = ep_out = 0;
    for (const usb_standard_desc_t *p = (const void *)c; p; p = usb_parse_next_descriptor(p, c->wTotalLength, &off)) {
        if (p->bDescriptorType == USB_B_DESCRIPTOR_TYPE_INTERFACE) {
            const usb_intf_desc_t *i = (const void *)p;
            hid = i->bInterfaceClass == USB_CLASS_HID && !ep_in;
            if (hid) itf = i->bInterfaceNumber;
        } else if (hid && p->bDescriptorType == USB_B_DESCRIPTOR_TYPE_ENDPOINT) {
            const usb_ep_desc_t *e = (const void *)p;
            printf("# ENDPOINT %02X, packet %d, interval %d\n", e->bEndpointAddress, USB_EP_DESC_GET_MPS(e), e->bInterval);
            if (USB_EP_DESC_GET_EP_DIR(e)) { ep_in = e->bEndpointAddress; mps_in = USB_EP_DESC_GET_MPS(e); }
            else ep_out = e->bEndpointAddress;
        }
    }
    if (!ep_in || !ep_out || !mps_in) { printf("# FAILED: no HID endpoints\n"); return false; }
    esp_err_t err = usb_host_interface_claim(client, dev, itf, 0);
    if (err != ESP_OK) { printf("# FAILED: claim %s\n", esp_err_to_name(err)); return false; }
    ESP_ERROR_CHECK(usb_host_transfer_alloc(usb_round_up_to_mps(121, mps_in), 0, &in));
    ESP_ERROR_CHECK(usb_host_transfer_alloc(128, 0, &out));
    in->device_handle = out->device_handle = dev;
    in->bEndpointAddress = ep_in;
    out->bEndpointAddress = ep_out;
    in->callback = on_in;
    out->callback = on_out;
    in->num_bytes = usb_round_up_to_mps(121, mps_in);
    return true;
}

static void close_pm(void) {
    if (in) {
        usb_host_endpoint_halt(dev, ep_in);
        usb_host_endpoint_flush(dev, ep_in);
        usb_host_endpoint_halt(dev, ep_out);
        usb_host_endpoint_flush(dev, ep_out);
        for (int i = 0; i < 100 && (in_busy || out_busy); i++) pump(10);
        if (in_busy || out_busy) { printf("# USB is stuck. Restarting.\n"); esp_restart(); }
        usb_host_interface_release(client, dev, itf);
        usb_host_transfer_free(in);
        usb_host_transfer_free(out);
        in = out = NULL;
    }
    if (dev) usb_host_device_close(client, dev);
    dev = NULL;
    gone = false;
}

// Sends one frame and waits for one report. Returns the length of the unpacked reply, or < 0.
static int ask(size_t f, uint8_t *reply) {
    memset(out->data_buffer, 0, 128);
    out->data_buffer[0] = MODES[mode].id;
    size_t n = csafe_build(FRAMES[f].cmd, FRAMES[f].n, out->data_buffer + 1, MODES[mode].payload);
    if (!n) return -3;
    out->num_bytes = 1 + (MODES[mode].pad ? MODES[mode].payload : n);
    if (out_busy) return -4;
    rx_len = 0;
    if (!in_busy) {
        if (usb_host_transfer_submit(in) != ESP_OK) return -5;
        in_busy = true;
    }
    if (usb_host_transfer_submit(out) != ESP_OK) return -6;
    out_busy = true;
    for (uint32_t t0 = ms(); !rx_len && !gone && ms() - t0 < REPLY_TIMEOUT_MS;) pump(10);
    if (!rx_len) return -7;
    int r = csafe_unpack(rx + 1, rx_len - 1, reply);
    // R = raw data, without the zeros after the frame.
    int end = rx_len;
    while (end > 1 && rx[end - 1] == 0) end--;
    printf("R,%lu,%s,", (unsigned long)ms(), FRAMES[f].name); hex(rx, end); printf("\n");
    return r;
}

static void show(void) {
    printf("D,%lu, state=%d %s stroke=%d type=%d | time=%d s dist=%d m pace=%d s/500m watts=%d spm=%d kcal=%d hr=%d drag=%d"
           " | screen %.2f s %.1f m | interval #%d type=%d rest=%d\n", (unsigned long)ms(), pm.state,
           pm.state >= 0 && pm.state < 14 ? STATES[pm.state] : "?", pm.stroke, pm.type, pm.time_s, pm.dist_m,
           pm.pace_s_per_km / 2, pm.watts, pm.spm, pm.kcal, pm.hr, pm.drag, pm.disp_time_cs / 100.0, pm.disp_dist_dm / 10.0,
           pm.interval_count, pm.interval_type, pm.rest_s);
}

static void poll_pm(void) {
    uint32_t last[NFRAMES] = {0}, last_show = 0;
    bool first[NFRAMES];
    memset(first, true, sizeof first);
    memset(&pm, 0xFF, sizeof pm);
    mode = 0;
    mode_ok = false;
    int misses = 0;
    printf("# Trying %s\n", MODES[mode].name);
    while (!gone) {
        size_t f = 0;
        while (f < NFRAMES && !first[f] && ms() - last[f] < FRAMES[f].every_ms) f++;
        if (f == NFRAMES) { pump(5); continue; }
        uint8_t reply[128];
        int old_state = pm.state;
        last[f] = ms();
        first[f] = false;
        int n = ask(f, reply);
        if (n > 0) {
            if (!mode_ok) printf("# *** THE PM3 ANSWERS *** (%s)\n", MODES[mode].name);
            mode_ok = true;
            misses = 0;
            csafe_decode(reply, n, &pm);
            if (pm.state != old_state) { printf("# STATE %d -> %d\n", old_state, pm.state); show(); }
        } else if (!gone) {
            printf("# No good reply to %s (%d)\n", FRAMES[f].name, n);
            if (!mode_ok && ++misses >= 4) {
                misses = 0;
                mode = (mode + 1) % NMODES;
                printf("# Trying %s\n", MODES[mode].name);
            }
        }
        if (mode_ok && ms() - last_show >= 1000) { last_show = ms(); show(); }
        for (uint32_t t0 = ms(); !gone && ms() - t0 < GAP_MS;) pump(10);
    }
    printf("# DISCONNECTED. Last values:\n");
    show();
}

static void usb_task(void *arg) {
    while (1) {
        uint32_t flags;
        usb_host_lib_handle_events(portMAX_DELAY, &flags);
    }
}

void app_main(void) {
    printf("\n# PM3 USB test. Waiting for the PM3 on GPIO19 (D-) and GPIO20 (D+).\n");
    const usb_host_config_t host = {.intr_flags = ESP_INTR_FLAG_LEVEL1};
    ESP_ERROR_CHECK(usb_host_install(&host));
    xTaskCreate(usb_task, "usb", 4096, NULL, 10, NULL);
    const usb_host_client_config_t cfg = {.max_num_event_msg = 5, .async = {.client_event_callback = on_event}};
    ESP_ERROR_CHECK(usb_host_client_register(&cfg, &client));
    for (uint32_t last = 0;; pump(100)) {
        if (new_addr) {
            if (open_pm()) poll_pm();
            else while (dev && !gone) pump(100);  // keep it open until the owner unplugs it
            new_addr = 0;
            close_pm();
        } else if (ms() - last > 5000) {
            last = ms();
            printf("# %lu s: no USB device\n", (unsigned long)ms() / 1000);
        }
    }
}
