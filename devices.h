/* ViperV4ProConfig — Standalone RazerConfig-based Win32 driver for Razer Viper V4 Pro (0x00E5 / 0x00E6).
 * Focus Pro 50K Gen-3 register map, 0B:86 Flash persistence & Frame Sync protocol originally authored by:
 *   Qiye-Theideamaker & loannes (https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig)
 * Licensed under the Non-Commercial, No-Repost, Attribution-Required License (see LICENSE). */
#ifndef RAZER_CONFIG_DEVICES_H
#define RAZER_CONFIG_DEVICES_H

#include <string.h>
#include <wchar.h>

/* Compact physical capability bitmask for known Razer mouse/receiver PIDs. */
#define DEV_WIRELESS         (1u << 0)
#define DEV_RECEIVER         (1u << 1)
#define DEV_BATTERY          (1u << 2)
#define DEV_DRY_CELL         (1u << 3) /* Replaceable AA/AAA battery: skip 07:84 charging query. */
#define DEV_HYPERPOLLING     (1u << 4) /* Native >1K / 8K polling capability. */
#define DEV_RX_POLLING_PROXY (1u << 5) /* Standalone 8K receiver/dock (0x00B3/0x00A4) proxying 0xFF stored rate. */
#define DEV_RX_LED           (1u << 6) /* Receiver/dock exposes configurable indicator or RGB LED (07:90/07:10). */
#define DEV_BLUETOOTH        (1u << 7) /* Bluetooth-only PID (fixed 125 Hz, read-only polling). */
#define DEV_POLL_ONLY        (1u << 9) /* Only verified polling SETs, no profile or other writes. */
#define DEV_SPI_ALLOW        (1u << 8)  /* Verified Focus Pro Gen-1/Gen-2 family allowed for raw SPI (0B:86). */
#define DEV_SPI_PAW3399      (1u << 10) /* Verified PAW3399 (007A/7B/7C/7D/84/91): 0D:48, 00:40, 07:42 via 0B:86. */
#define DEV_SPI_GEN3_V4P     (1u << 11) /* Viper V4 Pro Focus Pro 50K Gen-3 (00E5/00E6) livehook + Flash persist (Credit: Qiye-Theideamaker & loannes). */
#define DEV_ASYM_LOD_26      (1u << 12) /* Verified 26-level Focus Pro / Focus X 33K asymmetric LOD (0B:05/85). */
#define DEV_SPI_FOCUSX26K    (1u << 13) /* Verified Focus X 26K (00C4/00C5): 00:40, 07:42, 06:62 via 0B:86. */
#define DEV_SPI_PMW3389      (1u << 14) /* Verified PMW3389 (0078 Viper): bank 0 reg < 0x7F via 0B:86. */

/* Polling-rate protocol strategy (orthogonal to maxPollingHz). */
enum {
    POLL_AUTO = 0,     /* Probe V2 (00:C0), fall back to legacy (00:85/00:05) on fallback status. */
    POLL_V2_ONLY = 1,  /* V2 (00:C0/00:40) only; never fall back to legacy 00:05 writes. */
    POLL_PROFILE = 3,  /* 00:8E/0E, profile 1, divisor in byte 1. */
    POLL_STANDARD = 4, /* 00:85/05 only. */
    POLL_BT_FIXED = 2  /* Bluetooth fixed 125 Hz read-only; skip polling probes and writes. */
};

typedef struct {
    int pid;
    const wchar_t *name;
    unsigned char defaultTx;
    unsigned char pollingProto;
    int maxDpi;
    int maxPollingHz;
    unsigned int caps;
} RazerDeviceInfo;

static inline int devHasCap(const RazerDeviceInfo *dev, unsigned int cap)
{
    return dev && ((dev->caps & cap) != 0);
}

/* The three conservative paths have no confirmed 250 Hz setting. */
static inline int rateOptionAllowed(int pid, int hz)
{
    return hz != 250 || (pid != 0x00EA && pid != 0x00E8 && pid != 0x00E7);
}

/* Mouse Dock V2 Pro: two slots, one active, explicitly observed peers only. */
static inline int dockRatePeer(const unsigned char out[80])
{
    int pid=0;
    if (out[0]!=2) return 0;
    for (int i=1;i<=4;i+=3) {
        if (out[i]==0) continue;
        if (out[i]!=1 || pid) return 0;
        pid=((int)out[i+1]<<8) | out[i+2];
        if (pid!=0x00E3 && pid!=0x00E8) return 0;
    }
    return pid;
}

static inline int devCanQueryCharge(const RazerDeviceInfo *dev)
{
    return devHasCap(dev, DEV_BATTERY) && !devHasCap(dev, DEV_DRY_CELL);
}

/* Returns NULL if the PID is not in the known Razer mouse table. */
const RazerDeviceInfo *findKnownRazerDevice(int pid);

/* Always returns a valid descriptor (generic fallback for unknown VID 0x1532 PIDs). */
const RazerDeviceInfo *lookupRazerDevice(int pid);

/* Exposes the read-only known device table for invariant checks. */
const RazerDeviceInfo *knownRazerDevices(int *outCount);


static inline int copyWide(wchar_t *dst, size_t cap, const wchar_t *src) {
    size_t n;
    if (!dst || !cap) return 0;
    if (!src) { dst[0] = 0; return 1; }
    for (n = 0; n + 1 < cap && src[n]; n++) dst[n] = src[n];
    dst[n] = 0;
    return src[n] == 0;
}
static inline int appendWide(wchar_t *dst, size_t cap, const wchar_t *src) {
    size_t used, n;
    if (!dst || !cap) return 0;
    if (!src) return 1;
    used = wcslen(dst);
    if (used >= cap - 1) return 0;
    n = wcslen(src);
    if (used + n >= cap) {
        memcpy(dst + used, src, (cap - 1 - used) * sizeof(wchar_t));
        dst[cap - 1] = 0;
        return 0;
    }
    memcpy(dst + used, src, (n + 1) * sizeof(wchar_t));
    return 1;
}
#endif
