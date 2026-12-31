/* ViperV4ProConfig — Standalone RazerConfig-based Win32 driver for Razer Viper V4 Pro (0x00E5 / 0x00E6).
 * Focus Pro 50K Gen-3 register map, 0B:86 Flash persistence & Frame Sync protocol originally authored by:
 *   Qiye-Theideamaker & loannes (https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig)
 * Licensed under the Non-Commercial, No-Repost, Attribution-Required License (see LICENSE). */
/* Verified read-before-write / read-after-write settings layer. */
#include <string.h>
#include "settings.h"
#include "devices.h"

typedef unsigned char Byte;
int connectedPid(void);
int setDockRateForPeer(int expectedPid, int code);
int lastCommandStatus(void);
int command(int cls, int cmd, Byte *args, int len, Byte out[80]);
int commandStatus(int cls, int cmd, Byte *args, int len, Byte out[80], int *outStatus);
int receiverCommand(int cls, int cmd, Byte *args, int len, Byte out[80]);
int receiverCommandStatus(int cls, int cmd, Byte *args, int len, Byte out[80], int *outStatus);

static int be16(const Byte *p) { return (p[0] << 8) | p[1]; }

/* 5 = NOT_SUPPORTED, 3 = FAILURE, 2 = zeroed/echoed payload, -2 = ST_SHORT_REPLY.
   Real I/O errors (-1), BUSY (1), and TIMEOUT (4) NEVER trigger protocol fallback. */
static int isFallbackStatus(int st)
{
    return st == 5 || st == 3 || st == 2 || st == -2;
}

static int deviceMaxDpi(void)
{
    const RazerDeviceInfo *dev = lookupRazerDevice(connectedPid());
    return (dev && dev->maxDpi >= 100) ? dev->maxDpi : 16000;
}

static int stagesValid(const Byte t[38])
{
    int i, n = t[2], maxDpi = deviceMaxDpi();
    if (t[0] != 1 || n < 1 || n > 5 || t[1] < 1 || t[1] > n) return 0;
    for (i = 0; i < n; ++i) {
        int o = 3 + 7 * i, x = be16(t + o + 1), y = be16(t + o + 3);
        if (t[o] != i + 1 || x < 100 || x > maxDpi || y < 100 || y > maxDpi) return 0;
    }
    return 1;
}

static int readStagesFixedLen(Byte table[38], int reqLen, int *outStatus)
{
    Byte req[80] = {1}, out[80];
    int st = -1;
    if (!table || (reqLen != 80 && reqLen != 38)) return 0;
    if (!commandStatus(4, 0x86, req, reqLen, out, &st)) {
        if (outStatus) *outStatus = st;
        return 0;
    }
    if (stagesValid(out)) {
        memset(table, 0, 38);
        memcpy(table, out, 3 + 7 * out[2]);
        if (outStatus) *outStatus = 2;
        return 1;
    }
    enum { STAGE_STATUS_EMPTY = 2, STAGE_STATUS_MALFORMED = -1 };
    if (outStatus) *outStatus = (out[2] == 0 || out[2] > 5) ? STAGE_STATUS_EMPTY : STAGE_STATUS_MALFORMED;
    return 0;
}

static int readSingleDpi(Byte table[38])
{
    Byte req85[7] = {1, 0, 0, 0, 0, 0, 0}, out[80];
    int maxDpi = deviceMaxDpi(), x, y;
    if (!table || !commandStatus(4, 0x85, req85, 7, out, NULL)) return 0;
    if (out[0] != 0 && out[0] != 1) return 0;
    x = be16(out + 1);
    y = be16(out + 3);
    if (x < 100 || x > maxDpi || y < 100 || y > maxDpi) return 0;
    memset(table, 0, 38);
    table[0] = 1; table[1] = 1; table[2] = 1;
    table[3] = 1;
    table[4] = out[1]; table[5] = out[2];
    table[6] = out[3]; table[7] = out[4];
    return 1;
}

static int readStagesInternal(Byte table[38], int *hasStages, int *stageLen)
{
    int st = -1;
    if (!table) return 0;
    if (readStagesFixedLen(table, 80, &st)) {
        if (hasStages) *hasStages = 1;
        if (stageLen) *stageLen = 80;
        return 1;
    }
    if (isFallbackStatus(st)) {
        if (readStagesFixedLen(table, 38, &st)) {
            if (hasStages) *hasStages = 1;
            if (stageLen) *stageLen = 38;
            return 1;
        }
        if (isFallbackStatus(st) && readSingleDpi(table)) {
            if (hasStages) *hasStages = 0;
            if (stageLen) *stageLen = 0;
            return 1;
        }
    }
    return 0;
}

int readStagesEx(Byte table[38], int *hasStages)
{
    return readStagesInternal(table, hasStages, NULL);
}

int readStages(Byte table[38])
{
    return readStagesEx(table, NULL);
}

/* Dev2 0x27929, then four identical profile templates at stride 0xF3.
   Each slot's three factory words match. Only use the third factory word
   when the device has no existing record for this slot. */
int factoryStageCpi(int index)
{
    static const int words[] = {400, 800, 1600, 3200, 6400};
    return (index >= 0 && index < 5) ? words[index] : 0;
}

int writeStages(Byte previous[38], Byte desired[38])
{
    Byte fresh[38], req[80] = {0}, out[80];
    int i, size, hasStages = 0, stageLen = 80;
    if (!previous || !desired || !findKnownRazerDevice(connectedPid()) || !stagesValid(desired) || !readStagesInternal(fresh, &hasStages, &stageLen)) return 0;
    if (memcmp(previous, fresh, 38)) return 0;
    if (!hasStages) {
        Byte req05[7] = {1, desired[4], desired[5], desired[6], desired[7], 0, 0};
        if (desired[2] != 1 || desired[1] != 1) return 0;
        if (memcmp(fresh + 3, desired + 3, 5) == 0) return 1;
        /* Resolve a lost SET acknowledgement through a fresh DPI readback. */
        (void)commandStatus(4, 0x05, req05, 7, out, NULL);
        if (!readSingleDpi(fresh)) return 0;
        return fresh[2] == 1 && memcmp(fresh + 3, desired + 3, 5) == 0;
    }
    for (i = 0; i < desired[2]; ++i) {
        int expected = i < fresh[2] ? be16(fresh + 8 + 7 * i) : factoryStageCpi(i);
        if (be16(desired + 8 + 7 * i) != expected) return 0;
    }
    size = 3 + 7 * desired[2];
    if (!memcmp(fresh, desired, size)) return 1;
    memcpy(req, desired, size);
    /* A missing SET acknowledgement is ambiguous; resolve only by fresh readback. */
    (void)commandStatus(4, 6, req, stageLen == 38 ? 38 : 80, out, NULL);
    if (!readStagesFixedLen(fresh, stageLen == 38 ? 38 : 80, NULL)) return 0;
    if (fresh[0] != desired[0] || fresh[1] != desired[1] || fresh[2] != desired[2]) return 0;
    for (i = 0; i < desired[2]; ++i) {
        int o = 3 + 7 * i;
        if (memcmp(fresh + o, desired + o, 5) != 0) return 0;
        if (i < previous[2] &&
            memcmp(fresh + o + 5, desired + o + 5, 2) != 0 &&
            (fresh[o + 5] != 0 || fresh[o + 6] != 0)) return 0;
    }
    return 1;
}

int readActiveStage(int *stage)
{
    Byte a[1] = {0}, out[80];
    if (!stage || !commandStatus(4, 0x80, a, 1, out, NULL) || out[0] < 1 || out[0] > 5) return 0;
    *stage = out[0];
    return 1;
}

int writeActiveStage(int stage)
{
    Byte a[1], table[38], out[80];
    int cur, hasStages = 0;
    if (stage < 1 || stage > 5 || !findKnownRazerDevice(connectedPid())) return 0;
    if (!readStagesEx(table, &hasStages) || !hasStages || stage > table[2]) return 0;
    if (!readActiveStage(&cur)) return 0;
    if (cur == stage) return 1;
    a[0] = (Byte)stage;
    /* Resolve a lost SET acknowledgement with a fresh active-stage readback. */
    (void)commandStatus(4, 0x00, a, 1, out, NULL);
    return readActiveStage(&cur) && cur == stage;
}

int readCharging(int *charging)
{
    Byte a[2] = {0}, out[80];
    const RazerDeviceInfo *dev = lookupRazerDevice(connectedPid());
    if (!charging || !connectedPid() || !devCanQueryCharge(dev)) return 0;
    if (!commandStatus(7, 0x84, a, 2, out, NULL)) return 0;
    if (out[1] != 0 && out[1] != 1) return 0;
    *charging = out[1];
    return 1;
}

int readReceiverConn(int *bitmap)
{
    Byte a[1] = {0}, out[80];
    if (!bitmap || !receiverCommandStatus(0, 0xb8, a, 1, out, NULL)) return 0;
    *bitmap = out[0];
    return 1;
}

int readMappingEx(int layer, int *count, Byte ids[MAX_MAP_BUTTONS], Byte records[MAX_MAP_BUTTONS][7])
{
    Byte args[80] = {0}, out[80], list[MAX_MAP_BUTTONS], rows[MAX_MAP_BUTTONS][7];
    int i, j, n;
    if (!ids || !records || (layer != 0 && layer != 1)) return 0;
    if (!commandStatus(2, 0x84, args, 80, out, NULL) || out[0] < 1 || out[0] > MAX_MAP_BUTTONS) return 0;
    n = out[0];
    memcpy(list, out + 1, (size_t)n);
    for (i = 0; i < n; ++i) {
        for (j = 0; j < i; ++j) if (list[i] == list[j]) return 0;
        args[1] = list[i]; args[2] = (Byte)layer;
        if (!commandStatus(2, 0x8c, args, 80, out, NULL) || out[0] != 0 || out[1] != list[i]) return 0;
        memcpy(rows[i], out + 3, 7);
    }
    memcpy(ids, list, (size_t)n);
    memcpy(records, rows, (size_t)n * 7);
    if (count) *count = n;
    return 1;
}

int readMapping(int layer, Byte ids[8], Byte records[8][7])
{
    Byte allIds[MAX_MAP_BUTTONS], allRecords[MAX_MAP_BUTTONS][7];
    int n = 0;
    if (!ids || !records) return 0;
    if (!readMappingEx(layer, &n, allIds, allRecords) || n != 8) return 0;
    memcpy(ids, allIds, 8);
    memcpy(records, allRecords, 8 * 7);
    return 1;
}

/* Copy an existing action within the current volatile mapping. Preserve the
   shared selector byte and verify the other layer after writing. */
int copyAssignment(int layer, int target, int source, const Byte *expected, const Byte *donor)
{
    Byte a[80] = {0}, dest[80], other[80], src[80], check[80];
    if ((layer != 0 && layer != 1) || target == source || !expected || !donor || !findKnownRazerDevice(connectedPid())) return 0;
    a[1] = (Byte)source; a[2] = (Byte)layer;
    if (!commandStatus(2, 0x8c, a, 80, src, NULL) || src[0] != 0 || src[1] != source || memcmp(src + 3, donor, 7)) return 0;
    a[1] = (Byte)target; a[2] = (Byte)(1 - layer);
    if (!commandStatus(2, 0x8c, a, 80, other, NULL) || other[0] != 0 || other[1] != target) return 0;
    a[2] = (Byte)layer;
    if (!commandStatus(2, 0x8c, a, 80, dest, NULL) || dest[0] != 0 || dest[1] != target || memcmp(dest + 3, expected, 7)) return 0;
    if ((dest[2] != 0) != layer) return 0;
    if (!memcmp(expected, donor, 7)) return 1;
    a[2] = dest[2]; memcpy(a + 3, src + 3, 7);
    if (!commandStatus(2, 0x0c, a, 80, check, NULL) || !commandStatus(2, 0x8c, a, 80, check, NULL) || memcmp(check, dest, 3) || memcmp(check + 3, donor, 7)) return 0;
    a[2] = (Byte)(1 - layer);
    return commandStatus(2, 0x8c, a, 80, check, NULL) && !memcmp(other, check, 10);
}

static int spi(int op, int bank, int reg, int val, int *outVal)
{
    Byte a[4] = {(Byte)op, (Byte)bank, (Byte)reg, (Byte)val}, out[80];
    if (!commandStatus(11, 0x86, a, 4, out, NULL)) return 0;
    if (out[0] != 0xaa || out[1] != bank || out[2] != reg) return 0;
    if (outVal) *outVal = out[3];
    return 1;
}

typedef struct { Byte bank, reg, mask; } Field;
static const Field fpsFields[] = {{7, 0x42, 255}, {6, 0x53, 255}, {6, 0x62, 255}};
static const Field syncField[] = {{13, 0x48, 1}};
static const Field downField[] = {{5, 0x44, 0x40}};
static const Field landingFields[] = {{12, 0x4d, 255}, {24, 0x54, 255}};
static const Field deadzoneField[] = {{6, 0x6b, 0x3f}};
static const Field highDpiField[] = {{13, 0x4f, 0x83}};

/* First 4 indices preserve existing profile indices.
   Indices 4..7 match all 14 Dev2 runtime mode tables directly. */
static const Byte fpsValues[FPS_PRESET_COUNT][3] = {
    {0x11, 1, 1}, {0x1a, 1, 1}, {0x28, 3, 2}, {0x14, 1, 1},
    {0x14, 2, 2}, {0x25, 1, 1}, {0x28, 1, 1}, {0x28, 2, 1}
};
static const Byte syncValues[][3] = {{0, 0, 0}, {1, 0, 0}};
static const Byte downValues[][3] = {{0, 0, 0}, {0x40, 0, 0}};
static const Byte landingValues[][3] = {{0x02, 0x02, 0}, {0x04, 0x04, 0}, {0x90, 0x90, 0}, {0x10, 0x10, 0}};
static const Byte deadzoneValues[][3] = {{0x00, 0, 0}, {0x20, 0, 0}, {0x3f, 0, 0}};
static const Byte highDpiValues[][3] = {{0x00, 0, 0}, {0x80, 0, 0}, {0x81, 0, 0}, {0x82, 0, 0}};

typedef struct { const Field *fields; const Byte (*values)[3]; int n, m; } Preset;
static const Field paw3399FpsFields[] = {{7, 0x42, 255}};
static const Byte paw3399FpsValues[][3] = {{0x2F, 0, 0}, {0x32, 0, 0}};
static const Preset paw3399FpsPreset = {paw3399FpsFields, paw3399FpsValues, 1, 2};
static const Field focusX26kFpsFields[] = {{7, 0x42, 255}, {6, 0x62, 255}};
static const Byte focusX26kFpsValues[][3] = {{0x29, 0x20, 0}, {0x53, 0x10, 0}};
static const Preset focusX26kFpsPreset = {focusX26kFpsFields, focusX26kFpsValues, 2, 2};
static const Preset presets[] = {
    {fpsFields, fpsValues, 3, FPS_PRESET_COUNT}, {syncField, syncValues, 1, 2},
    {downField, downValues, 1, 2}, {landingFields, landingValues, 2, 4},
    {deadzoneField, deadzoneValues, 1, 3}, {highDpiField, highDpiValues, 1, 4}
};

static int deviceIsPaw3399(void);
static int deviceIsFocusX26k(void);
static int deviceIsPmw3389(void);

static const Preset *presetForKey(int key)
{
    if (key == 2) {
        if (deviceIsPaw3399()) return &paw3399FpsPreset;
        if (deviceIsFocusX26k()) return &focusX26kFpsPreset;
        return &presets[0];
    }
    if (key >= 3 && key <= 5) return &presets[key - 2];
    if (key == 15) return &presets[4];
    if (key == 16) return &presets[5];
    return NULL;
}

static int readFields(const Preset *p, int raw[3])
{
    int i;
    for (i = 0; i < p->n; ++i)
        if (!spi(2, p->fields[i].bank, p->fields[i].reg, 0, &raw[i])) return 0;
    return 1;
}

static int deviceAllowsSpi(void);
static int deviceAllowsSpiSync(void);
static int deviceAllowsSpiRest(void);
static int deviceAllowsSpiFps(void);

static int presetIndex(const Preset *p, const int *raw)
{
    int i, k;
    if (p->fields == syncField && (raw[0] & 0xfe) != 0xfc && !(deviceIsPaw3399() && (raw[0] & 0xfe) == 0xdc)) return -1;
    for (k = 0; k < p->m; ++k) {
        for (i = 0; i < p->n; ++i)
            if ((raw[i] & p->fields[i].mask) != p->values[k][i]) break;
        if (i == p->n) return k;
    }
    return -1;
}

static int presetRollbackFailed = 0;

int lastPresetRollbackFailed(void)
{
    return presetRollbackFailed;
}

void clearPresetRollbackFailed(void)
{
    presetRollbackFailed = 0;
}

static int rollbackPresetFields(const Preset *p, int count, const int orig[3], const int written[3], const int wrote[3])
{
    int j, cur, allRestored = 1;
    for (j = count - 1; j >= 0; --j) {
        const Field *f = &p->fields[j];
        if (!wrote[j]) continue;
        /* Only revert if the register still holds the exact value we attempted to write. */
        if (!spi(2, f->bank, f->reg, 0, &cur)) { allRestored = 0; continue; }
        if (cur == orig[j]) continue;
        if (cur != written[j]) { allRestored = 0; continue; }
        /* Always read back after rollback write, even if the rollback ACK was lost. */
        spi(1, f->bank, f->reg, orig[j], &cur);
        if (!spi(2, f->bank, f->reg, 0, &cur) || cur != orig[j]) {
            allRestored = 0;
        }
    }
    return allRestored;
}

static int applyPreset(const Preset *p, int v)
{
    int raw[3], orig[3] = {0}, written[3] = {0}, wrote[3] = {0};
    int i, observed, desired;
    presetRollbackFailed = 0;
    if (v < 0 || v >= p->m || !readFields(p, raw)) return 0;
    for (i = 0; i < p->n; ++i) {
        const Field *f = &p->fields[i];
        if (!spi(2, f->bank, f->reg, 0, &observed)) {
            if (!rollbackPresetFields(p, i, orig, written, wrote)) presetRollbackFailed = 1;
            readFields(p, raw);
            return 0;
        }
        orig[i] = observed;
        /* The separate 0xCC special-state path has no confirmed on encoding. */
        if (f == syncField && (observed & 0xfe) != 0xfc && !(deviceIsPaw3399() && (observed & 0xfe) == 0xdc)) return 0;
        desired = (observed & ~f->mask) | p->values[v][i];
        if (desired == observed) continue;
        written[i] = desired;
        wrote[i] = 1;
        if (!spi(1, f->bank, f->reg, desired, &observed) ||
            !spi(2, f->bank, f->reg, 0, &observed) || observed != desired) {
            if (!rollbackPresetFields(p, i + 1, orig, written, wrote)) presetRollbackFailed = 1;
            readFields(p, raw);
            return 0;
        }
    }
    if (!readFields(p, raw) || presetIndex(p, raw) != v) {
        if (!rollbackPresetFields(p, p->n, orig, written, wrote)) presetRollbackFailed = 1;
        readFields(p, raw);
        return 0;
    }
    return 1;
}

static int decodePollingV2Code(int code)
{
    static const int hz[] = {8000, 4000, 2000, 1000, 500, 250, 125};
    int i;
    for (i = 0; i < 7; ++i) {
        if (code == (1 << i)) return hz[i];
    }
    return 0;
}

static int encodePollingV2Code(int rate)
{
    static const int hz[] = {8000, 4000, 2000, 1000, 500, 250, 125};
    int i;
    for (i = 0; i < 7; ++i) {
        if (hz[i] == rate) return 1 << i;
    }
    return 0;
}

static int readPollingV2Fixed(int selector, int reqLen, int *result, int *outStatus)
{
    Byte args[2] = {(Byte)selector, 0}, out[80];
    int rate = 0, st = -1;
    if (!result || (reqLen != 1 && reqLen != 2)) return 0;
    if (!commandStatus(0, 0xc0, args, reqLen, out, &st)) {
        if (outStatus) *outStatus = st;
        return 0;
    }
    if (reqLen == 2) {
        if (out[0] == selector) rate = decodePollingV2Code(out[1]);
    } else {
        /* A stale [1, mask] belongs to the saved slot, not live 8000 Hz.
           Accept a lone mask or [0, mask], never two nonzero bytes. */
        if (out[0] && (out[1] || devHasCap(findKnownRazerDevice(connectedPid()), DEV_POLL_ONLY))) {
            if (outStatus) *outStatus = -1;
            return 0;
        }
        rate = decodePollingV2Code(out[0] ? out[0] : out[1]);
    }
    if (rate) {
        *result = rate;
        if (outStatus) *outStatus = 2;
        return 1;
    }
    if (outStatus) *outStatus = 2;
    return 0;
}

static int readPollingV2Ex(int selector, int *result, int *matchedLen, int *outStatus)
{
    int st = -1;
    if (!result) return 0;
    if (readPollingV2Fixed(selector, 2, result, &st)) {
        if (matchedLen) *matchedLen = 2;
        if (outStatus) *outStatus = 2;
        return 1;
    }
    if (selector == 0 && isFallbackStatus(st)) {
        int st1 = -1;
        if (readPollingV2Fixed(0, 1, result, &st1)) {
            if (matchedLen) *matchedLen = 1;
            if (outStatus) *outStatus = 2;
            return 1;
        }
        st = st1;
    }
    if (outStatus) *outStatus = st;
    return 0;
}

int proxySpiVerified(void);

static int deviceAllowsSpi(void)
{
    return devHasCap(findKnownRazerDevice(connectedPid()), DEV_SPI_ALLOW) || proxySpiVerified();
}

static int deviceIsPaw3399(void)
{
    return devHasCap(findKnownRazerDevice(connectedPid()), DEV_SPI_PAW3399);
}

static int deviceIsFocusX26k(void)
{
    return devHasCap(findKnownRazerDevice(connectedPid()), DEV_SPI_FOCUSX26K);
}

static int deviceIsPmw3389(void)
{
    return devHasCap(findKnownRazerDevice(connectedPid()), DEV_SPI_PMW3389);
}

static int deviceAllowsSpiSync(void)
{
    return devHasCap(findKnownRazerDevice(connectedPid()), DEV_SPI_ALLOW | DEV_SPI_PAW3399) || proxySpiVerified();
}

static int deviceAllowsSpiRest(void)
{
    return devHasCap(findKnownRazerDevice(connectedPid()), DEV_SPI_ALLOW | DEV_SPI_PAW3399 | DEV_SPI_FOCUSX26K | DEV_SPI_PMW3389) || proxySpiVerified();
}

static int deviceAllowsSpiFps(void)
{
    return devHasCap(findKnownRazerDevice(connectedPid()), DEV_SPI_ALLOW | DEV_SPI_PAW3399 | DEV_SPI_FOCUSX26K) || proxySpiVerified();
}

#if defined(_WIN32) && !defined(RAZER_NO_SLEEP)
extern void __stdcall Sleep(unsigned long dwMilliseconds);
static void v4pSleepMs(int ms) { if (ms > 0) Sleep((unsigned long)ms); }
#else
static void v4pSleepMs(int ms) { (void)ms; }
#endif

static int deviceAllowsSpiGen3(void)
{
    return devHasCap(findKnownRazerDevice(connectedPid()), DEV_SPI_GEN3_V4P);
}

/* Viper V4 Pro Focus Pro 50K Gen-3 0B:86 Flash persistence & Frame Sync helpers.
 * Protocol & register map credit: Qiye-Theideamaker & loannes (https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig). */
static int v4pSpiRead(int bank, int reg, int *val)
{
    return spi(2, bank, reg, 0, val);
}

static int v4pSpiWriteVerified(int bank, int reg, int val)
{
    int wchk = 0, rchk = ~val;
    return spi(1, bank, reg, val, &wchk) && spi(2, bank, reg, 0, &rchk) && rchk == val;
}

static int v4pSpiModifyBits(int bank, int reg, int mask, int valueBits)
{
    int orig = 0, desired = 0;
    if (!v4pSpiRead(bank, reg, &orig)) return 0;
    desired = (orig & ~mask) | (valueBits & mask);
    if (desired == orig) return 1;
    if (v4pSpiWriteVerified(bank, reg, desired)) return 1;
    v4pSpiWriteVerified(bank, reg, orig);
    return 0;
}

static int v4pReadPersistStatus(int *active, Byte *flags, Byte *dz, Byte *landA, Byte *landB, Byte *fpsOvr, int *outStatus)
{
    Byte a[7] = {4, 0, 0, 0, 0, 0, 0}, out[80];
    int st = -1;
    if (outStatus) *outStatus = -1;
    if (!deviceAllowsSpiGen3()) return 0;
    if (!commandStatus(11, 0x86, a, 7, out, &st) || out[0] != 0xaa) {
        if (outStatus) *outStatus = st;
        return 0;
    }
    if (out[6] > 4) {
        if (outStatus) *outStatus = -1;
        return 0;
    }
    if (outStatus) *outStatus = 2;
    if (active) *active = (out[1] == 0xA5);
    if (flags)  *flags  = out[2];
    if (dz)     *dz     = (Byte)(out[3] & 0x3F);
    if (landA)  *landA  = out[4];
    if (landB)  *landB  = out[5];
    if (fpsOvr) *fpsOvr = out[6];
    return 1;
}

static int v4pReadPersist(int *active, Byte *flags, Byte *dz, Byte *landA, Byte *landB, Byte *fpsOvr)
{
    return v4pReadPersistStatus(active, flags, dz, landA, landB, fpsOvr, NULL);
}

static int v4pWritePersist(Byte flags, Byte dz, Byte landA, Byte landB, Byte fpsOvr)
{
    Byte a[6], out[80];
    int act = 0;
    Byte rf = 0, rdz = 0, rla = 0, rlb = 0, rfps = 0;
    if (!deviceAllowsSpiGen3()) return 0;
    /* v1.13.00/v1.13.02: frameSyncOff (0x10) and oc16k (0x08) may coexist (flags=0x18 = 16K async). */
    if (fpsOvr > 4) fpsOvr = 0;
    dz &= 0x3F;
    a[0] = 3; a[1] = flags; a[2] = dz; a[3] = landA; a[4] = landB; a[5] = fpsOvr;
    if (!commandStatus(11, 0x86, a, 6, out, NULL) || out[0] != 0xaa) return 0;
    v4pSleepMs(60);
    return v4pReadPersist(&act, &rf, &rdz, &rla, &rlb, &rfps) &&
           act && rf == flags && rdz == dz && rla == landA && rlb == landB && rfps == fpsOvr;
}

static int v4pClearPersist(void)
{
    /* v1.13.00: persistent slot is 8 bytes; send the full clear frame. */
    Byte a[8] = {3, 0xFF, 0, 0, 0, 0, 0, 0}, out[80];
    int act = 1;
    if (!deviceAllowsSpiGen3()) return 0;
    if (!commandStatus(11, 0x86, a, 8, out, NULL) || out[0] != 0xaa) return 0;
    v4pSleepMs(60);
    return v4pReadPersist(&act, NULL, NULL, NULL, NULL, NULL) && !act;
}

static int v4pRestorePersist(int hadPrev, int prevAct, Byte pf, Byte pdz, Byte pla, Byte plb, Byte pfps)
{
    if (!hadPrev) return 1;
    return prevAct ? v4pWritePersist(pf, pdz, pla, plb, pfps) : v4pClearPersist();
}

static int v4pFpsModeToHz(int mode)
{
    switch (mode) {
    case 1: return 2000;
    case 2: return 4000;
    case 3: return 8000;
    case 4: return 16000;
    default: return 0;
    }
}

static int v4pSyncPersistFromLive(int setOc16k, int oc16kVal, int setFsOff, int fsOffVal, int setFps, int fpsVal)
{
    int pAct = 0, st = -1, r40 = 0, r56 = 0, r544 = 0, r66b = 0, r124d = 0, r2454 = 0;
    Byte pf = 0, pdz = 0, pla = 0, plb = 0, pfps = 0;
    Byte flags, dz, landA, landB, fpsOvr;
    if (!v4pReadPersistStatus(&pAct, &pf, &pdz, &pla, &plb, &pfps, &st)) {
        return st == 5 ? 1 : 0; /* only explicit unsupported (status 5) falls back to v1.05 RAM-only livehook */
    }
    if (!v4pSpiRead(0, 0x40, &r40) || !v4pSpiRead(0, 0x56, &r56) ||
        !v4pSpiRead(5, 0x44, &r544) || !v4pSpiRead(6, 0x6B, &r66b) ||
        !v4pSpiRead(12, 0x4D, &r124d) || !v4pSpiRead(24, 0x54, &r2454)) return 0;
    flags = (Byte)(((r40 & 0x80) ? 1 : 0) |
                   ((r56 == 0x0D) ? 2 : 0) |
                   ((r544 & 0x40) ? 4 : 0) |
                   ((setOc16k ? oc16kVal : (pAct && (pf & 0x08))) ? 8 : 0) |
                   ((setFsOff ? fsOffVal : (pAct && (pf & 0x10))) ? 16 : 0));
    dz = (Byte)(r66b & 0x3F);
    landA = (Byte)r124d;
    landB = (Byte)r2454;
    fpsOvr = (Byte)(setFps ? fpsVal : (pAct ? pfps : 0));
    return v4pWritePersist(flags, dz, landA, landB, fpsOvr);
}

static int v4pEnsureLock(int targetHz)
{
    int b40 = 0, b46 = 0, attempt, tmpHz;
    if (targetHz <= 0) targetHz = 8000;
    if (!v4pSpiRead(24, 0x40, &b40) || !v4pSpiRead(24, 0x46, &b46)) return 0;
    if ((targetHz >= 8000) ? (b40 == 0x41 && b46 == 0x80) : (b40 == 0x41)) return 1;
    /* Step down one divisor at a time; 1000 Hz uses the 2000 Hz bump channel (selector 1->0 recovery). */
    tmpHz = (targetHz >= 8000) ? 4000 : ((targetHz == 4000) ? 2000 : ((targetHz == 2000) ? 1000 : 2000));
    for (attempt = 0; attempt < 2; ++attempt) {
        writePollingChecked(tmpHz, NULL);
        v4pSleepMs(180);
        writePollingChecked(targetHz, NULL);
        v4pSleepMs(240);
        if (v4pSpiRead(24, 0x40, &b40) && v4pSpiRead(24, 0x46, &b46)) {
            if ((targetHz >= 8000) ? (b40 == 0x41 && b46 == 0x80) : (b40 == 0x41)) return 1;
        }
    }
    return 0;
}

static int v4pReadSetting(int key, int *v)
{
    int val = 0, val2 = 0, pAct = 0;
    Byte pf = 0, pdz = 0, pla = 0, plb = 0, pfps = 0;
    if (key == 2) {
        if (!v4pReadPersist(&pAct, &pf, &pdz, &pla, &plb, &pfps)) return 0;
        *v = (pAct && (pf & 0x08)) ? 4 : (pAct ? (int)pfps : 0);
        return 1;
    }
    if (key == 3 || key == 16) return 0; /* No PAW3950 13:48 Motion Sync or 13:4F High-DPI on Gen-3 */
    if (key == 4) {
        if (!v4pSpiRead(5, 0x44, &val)) return 0;
        *v = (val & 0x40) ? 0 : 1; /* 0 = Default (ON), 1 = Disabled (OFF) matching RazerConfig UI */
        return 1;
    }
    if (key == 5) {
        if (!v4pSpiRead(12, 0x4D, &val) || !v4pSpiRead(24, 0x54, &val2)) return 0;
        if (val == 0x00 && val2 == 0x00) *v = 0;
        else if (val == 0x02 && val2 == 0x02) *v = 1;
        else if (val == 0x02 && val2 == 0x20) *v = 2;
        else *v = -1;
        return 1;
    }
    if (key == 12) {
        if (!v4pSpiRead(0, 0x56, &val)) return 0;
        *v = (val == 0x00) ? 0 : (val == 0x0D ? 1 : -1);
        return 1;
    }
    if (key == 13) {
        if (!v4pSpiRead(0, 0x40, &val)) return 0;
        *v = (val >> 7) & 1;
        return 1;
    }
    if (key == 15) {
        if (!v4pSpiRead(6, 0x6B, &val)) return 0;
        val &= 0x3F;
        if (val == 0x00) *v = 0;
        else if (val == 0x20) *v = 1;
        else if (val == 0x28) *v = 2;
        else *v = -1;
        return 1;
    }
    return 0;
}

static int v4pWriteSetting(int key, int v)
{
    presetRollbackFailed = 0;
    if (key == 2) {
        int curHz, targetFps, tmpHz, ok, hadPrev = 0, prevAct = 0, isWired, curAsync;
        Byte pf = 0, pdz = 0, pla = 0, plb = 0, pfps = 0;
        unsigned char ovr = 0, oc16 = 0, fsOff = 0;
        PollingState ps;
        if (v < 0 || v >= V4P_FPS_PRESET_COUNT) return 0;
        if (!readPollingState(&ps) || ps.rate <= 0) return 0;
        curHz = ps.rate;
        targetFps = v4pFpsModeToHz(v);
        isWired = (connectedPid() == 0x00E5);
        {
            int pSt = -1;
            hadPrev = v4pReadPersistStatus(&prevAct, &pf, &pdz, &pla, &plb, &pfps, &pSt);
            if (!hadPrev) return 0; /* Gen-3 FPS decoupling requires Block_A102 Flash */
        }
        curAsync = (prevAct && (pf & 0x10)) ? 1 : 0;
        if (!v4pResolveSensorWriteParamsEx(curHz, targetFps, curAsync, isWired, &ovr, &oc16, &fsOff)) return 0;
        /* Preserve existing frameSyncOff (0x10) so 16K Async (flags=0x18) coexists cleanly. */
        ok = v4pSyncPersistFromLive(1, (int)oc16, 0, 0, 1, (int)ovr);
        if (!ok) return 0;
        tmpHz = (curHz == 8000) ? 4000 : ((curHz == 4000) ? 2000 : ((curHz == 2000) ? 1000 : 2000));
        if (!writePollingChecked(tmpHz, &ps)) {
            if (!v4pRestorePersist(hadPrev, prevAct, pf, pdz, pla, plb, pfps)) presetRollbackFailed = 1;
            return 0;
        }
        v4pSleepMs(180);
        ok = writePollingChecked(curHz, NULL);
        if (!ok) {
            v4pSleepMs(120);
            ok = writePollingChecked(curHz, NULL);
        }
        v4pSleepMs(240);
        if (!ok) {
            (void)v4pRestorePersist(hadPrev, prevAct, pf, pdz, pla, plb, pfps);
            presetRollbackFailed = 1;
        }
        return ok;
    }
    if (key == 3 || key == 16) return 0;
    if (key == 4) {
        int orig = 0;
        if (v != 0 && v != 1) return 0;
        if (!v4pSpiRead(5, 0x44, &orig)) return 0;
        if (!v4pSpiModifyBits(5, 0x44, 0x40, v == 0 ? 0x40 : 0x00)) return 0;
        if (!v4pSyncPersistFromLive(0, 0, 0, 0, 0, 0)) {
            if (!v4pSpiWriteVerified(5, 0x44, orig)) presetRollbackFailed = 1;
            return 0;
        }
        return 1;
    }
    if (key == 5) {
        static const Byte lA[3] = {0x00, 0x02, 0x02};
        static const Byte lB[3] = {0x00, 0x02, 0x20};
        int origA = 0, origB = 0;
        if (v < 0 || v >= V4P_LANDING_PRESET_COUNT) return 0;
        if (!v4pSpiRead(12, 0x4D, &origA) || !v4pSpiRead(24, 0x54, &origB)) return 0;
        if (!v4pSpiWriteVerified(12, 0x4D, lA[v])) return 0;
        if (!v4pSpiWriteVerified(24, 0x54, lB[v])) {
            if (!v4pSpiWriteVerified(12, 0x4D, origA)) presetRollbackFailed = 1;
            return 0;
        }
        if (!v4pSyncPersistFromLive(0, 0, 0, 0, 0, 0)) {
            int r1 = v4pSpiWriteVerified(12, 0x4D, origA);
            int r2 = v4pSpiWriteVerified(24, 0x54, origB);
            if (!r1 || !r2) presetRollbackFailed = 1;
            return 0;
        }
        return 1;
    }
    if (key == 12) {
        int cur = 0;
        if (v != 0 && v != 1) return 0;
        if (!v4pSpiRead(0, 0x56, &cur)) return 0;
        if (cur != 0x00 && cur != 0x0D) return 0;
        if (!v4pSpiWriteVerified(0, 0x56, v ? 0x0D : 0x00)) return 0;
        if (!v4pSyncPersistFromLive(0, 0, 0, 0, 0, 0)) {
            if (!v4pSpiWriteVerified(0, 0x56, cur)) presetRollbackFailed = 1;
            return 0;
        }
        return 1;
    }
    if (key == 13) {
        int orig = 0;
        if (v != 0 && v != 1) return 0;
        if (!v4pSpiRead(0, 0x40, &orig)) return 0;
        if (!v4pSpiModifyBits(0, 0x40, 0x80, v ? 0x80 : 0x00)) return 0;
        if (!v4pSyncPersistFromLive(0, 0, 0, 0, 0, 0)) {
            if (!v4pSpiWriteVerified(0, 0x40, orig)) presetRollbackFailed = 1;
            return 0;
        }
        return 1;
    }
    if (key == 15) {
        static const Byte dzVals[3] = {0x00, 0x20, 0x28};
        int orig = 0;
        if (v < 0 || v >= V4P_DEADZONE_PRESET_COUNT) return 0;
        if (!v4pSpiRead(6, 0x6B, &orig)) return 0;
        if (!v4pSpiModifyBits(6, 0x6B, 0x3F, dzVals[v])) return 0;
        if (!v4pSyncPersistFromLive(0, 0, 0, 0, 0, 0)) {
            if (!v4pSpiWriteVerified(6, 0x6B, orig)) presetRollbackFailed = 1;
            return 0;
        }
        return 1;
    }
    return 0;
}

static int v4pReadFrameSync(FrameSyncInfo *info)
{
    int b40 = 0, b41 = 0, b46 = 0, pidReg = 0, squal = 0, d0f = 0, d10 = 0;
    int pAct = 0, pSt = -1;
    Byte pf = 0, pdz = 0, pla = 0, plb = 0, pfps = 0;
    if (!info || !deviceAllowsSpiGen3()) return 0;
    memset(info, 0, sizeof *info);
    if (!v4pSpiRead(0, 0x00, &pidReg) || !v4pSpiRead(24, 0x40, &b40) ||
        !v4pSpiRead(24, 0x41, &b41) || !v4pSpiRead(24, 0x46, &b46)) return 0;
    info->v4QualityRead = v4pSpiRead(0, 0x07, &squal);
    info->v4DividersRead = v4pSpiRead(0, 0x0F, &d0f);
    if (!v4pSpiRead(0, 0x10, &d10)) info->v4DividersRead = 0;
    info->v4PersistRead = v4pReadPersistStatus(&pAct, &pf, &pdz, &pla, &plb, &pfps, &pSt);
    if (!info->v4PersistRead && pSt != 5) return 0;
    {
        PollingState ps;
        V4pLiveClass cls;
        int liveHz = (readPollingState(&ps) && ps.rate > 0) ? ps.rate : 8000;
        v4pClassifyLiveRegs((unsigned char)b40, (unsigned char)b41, (unsigned char)b46, 0, 0, liveHz, &cls);
        info->supported = 1;
        if (cls.fsEnabled) info->flags |= FS_FLAG_ENABLE;
        if (cls.locked) info->flags |= FS_FLAG_LOCKED | FS_FLAG_HW_ARMED;
        if (cls.allow8k) info->flags |= FS_FLAG_ALLOW_8K;
    }
    info->activeMode   = (unsigned char)b41;
    info->curP         = (unsigned char)d0f;
    info->wantP        = (unsigned char)d10;
    info->pNom         = (unsigned char)squal;
    info->pSpan        = (unsigned char)pidReg;
    info->ftUs         = (unsigned char)b40;
    info->lockStreak   = (unsigned char)b46;
    info->targetMargin = pAct ? pf : 0;
    info->activeRate   = pAct ? pfps : 0;
    info->slotUs       = (unsigned int)pAct;
    return 1;
}

static int v4pWriteFrameSyncConfig(int mode)
{
    int curHz = 0, effectiveHz, ok = 1;
    int hadPrev = 0, prevAct = 0, pSt = -1;
    Byte pf = 0, pdz = 0, pla = 0, plb = 0, pfps = 0;
    PollingState ps;
    if (!deviceAllowsSpiGen3() || mode < 0 || mode > 2) return 0;
    if (!readPollingState(&ps) || ps.rate <= 0) return 0;
    curHz = ps.rate;
    hadPrev = v4pReadPersistStatus(&prevAct, &pf, &pdz, &pla, &plb, &pfps, &pSt);
    if (!hadPrev && pSt != 5) return 0;
    if (mode == 0) {
        /* Turn OFF Frame Sync -> Free Async mode (preserve existing oc16k so flags=0x18 16K Async works) */
        int b7Unlocked = 0;
        if (curHz != 8000) return 0;
        if (!v4pSyncPersistFromLive(0, 0, 1, 1, 0, 0)) return 0;
        ok = 0;
        if (v4pSpiWriteVerified(24, 0x40, 0x00) &&
            v4pSpiWriteVerified(24, 0x41, 0x11) &&
            v4pSpiWriteVerified(24, 0x46, 0x00) &&
            (b7Unlocked = spi(1, 7, 0x40, 0x41, NULL)) &&
            v4pSpiWriteVerified(6, 0x53, 0x01) &&
            spi(1, 7, 0x40, 0x40, NULL)) {
            b7Unlocked = 0;
            ok = 1;
        }
        if (b7Unlocked) (void)spi(1, 7, 0x40, 0x40, NULL);
        if (!ok && !v4pRestorePersist(hadPrev, prevAct, pf, pdz, pla, plb, pfps)) presetRollbackFailed = 1;
        return ok;
    } else {
        int oc16k = (mode == 2);
        effectiveHz = oc16k ? 8000 : curHz;
        /* Anti-bounce: clear frameSyncOff in Flash FIRST, then verify/retrain 40-pulse lock */
        if (!v4pSyncPersistFromLive(1, oc16k, 1, 0, 0, 0)) return 0;
        if (!v4pCheckLockHealthy(effectiveHz) && !v4pEnsureLock(effectiveHz)) {
            if (!v4pRestorePersist(hadPrev, prevAct, pf, pdz, pla, plb, pfps)) presetRollbackFailed = 1;
            if (effectiveHz != curHz) (void)writePollingChecked(curHz, NULL);
            return 0;
        }
        ok &= v4pSpiWriteVerified(24, 0x41, oc16k ? 0x10 : 0x11);
        if (!ok) {
            if (!v4pRestorePersist(hadPrev, prevAct, pf, pdz, pla, plb, pfps)) presetRollbackFailed = 1;
            if (effectiveHz != curHz) (void)writePollingChecked(curHz, NULL);
        }
        return ok;
    }
}

static int v4pResetFrameSyncTelemetry(void)
{
    int curHz = 0, ok = 1, hadPrev = 0, prevAct = 0, pSt = -1;
    Byte pf = 0, pdz = 0, pla = 0, plb = 0, pfps = 0;
    PollingState ps;
    presetRollbackFailed = 0;
    if (!deviceAllowsSpiGen3()) return 0;
    if (!readPollingState(&ps) || ps.rate <= 0) return 0;
    curHz = ps.rate;
    hadPrev = v4pReadPersistStatus(&prevAct, &pf, &pdz, &pla, &plb, &pfps, &pSt);
    if (!hadPrev && pSt != 5) return 0;
    if (!v4pClearPersist()) return 0;
    if (!v4pEnsureLock(curHz)) {
        if (!v4pRestorePersist(hadPrev, prevAct, pf, pdz, pla, plb, pfps)) presetRollbackFailed = 1;
        return 0;
    }
    ok &= v4pSpiWriteVerified(24, 0x41, 0x11);
    ok &= v4pSpiModifyBits(0, 0x40, 0x80, 0x80);
    ok &= v4pSpiWriteVerified(0, 0x56, 0x00);
    ok &= v4pSpiModifyBits(5, 0x44, 0x40, 0x40);
    ok &= v4pSpiModifyBits(6, 0x6B, 0x3F, 0x28);
    ok &= v4pSpiWriteVerified(12, 0x4D, 0x02);
    ok &= v4pSpiWriteVerified(24, 0x54, 0x20);
    if (!ok) {
        if (!v4pRestorePersist(hadPrev, prevAct, pf, pdz, pla, plb, pfps)) presetRollbackFailed = 1;
        return 0;
    }
    return 1;
}


static int readStoredOn(int rx, int *rate, int *status)
{
    Byte args[2] = {1, 0}, out[80];
    int st = -1;
    if (!rx) return readPollingV2Fixed(1, 2, rate, status);
    if (!receiverCommandStatus(0, 0xc0, args, 2, out, &st)) {
        if (status) *status = st;
        return 0;
    }
    if (status) *status = 2;
    *rate = out[0] == 1 ? decodePollingV2Code(out[1]) : 0;
    return *rate != 0;
}

static int requiresSavedFF(int pid)
{
    return pid == 0x00B3 || pid == 0x00C3;
}

static int readPollingStoredV2(int *rate, int *useRx, int *outStatus)
{
    const RazerDeviceInfo *dev = lookupRazerDevice(connectedPid());
    /* 1F may mirror live state; require the saved value from FF itself. */
    int rx = requiresSavedFF(dev->pid), st = -1;
    if (!rate) return 0;
    *rate = 0;
    if (!readStoredOn(rx, rate, &st)) {
        if (rx || !isFallbackStatus(st) || !devHasCap(dev, DEV_RX_POLLING_PROXY) ||
            !readStoredOn(1, rate, &st)) {
            if (outStatus) *outStatus = st;
            return 0;
        }
        rx = 1;
    }
    if (useRx) *useRx = rx;
    if (outStatus) *outStatus = 2;
    return 1;
}

int readWirelessRateStored(int *rate)
{
    const RazerDeviceInfo *dev = lookupRazerDevice(connectedPid());
    if (!rate || !connectedPid() || !devHasCap(dev, DEV_WIRELESS) || devHasCap(dev, DEV_POLL_ONLY) ||
        dev->pollingProto == POLL_BT_FIXED || dev->pollingProto == POLL_PROFILE ||
        dev->pollingProto == POLL_STANDARD) return 0;
    return readPollingStoredV2(rate, NULL, NULL);
}

static int readPollingLegacy(int *result, int *status)
{
    Byte a[1] = {0}, out[80];
    int code;
    if (!result || !commandStatus(0, 0x85, a, 1, out, status)) return 0;
    code = out[0];
    if (code != 1 && code != 2 && code != 4 && code != 8) return 0;
    *result = 1000 / code;
    return 1;
}

/* The V4 HyperSpeed receiver addresses profile 1, not a V2 selector. */
static int readProfileRate(int *rate)
{
    Byte a[2]={1,0}, out[80];
    if (!commandStatus(0,0x8e,a,2,out,NULL) || out[0]!=1 ||
        (out[1]!=1 && out[1]!=2 && out[1]!=8)) return 0;
    *rate=1000/out[1];
    return 1;
}

/* Two slots: count, then [connected, PID high, PID low] per slot.
   Only the two directly observed V2 Dock pairings are enabled. */
static int dockPeer(void)
{
    Byte a[80]={0}, out[80];
    return commandStatus(0,0xbf,a,80,out,NULL) ? dockRatePeer(out) : 0;
}

/* Protocol order is model-specific, not a function of a responsive C0 alone.
   Reference: OpenRazer driver/razermouse_driver.c, read/write poll_rate.
   Use the documented 1K path first only for these known models. */
static int preferLegacyRate(int pid)
{
    switch (pid) {
    case 0x008D: case 0x008F: case 0x0090: case 0x0096: /* Naga */
    case 0x00A7: case 0x00A8: case 0x00B4: /* Naga V2 */
    case 0x0085: case 0x0099: case 0x00AA: case 0x00AB: /* Basilisk */
    case 0x00B9: case 0x00CB: case 0x00CC: case 0x00CD:
    case 0x00D3: case 0x00D4: case 0x00D6: case 0x00D7:
    case 0x0094: case 0x00E0: /* Orochi V2 receivers, not Bluetooth */
    case 0x00AF: case 0x00B0: case 0x00DA: case 0x00DB: /* Cobra */
    case 0x0077: case 0x0080: case 0x009A: /* Pro Click */
    case 0x00C7: case 0x00C8: case 0x00D0: case 0x00D1:
    case 0x009C: case 0x00A1: /* DeathAdder V2 */
    case 0x00A5: case 0x00A6: /* Viper V2 Pro */
    case 0x00B6: case 0x00B7: case 0x00C2: /* DeathAdder V3 Pro, not C3 */
    case 0x00C4: case 0x00C5: /* DeathAdder V3 HyperSpeed */
    case 0x00B8: case 0x00C0: case 0x00DE: case 0x00DF: /* Viper 1K */
        return 1;
    default: return 0;
    }
}

/* Some V2 firmwares require a second SET even though GET has no
   independent slot 1. Only Viper 8KHz uses FF without a saved GET.
   0x009E (Viper Mini SE USB, 1K POLL_AUTO) intentionally uses paired 1F
   SETs when V2 responds per OpenRazer; legacy fallback (old.len == 0)
   returns before pairedRateSet is consulted. */
static int pairedRateSet(int pid)
{
    switch (pid) {
    case 0x00E3: /* Basilisk V4 Pro dongle only; USB uses a single SET. */
    case 0x0091: case 0x009E: case 0x009F: case 0x00B2: case 0x00BE: case 0x00BF:
    case 0x00C1: case 0x00E5: case 0x00E6: return 1;
    default: return 0;
    }
}

static int v4PersistFirstRate(int pid)
{
    return pid == 0x00E5 || pid == 0x00E6;
}

/* A positive request length identifies V2. Never fall back after an
   ambiguous transport failure, or mix read and write protocols. */
static int readRatePath(const RazerDeviceInfo *dev, int *rate, int *len)
{
    int st = -1, first = preferLegacyRate(dev->pid);
    *len = 0;
    if (dev->pollingProto == POLL_PROFILE) return readProfileRate(rate);
    if (dev->pollingProto == POLL_STANDARD)
        return readPollingLegacy(rate, &st) && rateOptionAllowed(dev->pid, *rate);
    if (devHasCap(dev, DEV_POLL_ONLY) || dev->pid == 0x00EB) {
        int size = (dev->pid == 0x00E2 || dev->pid == 0x00E3) ? 1 : 2;
        if (!readPollingV2Fixed(0, size, rate, &st) || *rate > dev->maxPollingHz ||
            !rateOptionAllowed(dev->pid, *rate)) return 0;
        *len = size;
        return 1;
    }
    if (first) {
        if (readPollingLegacy(rate, &st)) return 1;
        if (!isFallbackStatus(st)) return 0;
    }
    if (readPollingV2Ex(0, rate, len, &st)) return 1;
    if (first || dev->pollingProto == POLL_V2_ONLY || !isFallbackStatus(st)) return 0;
    return readPollingLegacy(rate, NULL);
}

int readPollingState(PollingState *p)
{
    const RazerDeviceInfo *dev;
    if (!p) return 0;
    memset(p, 0, sizeof *p);
    p->pid = connectedPid();
    if (!p->pid) return 0;
    dev = lookupRazerDevice(p->pid);
    if (dev->pollingProto == POLL_BT_FIXED) { p->rate = 125; return 1; }
    if (p->pid==0x00F1 && !(p->pairedPid=dockPeer())) return 0;
    if (!readRatePath(dev, &p->rate, &p->len)) return 0;
    if (p->pairedPid && dockPeer()!=p->pairedPid) return 0;
    if (p->len && (devHasCap(dev, DEV_WIRELESS) || p->pid == 0x00E5) && !devHasCap(dev, DEV_POLL_ONLY)) {
        int st = -1;
        if (!readPollingStoredV2(&p->stored, &p->rx, &st) && !isFallbackStatus(st)) return 0;
    }
    return 1;
}

int probePollingCapabilities(int *hasV2, int *hasV2Stored)
{
    PollingState p;
    int ok = readPollingState(&p);
    if (hasV2) *hasV2 = p.len != 0;
    if (hasV2Stored) *hasV2Stored = p.stored != 0;
    return ok;
}

static int pollingRead(int *result)
{
    int len;
    const RazerDeviceInfo *dev = lookupRazerDevice(connectedPid());
    if (!connectedPid() || !result) return 0;
    if (dev->pollingProto == POLL_BT_FIXED) { *result = 125; return 1; }
    if (dev->pid==0x00F1) {
        PollingState p;
        if (!readPollingState(&p) || !p.pairedPid) return 0;
        *result=p.rate;
        return 1;
    }
    return readRatePath(dev, result, &len);
}

static int setRateCode(int rx, int selector, int code)
{
    Byte a[2] = {(Byte)selector, (Byte)code}, out[80];
    return rx ? receiverCommandStatus(0, 0x40, a, 2, out, NULL)
              : commandStatus(0, 0x40, a, 2, out, NULL);
}

/* Baseline and verification use the same transport and selector. Never
   resend an unacknowledged request. Restore acknowledged slot 1 writes
   on non-convergence even when its readback is stale. A lost ACK, in
   contrast, needs evidence of the new value before a compensating SET. */
static void restorePolling(const PollingState *prior, int target, int secondSent, int secondAck)
{
    int live = 0, stored = 0, restored = 0;
    if (connectedPid() != prior->pid) return;
    if (v4PersistFirstRate(prior->pid) && !prior->pairedPid) {
        int want = prior->stored ? prior->stored : prior->rate;
        int wantCode = encodePollingV2Code(want);
        if (!wantCode) return;
        if (prior->stored &&
            ((readPollingV2Fixed(0, prior->len, &live, NULL) && live != want) ||
             (secondAck || (readStoredOn(prior->rx, &stored, NULL) && stored == target && stored != want))))
            (void)setRateCode(0, 1, wantCode);
        if (readPollingV2Fixed(0, prior->len, &live, NULL) && live != want) {
            (void)setRateCode(0, 0, wantCode);
            (void)readPollingV2Fixed(0, prior->len, &live, NULL);
        }
        if (prior->stored) (void)readStoredOn(prior->rx, &stored, NULL);
        return;
    }
    if (readPollingV2Fixed(0, prior->len, &live, NULL) &&
        live == target && live != prior->rate &&
        (!prior->pairedPid || dockPeer()==prior->pairedPid)) {
        int code=encodePollingV2Code(prior->rate);
        if (prior->pairedPid) (void)setDockRateForPeer(prior->pairedPid,code);
        else (void)setRateCode(0,0,code);
        restored = 1;
    }
    if (secondSent && prior->stored) {
        if (prior->stored != target &&
            (secondAck || (readStoredOn(prior->rx, &stored, NULL) && stored == target)))
            (void)setRateCode(prior->rx, 1, encodePollingV2Code(prior->stored));
    } else if (secondSent && (restored || secondAck) && pairedRateSet(prior->pid)) {
        int rcode = encodePollingV2Code(prior->rate);
        if (rcode) (void)setRateCode(prior->pid == 0x0091, 1, rcode);
    }
    (void)readPollingV2Fixed(0, prior->len, &live, NULL);
    if (prior->stored) (void)readStoredOn(prior->rx, &stored, NULL);
}

int writePollingChecked(int value, const PollingState *baseline)
{
    PollingState old;
    const RazerDeviceInfo *dev = findKnownRazerDevice(connectedPid());
    int attempt, pair, actual = 0, stored = 0;
    int code = encodePollingV2Code(value);
    if (!dev || dev->pollingProto == POLL_BT_FIXED || !code || value > dev->maxPollingHz ||
        !rateOptionAllowed(dev->pid,value)) return 0;
    if (!readPollingState(&old) || old.pid != dev->pid) return 0;
    if (baseline && (baseline->pid != old.pid || baseline->len != old.len ||
        baseline->pairedPid != old.pairedPid || baseline->rx != old.rx || !!baseline->stored != !!old.stored ||
        (baseline->rate != old.rate && value != old.rate) ||
        (baseline->stored != old.stored && value != old.stored))) return 0;
    if (dev->pollingProto==POLL_PROFILE) {
        Byte args[2]={1,(Byte)(1000/value)}, out[80];
        if (old.rate==value) return 1;
        (void)commandStatus(0,0x0e,args,2,out,NULL);
        return readProfileRate(&actual) && actual==value;
    }
    if (!old.len) {
        Byte args[1], out[80];
        if (value > 1000) return 0;
        if (old.rate == value) return 1;
        args[0] = (Byte)(1000 / value);
        /* Single SET: a fresh matching readback can resolve a lost ACK (up to 6 retries for RF). */
        (void)commandStatus(0, 5, args, 1, out, NULL);
        for (attempt = 0; attempt < 6; ++attempt) {
            if (readPollingLegacy(&actual, NULL) && actual == value) return 1;
        }
        return 0;
    }
    if (requiresSavedFF(dev->pid) && (!old.rx || !old.stored)) return 0;
    if (old.rate == value && (!old.stored || old.stored == value)) return 1;
    if (v4PersistFirstRate(old.pid) && !old.pairedPid) {
        int bump = (code == 4) ? 2 : 4;
        if (!setRateCode(0, 1, code)) {
            restorePolling(&old, value, 1, 0);
            return 0;
        }
        for (attempt = 0; attempt < 6; ++attempt) {
            if (readPollingV2Fixed(0, old.len, &actual, NULL) && actual == value &&
                (!old.stored || (readStoredOn(old.rx, &stored, NULL) && stored == value)))
                return 1;
        }
        /* Semi-synced recovery: bump runtime to a neighbor rate so selector=1 commits to Flash. */
        if (setRateCode(0, 0, bump)) {
            int bumpAck = setRateCode(0, 1, code);
            if (bumpAck) {
                for (attempt = 0; attempt < 6; ++attempt) {
                    if (readPollingV2Fixed(0, old.len, &actual, NULL) && actual == value &&
                        (!old.stored || (readStoredOn(old.rx, &stored, NULL) && stored == value)))
                        return 1;
                }
            }
            restorePolling(&old, value, 1, bumpAck);
        } else {
            restorePolling(&old, value, 1, 0);
        }
        return 0;
    }
    pair = old.stored || pairedRateSet(old.pid);
    if (!(old.pairedPid ? setDockRateForPeer(old.pairedPid,code) : setRateCode(0,0,code))) {
        restorePolling(&old, value, 0, 0);
        return 0;
    }
    if (pair && !setRateCode(old.rx || old.pid == 0x0091, 1, code)) {
        restorePolling(&old, value, 1, 0);
        return 0;
    }
    for (attempt = 0; attempt < 4; ++attempt) {
        if (old.pairedPid && dockPeer()!=old.pairedPid) return 0;
        if (readPollingV2Fixed(0, old.len, &actual, NULL) && actual == value &&
            (!old.stored || (readStoredOn(old.rx, &stored, NULL) && stored == value)))
            return !old.pairedPid || dockPeer()==old.pairedPid;
    }
    restorePolling(&old, value, pair, pair);
    return 0;
}

static int lodMode(Byte out[80])
{
    Byte a[4] = {0, 4, 0, 0};
    return commandStatus(11, 0x8b, a, 4, out, NULL) &&
           out[0] == 0 && out[1] == 4 &&
           (out[2] == 4 || (out[2] == 0 && out[3] <= 2) || (out[2] == 1 && out[3] <= 2));
}

static int deviceAllowsAsymLod(void)
{
    const RazerDeviceInfo *dev = findKnownRazerDevice(connectedPid());
    return !dev || devHasCap(dev, DEV_ASYM_LOD_26);
}

static int lodPair(Byte out[80], int *outStatus)
{
    Byte a[11] = {0, 4};
    int st = -1;
    if (!commandStatus(11, 0x85, a, 11, out, &st)) {
        if (outStatus) *outStatus = st;
        return 0;
    }
    if (out[0] == 0 && out[1] == 4) {
        if (out[2] == 4 && out[3] <= out[4] && out[4] <= 25 && out[5] <= 25 && out[4] > out[5]) {
            out[3] = out[4];
            out[4] = out[5];
            if (outStatus) *outStatus = 2;
            return 1;
        }
        if (out[3] <= 25 && out[4] <= 25) {
            if (outStatus) *outStatus = 2;
            return 1;
        }
    }
    if (outStatus) *outStatus = 2;
    return 0;
}

static int writeLodPair(int liftIdx, int landIdx, Byte out[80])
{
    Byte a11[11] = {0, 4, (Byte)liftIdx, (Byte)landIdx};
    Byte a4[4] = {0, 4, (Byte)liftIdx, (Byte)landIdx};
    int st = -1;
    if (commandStatus(11, 5, a11, 11, out, &st)) return 1;
    if (st == 5) return commandStatus(11, 5, a4, 4, out, NULL);
    return 0;
}

int probeLodAsymSupported(void)
{
    Byte out[80];
    if (!deviceAllowsAsymLod()) return 0;
    return lodPair(out, NULL);
}

static int readLod(int key, int *v)
{
    Byte out[80];
    if (key == 1 && deviceIsPmw3389()) {
        int val = 0;
        if (!spi(2, 0, 0x63, 0, &val) || (val != 2 && val != 3)) return 0;
        *v = (val == 2) ? 0 : 2;
        return 1;
    }
    if (!lodMode(out)) return 0;
    if (key == 1) {
        *v = out[2] == 4 ? 3 : (out[2] == 1 ? out[3] : -1);
        return 1;
    }
    if (!deviceAllowsAsymLod()) return 0;
    if (!lodPair(out, NULL) || out[3] <= out[4]) return 0;
    *v = ((out[3] + 1) << 8) | (out[4] + 1);
    return 1;
}

typedef struct { int mode, sym, lift, land, pairKnown; } LodSnapshot;

static int lodRollbackFailed = 0;

int lastLodRollbackFailed(void)
{
    return lodRollbackFailed;
}

void clearLodRollbackFailed(void)
{
    lodRollbackFailed = 0;
}

static int readLodSnapshot(LodSnapshot *s, int allowUnsupportedPair)
{
    Byte out[80];
    int st = -1;
    if (!lodMode(out)) return 0;
    s->mode = out[2];
    s->sym = s->mode == 1 ? out[3] : 0;
    s->lift = s->land = 0;
    s->pairKnown = lodPair(out, &st);
    if (!s->pairKnown) {
        return allowUnsupportedPair && (s->mode == 1 || s->mode == 0) &&
               isFallbackStatus(st);
    }
    s->lift = out[3];
    s->land = out[4];
    return 1;
}

static int sameLodMode(const LodSnapshot *a, const LodSnapshot *b)
{
    return a->mode == b->mode && a->sym == b->sym;
}

static int sameLodPair(const LodSnapshot *a, const LodSnapshot *b)
{
    return a->pairKnown == b->pairKnown &&
        (!a->pairKnown || (a->lift == b->lift && a->land == b->land));
}

static int restoreLod(const LodSnapshot *before, const LodSnapshot *target,
                      int attemptedMode, int attemptedPair)
{
    LodSnapshot now;
    Byte out[80], a[4] = {0, 4, 0, 0};
    int allowMissingPair = !before->pairKnown || before->mode == 1;
    if (!readLodSnapshot(&now, allowMissingPair)) return 0;
    if (!sameLodMode(&now, before) &&
        !(attemptedMode && sameLodMode(&now, target))) return 0;
    if (before->mode == 4 && !sameLodPair(&now, before) &&
        !(attemptedPair && sameLodPair(&now, target))) return 0;
    if (before->pairKnown && !sameLodPair(&now, before) && now.mode == 4 && before->lift > before->land) {
        (void)writeLodPair(before->lift, before->land, out);
        if (!readLodSnapshot(&now, 0) || (!sameLodMode(&now, before) && !sameLodMode(&now, target))) return 0;
        if (!sameLodPair(&now, before) && !sameLodPair(&now, target)) return 0;
    }
    if (!sameLodMode(&now, before)) {
        a[2] = (Byte)before->mode; a[3] = (Byte)before->sym;
        (void)commandStatus(11, 11, a, 4, out, NULL);
    }
    if (!readLodSnapshot(&now, allowMissingPair) || !sameLodMode(&now, before)) return 0;
    if (before->mode == 1) return 1;
    return sameLodPair(&now, before);
}

static int setLod(int key, int v)
{
    Byte a[4] = {0, 4, 1, 0}, out[80];
    LodSnapshot before, target, now;
    int lift = v >> 8, land = v & 255, st = -1;
    int attemptedCalib = 0, attemptedMode = 0, attemptedPair = 0;
    lodRollbackFailed = 0;
    if (key == 1 && (v < 0 || v > 2)) return 0;
    if (key == 1 && deviceIsPmw3389()) {
        int cur = 0, next, chk = 0;
        if (v != 0 && v != 2) return 0;
        if (!spi(2, 0, 0x63, 0, &cur) || (cur != 2 && cur != 3)) return 0;
        next = (v == 0) ? 2 : 3;
        return (next == cur || spi(1, 0, 0x63, next, &chk)) &&
               spi(2, 0, 0x63, 0, &chk) && chk == next;
    }
    if (key == 10 && (!deviceAllowsAsymLod() || lift < 2 || lift > 26 || land < 1 || land >= lift)) return 0;
    if (!readLodSnapshot(&before, key == 1)) return 0;
    target = before;
    target.mode = key == 1 ? 1 : 4;
    target.sym = key == 1 ? v : 0;
    if (key == 10) { target.lift = lift - 1; target.land = land - 1; }
    if (sameLodMode(&before, &target) && sameLodPair(&before, &target)) return 1;
    if (commandStatus(11, 3, a, 3, out, &st)) {
        attemptedCalib = 1;
    } else if (!(st == 5 || st == 3)) {
        attemptedCalib = 1;
        goto recover;
    }
    a[2] = (Byte)target.mode; a[3] = (Byte)target.sym;
    attemptedMode = 1;
    st = -1;
    if (!commandStatus(11, 11, a, 4, out, &st)) {
        if (!(st == 3 && sameLodMode(&before, &target))) goto recover;
    }
    if (key == 10) {
        attemptedPair = 1;
        if (!writeLodPair(target.lift, target.land, out)) goto recover;
    }
    if (readLodSnapshot(&now, !before.pairKnown) && sameLodMode(&now, &target) &&
        (key == 1 || sameLodPair(&now, &target))) return 1;
recover:
    if (before.mode == 0) {
        if (attemptedCalib || attemptedMode || attemptedPair) lodRollbackFailed = 1;
        return 0;
    }
    if (!restoreLod(&before, &target, attemptedMode, attemptedPair)) lodRollbackFailed = 1;
    return 0;
}

/* Native angle and dynamic settings support current-state selector 0
   and profile selector 1. A persistent write must agree with both. */
static int sensorNative(int key, int selector, int *v)
{
    Byte a[3] = {0}, out[80];
    int cmd = key == 6 ? 0x90 : key == 7 ? 0x94 : 0x91;
    a[0] = (Byte)selector;
    if (!commandStatus(11, cmd, a, key == 7 ? 3 : 2, out, NULL) || out[0] != selector) return 0;
    if (key == 7) {
        if (out[1] == 0) { *v = 0; return 1; }
        int angle = out[2] < 128 ? out[2] : out[2] - 256;
        if (out[1] != 1 || angle < -44 || angle > 44) return 0;
        *v = angle;
    } else {
        if (out[1] > (key == 6 ? 1 : 3)) return 0;
        *v = out[1];
    }
    return 1;
}

int readReceiverSlots(int *bitmap)
{
    Byte a[1] = {0}, out[80];
    if (!bitmap || !receiverCommandStatus(0, 0xba, a, 1, out, NULL)) return 0;
    *bitmap = out[0];
    return 1;
}

int readReceiverSlotVersions(Byte ver[8])
{
    Byte a[8] = {0}, out[80];
    if (!ver || !receiverCommandStatus(0, 0x93, a, 8, out, NULL)) return 0;
    memcpy(ver, out, 8);
    return 1;
}

static int readReceiverLed(int *v)
{
    Byte a[3] = {0}, out[80];
    int pid = connectedPid();
    if (!devHasCap(lookupRazerDevice(pid), DEV_RX_LED)) return 0;
    if (pid == 0x00E6) {
        if (!receiverCommandStatus(7, 0x95, a, 3, out, NULL) || out[0] > 3) return 0;
        *v = out[0];
        return 1;
    }
    if (!receiverCommandStatus(7, 0x90, a, 1, out, NULL) || out[0] > 3) return 0;
    *v = out[0];
    return 1;
}

static int writeReceiverLed(int v)
{
    Byte a[3] = {0}, out[80];
    int cur, pid = connectedPid();
    if (!devHasCap(lookupRazerDevice(pid), DEV_RX_LED)) return 0;
    if (v < 0 || v > 3 || !readReceiverLed(&cur)) return 0;
    if (cur == v) return 1;
    if (pid == 0x00E6) {
        if (!receiverCommandStatus(7, 0x95, a, 3, out, NULL)) return 0;
        a[0] = (Byte)v; a[1] = out[1]; a[2] = out[2];
        if (!receiverCommandStatus(7, 0x15, a, 3, out, NULL)) return 0;
        return readReceiverLed(&cur) && cur == v;
    }
    a[0] = (Byte)v;
    if (!receiverCommandStatus(7, 0x10, a, 1, out, NULL)) return 0;
    return readReceiverLed(&cur) && cur == v;
}

int readSetting(int key, int *v)
{
    Byte a[2] = {0}, out[80];
    int raw[3];
    if (!v) return 0;
    if (key == 14) return readReceiverLed(v);
    if (deviceAllowsSpiGen3() && ((key >= 2 && key <= 5) || key == 12 || key == 13 || key == 15 || key == 16)) return v4pReadSetting(key, v);
    if (key == 12 || key == 13) {
        int val;
        if (deviceIsPmw3389()) {
            if (key == 12) {
                if (!spi(2, 0, 0x42, 0, &val)) return 0;
                *v = (val >> 7) & 1;
                return 1;
            }
            if (!spi(2, 0, 0x10, 0, &val)) return 0;
            *v = ((val & 0x20) == 0);
            return 1;
        }
        if (!(key == 13 ? deviceAllowsSpiRest() : deviceAllowsSpi()) || !spi(2, 0, key == 12 ? 0x56 : 0x40, 0, &val)) return 0;
        *v = key == 13 ? ((val >> 7) & 1) : (val == 0 ? 0 : val == 13 ? 1 : -1);
        return 1;
    }
    if (key == 7 && deviceIsPmw3389()) {
        int val = 0;
        if (!spi(2, 0, 0x11, 0, &val)) return 0;
        val = (val < 128) ? val : val - 256;
        if (val < -30 || val > 30) return 0;
        *v = val;
        return 1;
    }
    if (key == 0) return pollingRead(v);
    if (key == 1 || key == 10) return readLod(key, v);
    if (presetForKey(key)) {
        const Preset *p = presetForKey(key);
        int okCap = key == 2 ? deviceAllowsSpiFps() : key == 3 ? deviceAllowsSpiSync() : deviceAllowsSpi();
        if (!okCap || !readFields(p, raw)) return 0;
        *v = presetIndex(p, raw);
        return 1;
    }
    if (key == 6 || key == 7 || key == 11) return sensorNative(key, 0, v);
    if (key != 8 && key != 9) return 0;
    {
        const RazerDeviceInfo *dev = lookupRazerDevice(connectedPid());
        if (!devHasCap(dev, DEV_BATTERY) || devHasCap(dev, DEV_POLL_ONLY)) return 0;
    }
    if (!commandStatus(7, key == 8 ? 0x83 : 0x81, a, key == 8 ? 2 : 1, out, NULL)) return 0;
    if (key == 8) {
        int sec = be16(out);
        if (sec > SLEEP_MAX_SECONDS) return 0;
        *v = sec;
    } else {
        int pct = (out[0] * 100 + 127) / 255;
        if (pct < BATTERY_LOW_MIN || pct > BATTERY_LOW_MAX) return 0;
        *v = pct;
    }
    return 1;
}

int writeSetting(int key, int v)
{
    Byte a[3] = {0}, out[80];
    int old, stored, actual;
    if (!findKnownRazerDevice(connectedPid())) return 0;
    if (key == 14) return writeReceiverLed(v);
    if (deviceAllowsSpiGen3() && ((key >= 2 && key <= 5) || key == 12 || key == 13 || key == 15 || key == 16)) return v4pWriteSetting(key, v);
    if (key == 12 || key == 13) {
        int cur, next, check, reg = key == 12 ? 0x56 : 0x40;
        if (deviceIsPmw3389()) {
            if (v != 0 && v != 1) return 0;
            if (key == 12) {
                if (!spi(2, 0, 0x42, 0, &cur)) return 0;
                next = (cur & 0x7F) | (v << 7);
                return (next == cur || spi(1, 0, 0x42, next, &check)) &&
                       spi(2, 0, 0x42, 0, &check) && check == next;
            }
            if (!spi(2, 0, 0x10, 0, &cur)) return 0;
            next = v ? (cur & ~0x20) : (cur | 0x20);
            return (next == cur || spi(1, 0, 0x10, next, &check)) &&
                   spi(2, 0, 0x10, 0, &check) && check == next;
        }
        if (!(key == 13 ? deviceAllowsSpiRest() : deviceAllowsSpi()) || (v != 0 && v != 1) || !spi(2, 0, reg, 0, &cur)) return 0;
        if (key == 12 && cur != 0 && cur != 13) return 0;
        next = key == 12 ? (v ? 13 : 0) : ((cur & 127) | (v << 7));
        return (next == cur || spi(1, 0, reg, next, &check)) &&
               spi(2, 0, reg, 0, &check) && check == next;
    }
    if (key == 7 && deviceIsPmw3389()) {
        int cur = 0, next, check = 0;
        if (v < -30 || v > 30) return 0;
        if (!spi(2, 0, 0x11, 0, &cur)) return 0;
        next = v & 0xFF;
        return (next == cur || spi(1, 0, 0x11, next, &check)) &&
               spi(2, 0, 0x11, 0, &check) && check == next;
    }
    if (key == 1 || key == 10) return setLod(key, v);
    if (presetForKey(key)) {
        int okCap = key == 2 ? deviceAllowsSpiFps() : key == 3 ? deviceAllowsSpiSync() : deviceAllowsSpi();
        return okCap && applyPreset(presetForKey(key), v);
    }
    if (key == 0) return writePollingChecked(v, NULL);
    if (key == 8 || key == 9) {
        const RazerDeviceInfo *dev = lookupRazerDevice(connectedPid());
        if (!devHasCap(dev, DEV_BATTERY) || devHasCap(dev, DEV_POLL_ONLY)) return 0;
        if (key == 8 && (v < 0 || v > SLEEP_MAX_SECONDS)) return 0;
        if (key == 9 && (v < BATTERY_LOW_MIN || v > BATTERY_LOW_MAX)) return 0;
    }
    if (!readSetting(key, &old)) return 0;
    if (key == 6 || key == 7 || key == 11) {
        if ((key == 6 && (v < 0 || v > 1)) || (key == 7 && (v < -44 || v > 44)) ||
            (key == 11 && (v < 0 || v > 3))) return 0;
        if (!sensorNative(key, 1, &stored)) return 0;
        if (old == v && stored == v) return 1;
        a[0] = 1; a[1] = (Byte)(key == 7 ? (v != 0) : v); a[2] = (Byte)v;
        if (!commandStatus(11, key == 6 ? 0x10 : key == 7 ? 0x14 : 0x11, a, key == 7 ? 3 : 2, out, NULL)) return 0;
        return sensorNative(key, 1, &stored) && stored == v &&
               sensorNative(key, 0, &actual) && actual == v;
    }
    if (old == v) return 1;
    if (key == 8) { a[0] = (Byte)(v >> 8); a[1] = (Byte)v; }
    else if (key == 9) a[0] = (Byte)((v * 255 + 50) / 100);
    else return 0;
    if (!commandStatus(7, key == 8 ? 3 : 1, a, key == 8 ? 2 : 1, out, NULL)) return 0;
    return readSetting(key, &actual) && actual == v;
}

static int validCurveFloat(float v)
{
    return (v == v) && v >= 0.10f && v <= 5.00f;
}

static int curveThresholdSelector(int selector, int mode, int *v)
{
    Byte a[3], out[80];
    if (mode < 0 || mode > 3 || !v) return 0;
    a[0] = (Byte)selector; a[1] = (Byte)mode; a[2] = 0;
    if (!commandStatus(11, 0x92, a, 3, out, NULL) || out[0] != (Byte)selector ||
        out[1] != (Byte)mode || out[2] > CURVE_MAX_THRESHOLD) return 0;
    *v = out[2];
    return 1;
}

int readCurveThreshold(int mode, int *v)
{
    return curveThresholdSelector(0, mode, v);
}

int writeCurveThreshold(int mode, int v)
{
    Byte a[3], out[80];
    int cur, stored, origCur, origStored;
    if (mode < 0 || mode > 3 || v < 0 || v > CURVE_MAX_THRESHOLD || !findKnownRazerDevice(connectedPid())) return 0;
    if (!curveThresholdSelector(0, mode, &origCur) || !curveThresholdSelector(1, mode, &origStored)) return 0;
    if (origCur == v && origStored == v) return 1;
    a[0] = 1; a[1] = (Byte)mode; a[2] = (Byte)v;
    if (!commandStatus(11, 0x12, a, 3, out, NULL)) {
        if (curveThresholdSelector(1, mode, &stored) && stored != origStored) {
            a[0] = 1; a[1] = (Byte)mode; a[2] = (Byte)origStored;
            (void)commandStatus(11, 0x12, a, 3, out, NULL);
        }
        return 0;
    }
    a[0] = 0; a[1] = (Byte)mode; a[2] = (Byte)v;
    if (commandStatus(11, 0x12, a, 3, out, NULL) &&
        curveThresholdSelector(1, mode, &stored) && stored == v &&
        curveThresholdSelector(0, mode, &cur) && cur == v)
        return 1;
    a[0] = 1; a[1] = (Byte)mode; a[2] = (Byte)origStored;
    (void)commandStatus(11, 0x12, a, 3, out, NULL);
    a[0] = 0; a[1] = (Byte)mode; a[2] = (Byte)origCur;
    (void)commandStatus(11, 0x12, a, 3, out, NULL);
    return 0;
}

int readCustomCurve(float pts[CURVE_POINTS])
{
    Byte a[69], out[80];
    int start, chunk, i;
    if (!pts || !findKnownRazerDevice(connectedPid())) return 0;
    for (start = 0; start < CURVE_POINTS; start += 16) {
        chunk = CURVE_POINTS - start;
        if (chunk > 16) chunk = 16;
        memset(a, 0, sizeof a);
        a[0] = 0; a[1] = 3; a[2] = CURVE_POINTS; a[3] = (Byte)start; a[4] = (Byte)chunk;
        if (!commandStatus(11, 0x93, a, 5 + chunk * 4, out, NULL)) return 0;
        if (out[0] != 0 || out[1] != 3 || out[2] != CURVE_POINTS || out[3] != (Byte)start || out[4] != (Byte)chunk) return 0;
        for (i = 0; i < chunk; i++) {
            float fv;
            memcpy(&fv, out + 5 + i * 4, 4);
            if (!validCurveFloat(fv)) return 0;
            pts[start + i] = fv;
        }
    }
    return 1;
}

static int curveRestoreFailed = 0;

int lastCurveRestoreFailed(void)
{
    return curveRestoreFailed;
}

void clearCurveRestoreFailed(void)
{
    curveRestoreFailed = 0;
}

static int restoreCurveMode(int prevMode)
{
    Byte a[2], out[80];
    int actual = -1;
    if (prevMode == 3) return 1;
    a[0] = 0; a[1] = (Byte)prevMode;
    if (!commandStatus(11, 0x11, a, 2, out, NULL)) return 0;
    return sensorNative(11, 0, &actual) && actual == prevMode;
}

static int sendCustomCurveChunks(const float pts[CURVE_POINTS], int *wrote, int stopOnError)
{
    Byte a[69], out[80];
    int start, chunk, i;
    for (start = 0; start < CURVE_POINTS; start += 16) {
        chunk = CURVE_POINTS - start;
        if (chunk > 16) chunk = 16;
        a[0] = 1; a[1] = 3; a[2] = CURVE_POINTS; a[3] = (Byte)start; a[4] = (Byte)chunk;
        for (i = 0; i < chunk; i++) memcpy(a + 5 + i * 4, &pts[start + i], 4);
        if (wrote) *wrote = 1;
        if (!commandStatus(11, 0x13, a, 5 + chunk * 4, out, NULL) && stopOnError) return 0;
    }
    return 1;
}

int writeCustomCurve(const float pts[CURVE_POINTS])
{
    Byte a[2], out[80];
    float orig[CURVE_POINTS], verify[CURVE_POINTS];
    int i, prevMode = -1, wrote = 0, ok = 0;
    curveRestoreFailed = 0;
    if (!pts || !findKnownRazerDevice(connectedPid())) return 0;
    for (i = 0; i < CURVE_POINTS; i++) {
        if (!validCurveFloat(pts[i])) return 0;
    }
    if (!sensorNative(11, 0, &prevMode) || prevMode < 0 || prevMode > 3) return 0;
    if (!readCustomCurve(orig)) return 0;
    a[0] = 0; a[1] = 3;
    if (!commandStatus(11, 0x11, a, 2, out, NULL)) goto cleanup;
    if (!sendCustomCurveChunks(pts, &wrote, 1)) goto cleanup;
    if (!readCustomCurve(verify) || memcmp(verify, pts, CURVE_POINTS * sizeof(float)) != 0) goto cleanup;
    ok = 1;
cleanup:
    if (!ok && wrote) {
        (void)sendCustomCurveChunks(orig, NULL, 0);
        if (!readCustomCurve(verify) || memcmp(verify, orig, CURVE_POINTS * sizeof(float)) != 0)
            curveRestoreFailed = 1;
    }
    if (!restoreCurveMode(prevMode) && !restoreCurveMode(prevMode)) {
        curveRestoreFailed = 1;
        return 0;
    }
    return ok && !curveRestoreFailed;
}

int frameSyncIsD2Mode(unsigned char modeId)
{
    return modeId == 0x02 || modeId == 0x05 || modeId == 0x08 || modeId == 0x0B;
}

int readFrameSync(FrameSyncInfo *info)
{
    Byte a[25], out[80];
    int st = 0;
    if (deviceAllowsSpiGen3()) return v4pReadFrameSync(info);
    if (!info || !deviceAllowsSpi()) return 0;
    memset(info, 0, sizeof *info);
    memset(a, 0, sizeof a);
    a[0] = 0x11;
    if (!commandStatus(11, 0x86, a, 25, out, &st) || out[0] != 0xAA) return 0;
    info->supported    = 1;
    info->flags        = out[1];
    info->targetMargin = out[2];
    info->lockStreak   = out[3];
    info->curP         = out[4];
    info->wantP        = out[5];
    info->lastErrUs    = (int)(short)((unsigned short)out[6] | ((unsigned short)out[7] << 8));
    info->p2pErrUs     = (unsigned int)out[8]  | ((unsigned int)out[9]  << 8);
    info->adjustCnt    = (unsigned int)out[10] | ((unsigned int)out[11] << 8);
    info->faultTotal   = (unsigned int)out[12] | ((unsigned int)out[13] << 8);
    info->slotUs       = (unsigned int)out[14] | ((unsigned int)out[15] << 8);
    info->lastEdgeUs   = (unsigned int)out[16] | ((unsigned int)out[17] << 8);
    info->lastReadUs   = (unsigned int)out[18] | ((unsigned int)out[19] << 8);
    info->pNom         = out[20];
    info->ftUs         = out[21];
    info->activeRate   = out[22];
    info->pSpan        = out[23];
    info->activeMode   = out[24];
    return 1;
}

int writeFrameSyncConfig(int mode, int targetMargin, int pSpan, int resetFault)
{
    Byte a[6], out[80];
    Byte reqFlags = 0, wantMask = 0;
    if (deviceAllowsSpiGen3()) { (void)targetMargin; (void)pSpan; (void)resetFault; return v4pWriteFrameSyncConfig(mode); }
    if (!deviceAllowsSpi()) return 0;
    if (mode < 0 || mode > 2) return 0;
    if (targetMargin < 6 || targetMargin > 60) return 0;
    if (pSpan < 1 || pSpan > 20) return 0;
    if (mode == 1) {
        reqFlags = (Byte)(FS_FLAG_ENABLE | 0x08U | (resetFault ? 0x04U : 0U));
        wantMask = FS_FLAG_ENABLE;
    } else if (mode == 2) {
        reqFlags = (Byte)(FS_FLAG_ENABLE | FS_FLAG_ALLOW_8K | 0x08U | (resetFault ? 0x04U : 0U));
        wantMask = (Byte)(FS_FLAG_ENABLE | FS_FLAG_ALLOW_8K);
    } else {
        reqFlags = resetFault ? 0x04U : 0x00U;
        wantMask = 0;
    }
    a[0] = 0x10;
    a[1] = reqFlags;
    a[2] = (Byte)targetMargin;
    a[3] = 0;
    a[4] = 0;
    a[5] = (Byte)pSpan;
    if (!commandStatus(11, 0x86, a, 6, out, NULL)) return 0;
    return out[0] == 0xAA && out[2] == (Byte)targetMargin &&
           (out[1] & (FS_FLAG_ENABLE | FS_FLAG_ALLOW_8K)) == wantMask;
}

int resetFrameSyncTelemetry(void)
{
    Byte a[4] = {0x12, 0, 0, 0}, out[80];
    if (deviceAllowsSpiGen3()) return v4pResetFrameSyncTelemetry();
    if (!deviceAllowsSpi()) return 0;
    return commandStatus(11, 0x86, a, 4, out, NULL) && out[0] == 0xAA;
}

int readAuthFingerprint(AuthFingerprintInfo *info)
{
    Byte a[17], out[80];
    int st = 0, i;
    Byte x = 0xA5U, sum = 0U;
    if (!info || (!deviceAllowsSpi() && !deviceAllowsSpiGen3() && !deviceIsPaw3399() && !deviceIsFocusX26k() && !deviceIsPmw3389())) return 0;
    memset(info, 0, sizeof *info);
    memset(a, 0, sizeof a);
    a[0] = 0x1F;
    if (!commandStatus(11, 0x86, a, 17, out, &st) || st != 2 || out[0] != 0xAA) return 0;
    if (out[1] != 'S' || out[2] != 'Y' || out[3] == 0) return 0;
    for (i = 1; i <= 14; ++i) {
        x ^= out[i];
        sum = (Byte)(sum + out[i]);
    }
    if (out[15] != x || out[16] != sum) return 0;
    info->verified = 1;
    info->protoVer = out[3];
    info->modelId  = out[4];
    memcpy(info->author, out + 5, 10);
    info->author[10] = 0;
    return 1;
}

static int v4pDefaultScanHzForPolling(int pollingHz, int isWired)
{
    if (isWired) return 8000;
    if (pollingHz <= 1000) return 1000;
    if (pollingHz == 2000) return 2000;
    if (pollingHz == 4000) return 4000;
    return 8000;
}

int v4pIsSensorRefreshAllowedEx(int pollingHz, int sensorHz, int asyncMode, int isWired)
{
    if (pollingHz != 125 && pollingHz != 250 && pollingHz != 500 &&
        pollingHz != 1000 && pollingHz != 2000 && pollingHz != 4000 && pollingHz != 8000)
        return 0;
    if (sensorHz == 0) return 1;
    if (sensorHz != 1000 && sensorHz != 2000 && sensorHz != 4000 && sensorHz != 8000 && sensorHz != 16000)
        return 0;
    if (sensorHz < pollingHz) return 0;
    if (isWired && sensorHz < 8000) return 0;
    if (!isWired && !asyncMode && pollingHz == 1000 && sensorHz == 2000) return 0;
    return 1;
}

int v4pIsSensorRefreshAllowed(int pollingHz, int sensorHz, int asyncMode)
{
    return v4pIsSensorRefreshAllowedEx(pollingHz, sensorHz, asyncMode, 0);
}

int v4pResolveSensorWriteParamsEx(int pollingHz, int sensorHz, int asyncMode, int isWired,
                                  unsigned char *fpsOverrideOut, unsigned char *oc16kOut, unsigned char *fsOffOut)
{
    unsigned char ovr = 0, oc16 = 0, fsOff = asyncMode ? 1 : 0;
    int nativeHz;
    if (!v4pIsSensorRefreshAllowedEx(pollingHz, sensorHz, asyncMode, isWired)) return 0;
    nativeHz = v4pDefaultScanHzForPolling(pollingHz, isWired);
    if (sensorHz == 16000) {
        oc16 = 1;
        ovr = (pollingHz < 8000) ? 4 : 0;
    } else if (sensorHz == 0 || sensorHz == nativeHz || sensorHz <= pollingHz) {
        ovr = 0;
        oc16 = 0;
    } else if (sensorHz == 8000) {
        ovr = 3;
    } else if (sensorHz == 4000) {
        ovr = 2;
    } else if (sensorHz == 2000) {
        ovr = 1;
    }
    if (fpsOverrideOut) *fpsOverrideOut = ovr;
    if (oc16kOut) *oc16kOut = oc16;
    if (fsOffOut) *fsOffOut = fsOff;
    return 1;
}

int v4pResolveSensorWriteParams(int pollingHz, int sensorHz, int asyncMode,
                                unsigned char *fpsOverrideOut, unsigned char *oc16kOut, unsigned char *fsOffOut)
{
    return v4pResolveSensorWriteParamsEx(pollingHz, sensorHz, asyncMode, 0, fpsOverrideOut, oc16kOut, fsOffOut);
}

int v4pClassifyLiveRegs(unsigned char b40, unsigned char b41, unsigned char b46,
                        unsigned char r056, unsigned char r544, int livePollingHz, V4pLiveClass *out)
{
    V4pLiveClass c;
    (void)r056;
    (void)r544;
    memset(&c, 0, sizeof(c));
    c.modeId = b41;
    c.fsEnabled = !(b40 == 0x00 && b46 == 0x00);
    c.locked = (b40 == 0x41);
    c.allow8k = (c.fsEnabled && b41 == 0x10);
    if (livePollingHz >= 8000)
        c.healthy = (b40 == 0x41 && b46 == 0x80);
    else if (livePollingHz > 0)
        c.healthy = (b40 == 0x41);
    else
        c.healthy = 0;
    if (out) *out = c;
    return 1;
}

int v4pPlanFirmwareMigration(int fromMajor, int fromMinor, int fromPatch,
                             int toMajor, int toMinor, int toPatch)
{
    int fromV = fromMajor * 10000 + fromMinor * 100 + fromPatch;
    int toV   = toMajor * 10000 + toMinor * 100 + toPatch;
    if (fromV <= 0 || toV <= 0) return 0;
    if (fromV == toV) return 0;
    if ((fromV < 11300 && toV >= 11300) || (fromV >= 11300 && toV < 11300)) return 1;
    if (fromMajor != toMajor || fromMinor != toMinor) return 1;
    return 0;
}

int v4pCheckLockHealthy(int livePollingHz)
{
    int b40 = 0, b41 = 0, b46 = 0;
    V4pLiveClass cls;
    if (!deviceAllowsSpiGen3()) return 0;
    if (!v4pSpiRead(24, 0x40, &b40) || !v4pSpiRead(24, 0x41, &b41) || !v4pSpiRead(24, 0x46, &b46))
        return 0;
    v4pClassifyLiveRegs((unsigned char)b40, (unsigned char)b41, (unsigned char)b46, 0, 0, livePollingHz, &cls);
    return cls.healthy;
}
