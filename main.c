/* ViperV4ProConfig — Standalone RazerConfig-based Win32 driver for Razer Viper V4 Pro (0x00E5 / 0x00E6).
 * Focus Pro 50K Gen-3 register map, 0B:86 Flash persistence & Frame Sync protocol originally authored by:
 *   Qiye-Theideamaker & loannes (https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig)
 * Licensed under the Non-Commercial, No-Repost, Attribution-Required License (see LICENSE). */
#include "app.h"
#include "settings.h"
#include "layout.c"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

enum { DONE = WM_APP + 1, TABGET = 0x130B, TBSETPOS = WM_USER + 5, TBPOS = WM_USER, TIMER_WATCH = 11, TIMER_WAKE_RETRY = 12, TIMER_HOTPLUG_RETRY = 13 };
enum Action { SCAN, OPEN_DEVICE, APPLY_CONFIG, MAPPING, FS_APPLY, FS_RESET, FS_REFRESH };

static void formatWide(wchar_t *out, size_t count, const wchar_t *fmt, ...) {
    va_list args;
    if (!out || !count) return;
    va_start(args, fmt);
    { int n = _vsnwprintf(out, count, fmt, args); if (n < 0 || (size_t)n >= count) out[count - 1] = 0; }
    va_end(args);
}
#define formatArray(buf, ...) formatWide((buf), sizeof(buf)/sizeof((buf)[0]), __VA_ARGS__)

static void loadProc(void *dst, size_t size, HMODULE mod, const char *name) {
    FARPROC proc = mod ? GetProcAddress(mod, name) : NULL;
    if (size == sizeof(proc)) memcpy(dst, &proc, sizeof(proc));
    else memset(dst, 0, size);
}

static int keyToId(int k) {
    if (k == 14) return 216;
    if (k == 15) return 220;
    if (k == 16) return 221;
    return k >= 11 ? 201 + k : 200 + k;
}

#define LANDING_PRESET_COUNT 4
#define DEADZONE_PRESET_COUNT 3
#define HIGHDPI_PRESET_COUNT 4

typedef struct {
    int value[KEYS], valid[KEYS], stagesOK, mapOK[2], pid, fwOK, battery, rxOK, charge, rxConn;
    int rxSlots, rxSlotVerOK;
    int activeStage, activeStageOK, rateStored, rateStoredOK;
    PollingState polling;
    int maxDpi, maxPollingHz, isWireless, hasReceiver, hasBattery, hasRxLed, isDryCell, isBluetooth, isRxPollingProxy, spiAllowed, spiPaw3399, spiFocusX26k, spiPmw3389, spiGen3, hasAsymLod, hasPollingV2, hasPollingV2Stored, hasDpiStages, hasDynSens, mapCount, usbSpeed;
    int hook;
    AuthFingerprintInfo auth;
    FrameSyncInfo fs;
    int threshOK[4], thresh[4], customCurveOK;
    float customCurve[CURVE_POINTS];
    unsigned char table[38], ids[2][MAX_MAP_BUTTONS], records[2][MAX_MAP_BUTTONS][7], fw[80], rx[80], rxSlotVer[8];
} Snapshot;

/* Unknown is not OFF. A running loop can move P away from a named preset. */
static int canStartFs(const Snapshot *s) {
    if (s->spiGen3) return s->hook == 1 && s->fs.supported && !s->fs.uncertain;
    if (s->hook != 1 || !s->fs.supported || s->fs.uncertain ||
        (s->fs.flags & (FS_FLAG_RESTORE_PENDING | FS_FLAG_FAULT_LATCH))) return 0;
    return (s->fs.flags & FS_FLAG_ENABLE) ||
        (s->valid[2] && s->value[2] >= 4 && s->value[2] < FPS_PRESET_COUNT);
}

typedef struct {
    enum Action action;
    LONG gen;
    int count, selected, applied, failed, stale, copyMap, layer, targetRow, sourceRow;
    int changed[KEYS], desired[KEYS], wantTarget[KEYS], hasTarget[KEYS], succeeded[KEYS];
    int stagesChanged, activeOnly, stagesSucceeded, mapSucceeded, modeChanged, needReadMapping;
    int threshChanged[4], desiredThresh[4], threshSucceeded[4];
    int curveChanged, curveSucceeded;
    float desiredCurve[CURVE_POINTS];
    unsigned char desiredTable[38];
    int wirelessNoReply;
    int fsMode, fsMargin, fsSpan, fsResetFault, fsOk;
    wchar_t wanted[512], draftPath[512];
    Snapshot before, after;
} Job;

static const int rateAll[] = {125, 250, 500, 1000, 2000, 4000, 8000};
static HWND root;
static Snapshot state;
static Job job;
static wchar_t selectedPath[512], synapseConflictProc[80];
static int busy, online, zh, page, rendering, offline, closing, changePending, dialogOpen, synapseConflictTier;
/* Set once at startup. Simulating an online UI must never start a real device worker. */
static int noDeviceSession, blockedMockJob;
static LONG activeGen;
static volatile LONG doneGen;
static int ratePersistPending, ratePersistTarget;
static int marks[KEYS], stageDirty[5], activeDirty, pendingActive, deviceCount;
static int pendingCount;
static int clickCount, mapDirty, mapTarget = -1, mapDonor = -1, mapLayer;
static int threshDirty[4], pendingThresh[4], curveDirty;
static float pendingCurve[CURVE_POINTS], pendingNodes[5];
static LARGE_INTEGER lastClick, frequency;

static int currentActiveStage(const Snapshot *s) {
    if (s->activeStageOK && s->activeStage >= 1 && s->activeStage <= s->table[2])
        return s->activeStage;
    return s->table[1];
}

static int isDeviceEditable(void) {
    return online && (offline || findKnownRazerDevice(state.pid) != NULL);
}

static const wchar_t *tr(const wchar_t *en, const wchar_t *cn) { return zh ? cn : en; }
static void status(const wchar_t *s) {
    if (synapseConflictTier >= 2 && synapseConflictProc[0] && s) {
        wchar_t prefixed[320];
        formatArray(prefixed, tr(L"[Synapse: %ls] %ls", L"[雷云冲突: %ls] %ls"), synapseConflictProc, s);
        SetWindowTextW(ui(105), prefixed);
        return;
    }
    SetWindowTextW(ui(105), s);
}
static int choice(int id) { return (int)SendMessageW(ui(id), CB_GETCURSEL, 0, 0); }
static void choose(int id, int i) { SendMessageW(ui(id), CB_SETCURSEL, i, 0); }
static void item(int id, const wchar_t *s) { SendMessageW(ui(id), CB_ADDSTRING, 0, (LPARAM)s); }

static int lodChoiceValue(void) {
    int sel = choice(201);
    if (sel < 0) return -1;
    return (int)SendMessageW(ui(201), CB_GETITEMDATA, sel, 0);
}

static void selectLodValue(int v) {
    int i, n = (int)SendMessageW(ui(201), CB_GETCOUNT, 0, 0);
    for (i = 0; i < n; i++) {
        if ((int)SendMessageW(ui(201), CB_GETITEMDATA, i, 0) == v) { choose(201, i); return; }
    }
    choose(201, -1);
}

static void integerText(int id, int v) {
    wchar_t s[24]; formatArray(s, L"%d", v); SetWindowTextW(ui(id), s);
}

static int number(int id, int lo, int hi, int *out) {
    wchar_t s[32], *end; long v;
    if (!GetWindowTextW(ui(id), s, 32)) return 0;
    v = wcstol(s, &end, 10);
    if (end == s || *end || v < lo || v > hi) return 0;
    *out = (int)v; return 1;
}

static int stageValue(const unsigned char t[38], int row, int axis) {
    int pos = 4 + 7 * row + 2 * axis; return (t[pos] << 8) | t[pos + 1];
}

static void putStage(unsigned char t[38], int row, int axis, int value) {
    int pos = 4 + 7 * row + 2 * axis; t[pos] = (unsigned char)(value >> 8); t[pos + 1] = (unsigned char)(value & 255);
}

static int needsSensorHook(int key) {
    return (key >= 2 && key <= 5) || key == 12 || key == 13 || key == 15 || key == 16;
}

static int fpsPresetCountForState(const Snapshot *s) {
    if (s && s->spiGen3) return V4P_FPS_PRESET_COUNT;
    if (s && (s->spiPaw3399 || s->spiFocusX26k)) return 2;
    return FPS_PRESET_COUNT;
}

static int deviceAllowsSensorKey(const Snapshot *s, int k) {
    if (s->spiAllowed) return 1;
    if (s->spiGen3) return k != 3 && k != 16;
    if (s->spiPaw3399) return k == 2 || k == 3 || k == 13;
    if (s->spiFocusX26k) return k == 2 || k == 13;
    if (s->spiPmw3389) return k == 12 || k == 13;
    return 0;
}

static void readAvailableSettings(Snapshot *s, int (*reader)(int, int *), int firstKey) {
    int k;
    for (k = firstKey; k < KEYS; k++) {
        if (k == 14 && !s->hasRxLed) { s->valid[k] = 0; continue; }
        if ((k == 8 || k == 9) && !s->isWireless && !s->hasBattery) { s->valid[k] = 0; continue; }
        if (s->spiPmw3389 && (k == 1 || k == 7) && s->hook != 1) { s->valid[k] = 0; continue; }
        if (needsSensorHook(k) && !deviceAllowsSensorKey(s, k)) { s->valid[k] = 0; continue; }
        s->valid[k] = (!needsSensorHook(k) || s->hook == 1) && reader(k, &s->value[k]);
    }
}

static void applyDeviceCapsForPid(Snapshot *s, int pid) {
    const RazerDeviceInfo *dev = lookupRazerDevice(pid);
    s->pid = pid;
    s->maxDpi = (dev && dev->maxDpi >= 100) ? dev->maxDpi : 16000;
    s->maxPollingHz = (dev && dev->maxPollingHz >= 125) ? dev->maxPollingHz : 8000;
    s->isWireless = devHasCap(dev, DEV_WIRELESS);
    s->hasReceiver = devHasCap(dev, DEV_RECEIVER);
    s->hasBattery = devHasCap(dev, DEV_BATTERY);
    s->hasRxLed = devHasCap(dev, DEV_RX_LED);
    s->isDryCell = devHasCap(dev, DEV_DRY_CELL);
    s->isBluetooth = devHasCap(dev, DEV_BLUETOOTH);
    s->isRxPollingProxy = devHasCap(dev, DEV_RX_POLLING_PROXY);
    s->spiAllowed = (findKnownRazerDevice(pid) != NULL) && devHasCap(dev, DEV_SPI_ALLOW);
    s->spiPaw3399 = (findKnownRazerDevice(pid) != NULL) && devHasCap(dev, DEV_SPI_PAW3399);
    s->spiFocusX26k = (findKnownRazerDevice(pid) != NULL) && devHasCap(dev, DEV_SPI_FOCUSX26K);
    s->spiPmw3389 = (findKnownRazerDevice(pid) != NULL) && devHasCap(dev, DEV_SPI_PMW3389);
    s->spiGen3 = (findKnownRazerDevice(pid) != NULL) && devHasCap(dev, DEV_SPI_GEN3_V4P);
}

static int currentMaxDpi(void) {
    return (state.maxDpi >= 100) ? state.maxDpi : 16000;
}

/* A first unsupported probe is not a failed confirmation of a known device.
   Retain the last flags until a new 0x11 snapshot actually supersedes them. */
static void fsReadFailed(FrameSyncInfo *fs, int status) {
    fs->uncertain = status != 5 || fs->supported || frameSyncLocksFps(fs);
    if (status == 5) fs->supported = 0;
}

static int refreshFs(FrameSyncInfo *fs) {
    FrameSyncInfo fresh = {0};
    if (!readFrameSync(&fresh)) {
        fsReadFailed(fs, lastCommandStatus());
        return 0;
    }
    fresh.uncertain = 0;
    *fs = fresh;
    return 1;
}

/* readAll zeroes its output. Never use the last status of an unrelated
   battery, mapping or preset read as proof that Frame Sync is off. */
static void keepFsGuard(Snapshot *next, const Snapshot *prior, int sameDevice) {
    if (sameDevice && !next->fs.supported && (prior->fs.supported || frameSyncLocksFps(&prior->fs))) {
        next->fs.flags = prior->fs.flags;
        next->fs.uncertain = 1;
    }
}

static int isUsbSpeedDegraded(const Snapshot *s) {
    return s && !s->isBluetooth && s->maxPollingHz > 1000 &&
           (s->usbSpeed == USB_SPEED_LOW || s->usbSpeed == USB_SPEED_FULL);
}

static const wchar_t *usbSpeedTag(const Snapshot *s) {
    if (!s || s->isBluetooth || s->usbSpeed < 0) return NULL;
    if (s->usbSpeed == USB_SPEED_LOW)
        return s->maxPollingHz > 1000 ? tr(L"USB 1.1 Low-Speed (1K cap)", L"USB 1.1 低速 (限1K)")
                                      : tr(L"USB 1.1 Low-Speed", L"USB 1.1 低速");
    if (s->usbSpeed == USB_SPEED_FULL)
        return s->maxPollingHz > 1000 ? tr(L"USB 1.1 Full-Speed (1K cap)", L"USB 1.1 全速 (限1K)")
                                      : tr(L"USB 1.1 Full-Speed", L"USB 1.1 全速");
    if (s->usbSpeed == USB_SPEED_HIGH) return tr(L"USB 2.0 High-Speed", L"USB 2.0 高速");
    if (s->usbSpeed == USB_SPEED_SUPER) return tr(L"USB 3.0 SuperSpeed", L"USB 3.0 超高速");
    return NULL;
}

static void readAll(Snapshot *s) {
    memset(s, 0, sizeof *s);
    applyDeviceCapsForPid(s, connectedPid());
    s->battery = -1; s->charge = -1; s->rxConn = -1; s->rxSlots = -1; s->usbSpeed = connectedUsbSpeed();
    s->fwOK = mouseVersion(s->fw);
    if (!s->fwOK) {
        if (s->hasReceiver) {
            s->rxOK = receiverVersion(s->rx);
            readReceiverConn(&s->rxConn);
            readReceiverSlots(&s->rxSlots);
            s->rxSlotVerOK = readReceiverSlotVersions(s->rxSlotVer);
        }
        return;
    }
    if (s->hasBattery && !devHasCap(findKnownRazerDevice(s->pid), DEV_POLL_ONLY)) {
        unsigned char args[4] = {0}, reply[80];
        if (command(7, 0x80, args, 2, reply)) s->battery = (reply[1] * 100 + 127) / 255;
        if (!s->isDryCell) readCharging(&s->charge);
    }
    if (s->hasReceiver) {
        s->rxOK = receiverVersion(s->rx);
        readReceiverConn(&s->rxConn);
        readReceiverSlots(&s->rxSlots);
        s->rxSlotVerOK = readReceiverSlotVersions(s->rxSlotVer);
    }
    /* Read route, active and saved values together, once. A transient
       failure must not silently convert a dual-slot device to single-slot. */
    memset(&s->polling, 0, sizeof s->polling);
    s->valid[0] = readPollingState(&s->polling) && s->polling.pid == s->pid;
    if (s->valid[0]) {
        s->hasPollingV2 = s->polling.len != 0;
        s->hasPollingV2Stored = s->rateStoredOK = s->polling.stored != 0;
        s->rateStored = s->polling.stored;
        s->value[0] = s->polling.rate;
    } else {
        s->hasPollingV2 = 0;
        s->hasPollingV2Stored = s->rateStoredOK = 0;
        s->rateStored = 0;
        s->value[0] = 0;
    }
    if (devHasCap(findKnownRazerDevice(s->pid), DEV_POLL_ONLY)) return;
    s->stagesOK = readStagesEx(s->table, &s->hasDpiStages);
    if (s->stagesOK && s->hasDpiStages) s->activeStageOK = readActiveStage(&s->activeStage);
    s->hook = (s->spiAllowed || s->spiGen3 || s->spiPaw3399 || s->spiFocusX26k || s->spiPmw3389 || s->isRxPollingProxy) ? probeSensorHook() : 0;
    if (s->isRxPollingProxy && s->hook == 1) s->spiAllowed = 1;
    if ((s->spiAllowed || s->spiGen3 || s->spiPaw3399 || s->spiFocusX26k || s->spiPmw3389) && s->hook == 1) {
        if (s->spiAllowed || s->spiGen3) refreshFs(&s->fs);
        readAuthFingerprint(&s->auth);
    }
    s->hasAsymLod = probeLodAsymSupported();
    readAvailableSettings(s, readSetting, 1);
    if (s->valid[11]) {
        int m;
        s->hasDynSens = 1;
        for (m = 0; m < 4; m++) s->threshOK[m] = readCurveThreshold(m, &s->thresh[m]);
        s->customCurveOK = readCustomCurve(s->customCurve);
    }
    if (!s->customCurveOK) {
        int m;
        for (m = 0; m < CURVE_POINTS; m++) s->customCurve[m] = 1.0f;
    }
}

static int applySingleKey(int k) {
    int current;
    if (k == 0) {
        if (!job.before.valid[0]) return 0;
        if (job.stagesChanged) {
            PollingState cur;
            if (readPollingState(&cur) && cur.pid == job.before.pid && cur.len == job.before.polling.len)
                job.before.polling = cur;
        }
        if (!writePollingChecked(job.desired[0], &job.before.polling)) return 0;
        job.applied++; job.succeeded[0] = 1; return 1;
    }
    if (k == 10) {
        int mode;
        if (!readSetting(1, &mode)) return 0;
        if (mode != job.before.value[1]) { job.stale = 1; return 0; }
        if (job.before.valid[k]) {
            if (!readSetting(k, &current)) return 0;
            if (current != job.before.value[k]) { job.stale = 1; return 0; }
        }
    } else if (!readSetting(k, &current)) {
        return 0;
    } else if (current == job.desired[k] && k != 1 && k != 6 && k != 7 && k != 11) {
        job.applied++; job.succeeded[k] = 1; return 1;
    } else if (current != job.before.value[k] && current != job.desired[k]) {
        job.stale = 1; return 0;
    }
    if (writeSetting(k, job.desired[k])) {
        job.applied++; job.succeeded[k] = 1; return 1;
    }
    return 0;
}

static int reconcileSensorTargetsAfterModeChange(int (*reader)(int, int *)) {
    int k, cur;
    if (job.before.hook != 1) return 1;
    for (k = 0; k < KEYS; k++) {
        if (!needsSensorHook(k) || !job.before.valid[k] || !job.hasTarget[k]) continue;
        if (!reader(k, &cur)) return 0;
        job.before.value[k] = cur;
        if (cur != job.wantTarget[k]) {
            job.changed[k] = 1;
            job.desired[k] = job.wantTarget[k];
        }
    }
    return 1;
}

static void readBothMappings(Snapshot *s) {
    int cnt0 = 0, cnt1 = 0;
    s->mapOK[0] = readMappingEx(0, &cnt0, s->ids[0], s->records[0]);
    s->mapOK[1] = readMappingEx(1, &cnt1, s->ids[1], s->records[1]);
    if (s->mapOK[0] && s->mapOK[1] && cnt0 != cnt1) {
        s->mapOK[0] = 0; s->mapOK[1] = 0; s->mapCount = 0;
    } else {
        s->mapCount = s->mapOK[0] ? cnt0 : (s->mapOK[1] ? cnt1 : 0);
    }
}

static DWORD WINAPI perform(void *arg) {
    int i, k;
    (void)arg;
    if (job.action == SCAN || job.action == OPEN_DEVICE) {
        int firstSleepIdx = -1;
        WCHAR firstSleepPath[512] = L"";
        disconnectDevice(); job.selected = -1;
        if (job.action == SCAN) job.count = discover();
        for (i = 0; i < job.count; i++) {
            if (job.wanted[0] && wcscmp(devicePaths[i], job.wanted)) continue;
            if (bindDevice(i)) {
                if (!job.wanted[0] && !activeMouseOnline()) {
                    if (firstSleepIdx < 0) {
                        firstSleepIdx = i;
                        lstrcpynW(firstSleepPath, devicePaths[i], 512);
                    }
                    disconnectDevice();
                    continue;
                }
                job.selected = i;
                break;
            }
            if (devHasCap(lookupRazerDevice(discoveredPid(i)), DEV_WIRELESS)) {
                job.wirelessNoReply = 1;
                if (!firstSleepPath[0]) lstrcpynW(firstSleepPath, devicePaths[i], 512);
            }
        }
        if (job.selected < 0 && !job.wanted[0] && firstSleepIdx >= 0 && bindDevice(firstSleepIdx)) {
            job.selected = firstSleepIdx;
        }
        if (job.selected < 0 && !job.wanted[0] && firstSleepPath[0])
            lstrcpynW(job.wanted, firstSleepPath, 512);
        if (job.selected >= 0) {
            readAll(&job.after);
            if (job.after.fwOK && job.needReadMapping &&
                wcscmp(devicePaths[job.selected], job.draftPath) == 0) {
                readBothMappings(&job.after);
            }
            job.wirelessNoReply = !job.after.fwOK && devHasCap(lookupRazerDevice(discoveredPid(job.selected)), DEV_WIRELESS);
        }
    } else if (job.action == MAPPING) {
        job.after = job.before;
        readBothMappings(&job.after);
    } else if (job.action == FS_APPLY || job.action == FS_RESET || job.action == FS_REFRESH) {
        FrameSyncInfo *fs = &job.after.fs;
        job.after = job.before;
        job.fsOk = 0;
        if (job.action == FS_APPLY) {
            unsigned want = job.fsMode == 2 ? (FS_FLAG_ENABLE | FS_FLAG_ALLOW_8K) :
                            job.fsMode == 1 ? FS_FLAG_ENABLE : 0;
            if (job.fsMode == 0 || canStartFs(&job.before)) {
                int ack;
                fs->uncertain = 1;
                ack = writeFrameSyncConfig(job.fsMode, job.fsMargin, job.fsSpan, job.fsResetFault);
                /* Read even on a lost ACK. Never promote a failed write to success. */
                if (refreshFs(fs) && ack) {
                    if (job.before.spiGen3) {
                        job.fsOk = (fs->flags & (FS_FLAG_ENABLE | FS_FLAG_ALLOW_8K)) == want;
                    } else {
                        job.fsOk = (fs->flags & (FS_FLAG_ENABLE | FS_FLAG_ALLOW_8K)) == want &&
                            fs->targetMargin == job.fsMargin && fs->pSpan == job.fsSpan &&
                            !(fs->flags & FS_FLAG_RESTORE_PENDING) &&
                            !(job.fsMode && (fs->flags & (FS_FLAG_MANUAL_P | FS_FLAG_FAULT_LATCH))) &&
                            !(job.fsResetFault && (fs->flags & FS_FLAG_FAULT_LATCH));
                    }
                }
            }
        } else if (job.action == FS_RESET) {
            if (refreshFs(fs)) {
                int clear = (fs->flags & (FS_FLAG_FAULT_LATCH | FS_FLAG_RESTORE_PENDING)) != 0;
                int margin = fs->targetMargin >= 6 && fs->targetMargin <= 60 ? fs->targetMargin : 18;
                int span = fs->pSpan >= 1 && fs->pSpan <= 20 ? fs->pSpan : 6;
                int ack;
                fs->uncertain = 1;
                ack = (!clear || writeFrameSyncConfig(0, margin, span, 1)) && resetFrameSyncTelemetry();
                if (refreshFs(fs) && ack) {
                    job.fsOk = job.before.spiGen3 ? 1 :
                        (!(fs->flags & (FS_FLAG_FAULT_LATCH | FS_FLAG_RESTORE_PENDING)) &&
                         !(clear && (fs->flags & (FS_FLAG_ENABLE | FS_FLAG_ALLOW_8K))) &&
                         !fs->faultTotal && ((fs->flags & FS_FLAG_ENABLE) || (!fs->p2pErrUs && !fs->adjustCnt)));
                }
            }
        } else {
            job.fsOk = refreshFs(fs);
        }
        if (job.before.spiGen3 && (job.action == FS_APPLY || job.action == FS_RESET)) {
            FrameSyncInfo savedFs = job.after.fs;
            readAll(&job.after);
            if (savedFs.uncertain) job.after.fs = savedFs;
        } else if (!frameSyncLocksFps(fs) && job.after.hook == 1)
            job.after.valid[2] = readSetting(2, &job.after.value[2]);
    } else {
        job.modeChanged = 0;
        /* Phase 1: DPI stages & native settings (which may reload sensor mode tables). */
        if (job.stagesChanged) {
            int ok = (job.activeOnly && job.before.hasDpiStages)
                ? writeActiveStage(job.desiredTable[1])
                : writeStages(job.before.table, job.desiredTable);
            job.modeChanged = 1;
            if (ok) { job.applied++; job.stagesSucceeded = 1; }
            else job.failed++;
        }
        for (k = 0; k < KEYS && !job.failed; k++) {
            if (!job.changed[k] || needsSensorHook(k)) continue;
            if (k == 0) job.modeChanged = 1;
            if (!applySingleKey(k)) job.failed++;
        }
        /* Phase 2: If DPI/polling changed and sensor hook is active, re-read tracked
           sensor-hook items and re-schedule any item reset away from the desired target. */
        if (!job.failed && job.before.hook == 1) {
            if (job.modeChanged && !reconcileSensorTargetsAfterModeChange(readSetting))
                job.failed++;
            for (k = 0; k < KEYS && !job.failed; k++) {
                if (!job.changed[k] || !needsSensorHook(k) || !job.before.valid[k]) continue;
                if (k == 2 && !job.before.spiGen3 && frameSyncLocksFps(&job.before.fs)) {
                    job.failed++;
                    break;
                }
                if (!applySingleKey(k)) job.failed++;
            }
        }
        {
            int m;
            for (m = 0; m < 4 && !job.failed; m++) {
                if (!job.threshChanged[m]) continue;
                if (writeCurveThreshold(m, job.desiredThresh[m])) {
                    job.applied++; job.threshSucceeded[m] = 1;
                } else {
                    job.failed++;
                }
            }
        }
        if (job.curveChanged && !job.failed) {
            if (writeCustomCurve(job.desiredCurve)) {
                job.applied++; job.curveSucceeded = 1;
            } else {
                job.failed++;
            }
        }
        if (job.copyMap && !job.failed) {
            int l = job.layer, t = job.targetRow, d = job.sourceRow, count = job.before.mapCount;
            if (l >= 0 && l <= 1 && count > 0 && count <= MAX_MAP_BUTTONS &&
                t >= 0 && t < count && d >= 0 && d < count && t != d &&
                copyAssignment(l, job.before.ids[l][t], job.before.ids[l][d],
                               job.before.records[l][t], job.before.records[l][d])) {
                job.applied++; job.mapSucceeded = 1;
            } else {
                job.failed++;
            }
        }
        readAll(&job.after);
        keepFsGuard(&job.after, &job.before, 1);
        if (job.copyMap && job.after.fwOK) {
            readBothMappings(&job.after);
        }
    }
    InterlockedExchange(&doneGen, job.gen);
    PostMessageW(root, DONE, 0, (LPARAM)job.gen);
    return 0;
}

/* UI selection may be a preserved draft. This is a configuration readback,
   not a measurement of the physical USB event stream. */
static void renderRateReadback(void) {
    wchar_t text[112];
    int i = choice(200);
    int draft = i < 0 ? 0 : (int)SendMessageW(ui(200), CB_GETITEMDATA, i, 0);
    const wchar_t *route = state.isBluetooth ? L"BT" : state.pid==0x00EA ? L"P1" :
                           state.hasPollingV2 ? L"V2" : L"V1";
    if (!online || !state.pid || !state.fwOK) text[0] = 0;
    else if (!state.valid[0])
        formatArray(text, tr(L"%04X | Rate unknown", L"%04X | 回报率未读到"), state.pid);
    else if (ratePersistPending && !marks[0] && state.hasPollingV2Stored &&
             (!state.rateStoredOK || state.rateStored != ratePersistTarget))
        formatArray(text, tr(L"%04X %ls | Read %d / retry %d Hz", L"%04X %ls | 回读 %d / 待重试 %d Hz"),
                    state.pid, route, state.value[0], ratePersistTarget);
    else if (marks[0] && draft > 0 && draft != state.value[0])
        formatArray(text, tr(L"%04X %ls | Read %d / draft %d Hz", L"%04X %ls | 回读 %d / 草稿 %d Hz"),
                    state.pid, route, state.value[0], draft);
    else if (state.hasPollingV2Stored && state.rateStoredOK && state.value[0] != state.rateStored)
        formatArray(text, tr(L"%04X %ls | Read %d / saved %d Hz", L"%04X %ls | 回读 %d / 保存 %d Hz"),
                    state.pid, route, state.value[0], state.rateStored);
    else
        formatArray(text, tr(L"%04X %ls | Read %d Hz", L"%04X %ls | 回读 %d Hz"),
                    state.pid, route, state.value[0]);
    if (isUsbSpeedDegraded(&state))
        appendWide(text, sizeof(text) / sizeof(text[0]), tr(L" | USB 1.1 1K cap", L" | USB 1.1 限1K"));
    SetWindowTextW(ui(110), text);
}

static void inputsChanged(void) {
    int i, dirty = activeDirty || mapDirty || curveDirty || pendingCount != state.table[2];
    for (i = 0; i < 4; i++) if (threshDirty[i]) dirty = 1;
    for (i = 0; i < KEYS; i++) dirty |= marks[i];
    for (i = 0; i < 5; i++) dirty |= stageDirty[i];
    if (state.isWireless && state.hasPollingV2Stored && state.valid[0] &&
        ratePersistPending && (!state.rateStoredOK || state.rateStored != ratePersistTarget))
        dirty = 1;
    renderRateReadback();
    EnableWindow(ui(106), dirty && isDeviceEditable() && !busy);
}

static void clearChanges(void) {
    memset(marks, 0, sizeof marks); memset(stageDirty, 0, sizeof stageDirty);
    memset(threshDirty, 0, sizeof threshDirty);
    activeDirty = mapDirty = curveDirty = 0; mapTarget = mapDonor = -1;
}

static void stopTiming(void);
static void begin(enum Action a) {
    HANDLE thread;
    if (busy || offline) return;
    if (noDeviceSession) { blockedMockJob = 1; return; }
    if (a == APPLY_CONFIG && job.changed[0]) {
        stopTiming(); KillTimer(root, 10);
        SetWindowTextW(ui(505), tr(L"Rate edit: start a new measurement.", L"回报率已编辑，请重新开始测速。"));
    }
    activeGen = (activeGen >= 0x7ffffff0) ? 1 : (activeGen + 1);
    job.action = a; job.gen = activeGen; busy = 1;
    InterlockedExchange(&doneGen, 0);
    EnableWindow(root, FALSE);
    status(tr(L"Reading device…", L"正在与设备通信…"));
    thread = CreateThread(NULL, 0, perform, NULL, 0, NULL);
    if (thread) {
        CloseHandle(thread);
        SetTimer(root, TIMER_WATCH, 150, NULL);
        return;
    }
    busy = 0; EnableWindow(root, TRUE);
    status(tr(L"Could not start device request.", L"设备请求未能启动。"));
}

static int currentCurveMode(void);
static void syncCurveControlsForMode(void);
static void curveNodesFromTable(const float tbl[CURVE_POINTS], float nodes[5]);
static void prepareReconnectDraftJob(Job *j);
static void refresh(const wchar_t *path, enum Action a) {
    stopTiming(); KillTimer(root, 10); SetWindowTextW(ui(505), L"");
    wchar_t saved[512] = {0};
    if (path) lstrcpynW(saved, path, 512);
    memset(&job, 0, sizeof job);
    copyWide(job.wanted, sizeof(job.wanted) / sizeof(job.wanted[0]), saved);
    job.count = deviceCount;
    prepareReconnectDraftJob(&job);
    begin(a);
}

static void populateSensorCombos(int isGen3) {
    SendMessageW(ui(202), CB_RESETCONTENT, 0, 0);
    SendMessageW(ui(205), CB_RESETCONTENT, 0, 0);
    SendMessageW(ui(220), CB_RESETCONTENT, 0, 0);
    if (isGen3) {
        item(202, tr(L"Auto (Follow Polling)", L"自动跟随回报率"));
        item(202, L"2,000 FPS");
        item(202, L"4,000 FPS");
        item(202, L"8,000 FPS");
        item(202, tr(L"16,000 FPS (PLL Max)", L"16,000 FPS (锁相天花板)"));
        item(202, tr(L"Custom / Unlisted", L"自定义配置"));
        item(205, tr(L"Zero-Damping (00/00 Raw)", L"零阻尼裸感 (00/00·最冲)"));
        item(205, tr(L"V3P Crisp (02/02 Rec)", L"V3P 干脆手感 (02/02·推荐)"));
        item(205, tr(L"V4P Stock (02/20 Soft)", L"V4P 原厂柔稳 (02/20·偏黏)"));
        item(205, tr(L"Unlisted / Keep current", L"未收录 / 保持原值"));
        item(220, tr(L"Off / Raw (0 Rec)", L"彻底关闭 (0·FPS推荐)"));
        item(220, tr(L"V3P Balanced (32)", L"V3P 均衡 (32·防轻抖)"));
        item(220, tr(L"V4P Stock (40)", L"V4P 原厂 (40·防震强)"));
        item(220, tr(L"Unlisted / Keep current", L"未收录 / 保持原值"));
    } else {
        if (state.spiPaw3399) {
            item(202, tr(L"PAW3399 High-Speed (0x2F)", L"PAW3399 高速有线档 (0x2F)"));
            item(202, tr(L"PAW3399 Standard (0x32)", L"PAW3399 标准无线档 (0x32)"));
        } else if (state.spiFocusX26k) {
            item(202, tr(L"Focus X 26K High-FPS (0x29)", L"Focus X 26K 高帧竞技档 (0x29)"));
            item(202, tr(L"Focus X 26K Standard (0x53)", L"Focus X 26K 标准省电档 (0x53)"));
        } else {
            item(202, L"20,000 FPS");
            item(202, tr(L"13,000 FPS candidate", L"13,000 FPS 候选"));
            item(202, tr(L"Dynamic", L"动态"));
            item(202, tr(L"Factory high", L"出厂高帧"));
            item(202, tr(L"FW high-frame", L"固件高帧"));
            item(202, tr(L"FW high-CPI", L"固件高 CPI"));
            item(202, tr(L"FW mode 2", L"固件模式 2"));
            item(202, tr(L"FW low-power", L"固件低功耗"));
        }
        item(202, tr(L"Custom / Unlisted", L"自定义配置"));
        item(205, tr(L"6.25 ms (Raw)", L"6.25 ms 极短"));
        item(205, tr(L"12.5 ms (Balanced)", L"12.5 ms 适中"));
        item(205, tr(L"450 ms (Stock)", L"450 ms 原厂"));
        item(205, tr(L"FW High-CPI (0x10)", L"固件高 CPI"));
        item(205, tr(L"Mode default / Auto", L"模式原值 / 自动"));
        item(220, tr(L"Off (Raw)", L"全关 (Raw)"));
        item(220, tr(L"Clean (Stock)", L"轻度 (原厂)"));
        item(220, tr(L"Steady", L"强防震"));
        item(220, tr(L"Unlisted / Keep current", L"未收录 / 保持原值"));
    }
}

static void options(void) {
    int i;
    const wchar_t *sym[] = {L"Low", L"Medium", L"High", L"Asymmetric"};
    const wchar_t *symZH[] = {L"低", L"中", L"高", L"非对称"};
    for (i = 0; i < 4; i++) {
        item(201, zh ? symZH[i] : sym[i]);
        SendMessageW(ui(201), CB_SETITEMDATA, i, i);
    }
    for (i = 1; i <= 5; i++) { wchar_t s[4]; formatArray(s, L"%d", i); item(215, s); }
    populateSensorCombos(state.spiGen3);
    for (i = 0; i < 2; i++) {
        item(213, i ? tr(L"On", L"开") : tr(L"Off", L"关"));
        item(214, i ? tr(L"On", L"开") : tr(L"Off", L"关"));
        item(203, i ? tr(L"On", L"开") : tr(L"Off", L"关"));
        item(206, i ? tr(L"On", L"开") : tr(L"Off", L"关"));
    }
    item(204, tr(L"Default", L"默认")); item(204, tr(L"Disabled", L"关闭"));
    item(221, tr(L"Off (Raw)", L"全关 (Raw)"));
    item(221, tr(L"Light (Stock)", L"轻度 (原厂)"));
    item(221, tr(L"Medium", L"中度"));
    item(221, tr(L"Heavy", L"重度"));
    item(221, tr(L"Unlisted / Keep current", L"未收录 / 保持原值"));
    item(212, tr(L"Classic", L"经典"));
    item(212, tr(L"Natural", L"自然"));
    item(212, tr(L"Jump", L"跳跃"));
    item(212, tr(L"Custom", L"自定义"));
    item(216, tr(L"Mode 0", L"模式 0"));
    item(216, tr(L"Connection", L"连接状态"));
    item(216, tr(L"Battery", L"电量指示"));
    item(216, tr(L"Low battery", L"低电警示"));
    item(510, tr(L"Primary", L"主层")); item(510, tr(L"Secondary", L"第二层")); choose(510, 0);
}

static void maps(void) {
    int i, l = choice(510) == 1, j, count = state.mapCount; wchar_t s[160];
    SendMessageW(ui(511), LB_RESETCONTENT, 0, 0);
    SendMessageW(ui(513), CB_RESETCONTENT, 0, 0);
    EnableWindow(ui(513), isDeviceEditable() && state.mapOK[0] && state.mapOK[1] && count > 0);
    if (!state.mapOK[l] || count <= 0) {
        SendMessageW(ui(511), LB_ADDSTRING, 0, (LPARAM)tr(L"Read both layers to compare assignments.", L"读取两层后可比较各按键的配置。"));
        return;
    }
    if (count > MAX_MAP_BUTTONS) count = MAX_MAP_BUTTONS;
    for (i = 0; i < count; i++) {
        const wchar_t *result = tr(L"Other layer unavailable", L"另一层未读到");
        if (state.mapOK[1 - l])
            for (j = 0; j < count; j++)
                if (state.ids[l][i] == state.ids[1 - l][j]) {
                    result = memcmp(state.records[l][i], state.records[1 - l][j], 7)
                        ? tr(L"Different assignment", L"两层动作不同")
                        : tr(L"Same assignment", L"两层动作相同");
                    break;
                }
        formatArray(s, tr(L"Control %u       %ls", L"逻辑按键 %u       %ls"), state.ids[l][i], result);
        SendMessageW(ui(511), LB_ADDSTRING, 0, (LPARAM)s);
        formatArray(s, tr(L"Control %u", L"逻辑按键 %u"), state.ids[l][i]);
        item(513, s);
    }
}

static void setStageCount(int count) {
    int i, j, curActive = currentActiveStage(&state);
    if (!state.hasDpiStages && count > 1) count = 1;
    pendingCount = count;
    choose(215, count - 1);
    if (pendingActive > count) pendingActive = count;
    activeDirty = state.hasDpiStages && (pendingActive != curActive);
    for (i = 0; i < 5; i++) {
        int activeStage = state.stagesOK && i < count;
        int enabled = isDeviceEditable() && activeStage;
        int radioEnabled = enabled && state.hasDpiStages;
        EnableWindow(ui(300 + i), radioEnabled);
        SendMessageW(ui(300 + i), BM_SETCHECK, activeStage && pendingActive == i + 1, 0);
        for (j = 0; j < 2; j++) {
            EnableWindow(ui(420 + 10 * j + i), enabled);
            EnableWindow(ui(400 + 10 * j + i), enabled);
        }
    }
}

static void formatModelName(int pid, wchar_t *out, size_t cap) {
    const RazerDeviceInfo *known = findKnownRazerDevice(pid);
    if (known) lstrcpynW(out, known->name, (int)cap);
    else if (pid) formatWide(out, cap, L"Razer Mouse (0x%04X)", pid);
    else lstrcpynW(out, L"Razer Mouse", (int)cap);
}

static void renderFrameSync(void) {
    int editable = isDeviceEditable();
    int canWrite = editable && state.fs.supported;
    int canRead = online && (state.spiAllowed || state.spiGen3) && state.hook == 1 && (state.fs.supported || state.fs.uncertain);
    int modeSel = 0;
    wchar_t tel[512];
    SendMessageW(ui(601), CB_RESETCONTENT, 0, 0);
    SetWindowTextW(ui(604), state.spiGen3 ? tr(L"Apply & Save Flash",L"应用并存板载") : tr(L"Apply Frame Sync",L"应用帧同步"));
    SetWindowTextW(ui(605), state.spiGen3 ? tr(L"Reset Settings",L"重置设置") : tr(L"Reset Stats",L"清空统计"));
    if (state.spiGen3) {
        item(601, tr(L"Free Async", L"自由异步"));
        item(601, tr(L"8K Hardware Lock (40-Pulse)", L"原厂 8K 锁相（40 拍稳健均衡）"));
        item(601, tr(L"16K Lock Preset", L"16K 锁相预设"));
    } else {
        item(601, tr(L"Off (Restore Stock 07:42)", L"关闭（恢复原厂 07:42）"));
        item(601, tr(L"Auto 1K / 2K / 4K (8K Bypass)", L"开启 1K / 2K / 4K 自动（8K 旁路）"));
        item(601, tr(L"Auto 1K-8K (Opt-In 8K)", L"开启全回报率含 Opt-In 8K"));
    }
    if (state.fs.supported && state.spiGen3) {
        if (state.fs.flags & FS_FLAG_ENABLE)
            modeSel = (state.fs.flags & FS_FLAG_ALLOW_8K) ? 2 : 1;
        choose(601, modeSel);
        SetWindowTextW(ui(602), L"-");
        SetWindowTextW(ui(603), L"-");
        SetWindowTextW(ui(600), offline
            ? tr(L"Simulation only. No hardware connected to this preview.", L"模拟数据。预览不连接设备，不写入板载设置。")
            : (canWrite ? tr(L"Mode is a draft. Saving and resetting affect onboard settings, not firmware.",
                              L"模式选择只是草稿。保存、重置影响板载设置，不是固件恢复。")
                        : tr(L"Read-only mode.", L"当前只读。")));
        {
            V4pLiveClass lc;
            wchar_t quality[16], divs[48], persisted[116];
            int liveHz = state.valid[0] ? state.value[0] : 0;
            v4pClassifyLiveRegs(state.fs.ftUs, state.fs.activeMode, state.fs.lockStreak, 0, 0, liveHz, &lc);
            if(state.fs.v4QualityRead) formatArray(quality,L"0x%02X",(unsigned)state.fs.pNom);
            else formatArray(quality,L"--");
            if(state.fs.v4DividersRead) formatArray(divs,L"b0:0F=0x%02X   b0:10=0x%02X",(unsigned)state.fs.curP,(unsigned)state.fs.wantP);
            else formatArray(divs,L"--");
            if(state.fs.v4PersistRead && state.fs.slotUs)
                formatArray(persisted,tr(L"Active   flags=0x%02X   FPS preset=%u", L"已启用   flags=0x%02X   独立帧率档=%u"),
                            (unsigned)state.fs.targetMargin,(unsigned)state.fs.activeRate);
            else formatArray(persisted,L"%ls", state.fs.v4PersistRead ? tr(L"Off", L"未启用") : tr(L"Unconfirmed", L"未确认"));
            formatArray(tel,
                tr(L"Mode: %ls  |  Readback: %ls  |  Sensor ID: 0x%02X  |  SQUAL: %ls\n"
                   L"Frame Sync: b24:40=0x%02X   b24:41=0x%02X   b24:46=0x%02X\n"
                   L"Divider: %ls\nOnboard: %ls\nCredit: Qiye-Theideamaker & loannes (Non-Commercial)",
                   L"当前模式：%ls  |  读回：%ls  |  传感器 ID：0x%02X  |  SQUAL：%ls\n"
                   L"帧同步：b24:40=0x%02X   b24:41=0x%02X   b24:46=0x%02X\n"
                   L"分频：%ls\n板载：%ls\n原作者：Qiye-Theideamaker & loannes（非商用）"),
                modeSel == 2 ? L"16K" : modeSel == 1 ? L"8K" : tr(L"Async",L"异步"),
                (state.fs.uncertain || liveHz<=0) ? tr(L"Unconfirmed",L"未确认") :
                    lc.healthy ? tr(L"Match",L"匹配") : (lc.fsEnabled ? tr(L"Check lock",L"待核对") : tr(L"Async",L"异步")),
                (unsigned)state.fs.pSpan,quality,(unsigned)state.fs.ftUs,
                (unsigned)state.fs.activeMode,(unsigned)state.fs.lockStreak,divs,persisted);
            SetWindowTextW(ui(607), tel);
        }
    } else if (state.fs.supported) {
        if (state.fs.flags & FS_FLAG_ENABLE)
            modeSel = (state.fs.flags & FS_FLAG_ALLOW_8K) ? 2 : 1;
        choose(601, modeSel);
        integerText(602, state.fs.targetMargin >= 6 && state.fs.targetMargin <= 60 ? state.fs.targetMargin : 18);
        integerText(603, state.fs.pSpan >= 1 && state.fs.pSpan <= 20 ? state.fs.pSpan : 6);
        SetWindowTextW(ui(600), canWrite
            ? tr(L"Hardware Frame Sync detected. Cold boot defaults OFF; zero runtime Flash writes.",
                 L"已检测到硬件帧同步固件。冷启动默认关闭，全程零 Flash 写入，关闭后按安全窗口恢复原厂周期。")
            : tr(L"Hardware Frame Sync detected (read-only mode).",
                 L"已检测到硬件帧同步固件（当前为只读模式）。"));
        {
            const wchar_t *stTxt;
            const wchar_t *rateTxt;
            wchar_t modeBuf[32], curBuf[12];
            const wchar_t *divTxt = (state.fs.activeMode == 0xFF)
                ? tr(L"Inactive", L"未激活")
                : (frameSyncIsD2Mode(state.fs.activeMode) ? L"D=2 (2.50us/step)" : L"D=1 (1.25us/step)");
            if (state.fs.activeMode == 0xFF) formatArray(modeBuf, L"- (%ls)", divTxt);
            else formatArray(modeBuf, L"0x%02X (%ls)", (unsigned)state.fs.activeMode, divTxt);
            if (state.fs.curP == 0xFF) copyWide(curBuf, 12, L"-");
            else formatArray(curBuf, L"%u", (unsigned)state.fs.curP);
            if (state.fs.uncertain) stTxt = tr(L"UNCONFIRMED (refresh telemetry)", L"设备状态未确认，请刷新遥测");
            else if (state.fs.flags & FS_FLAG_FAULT_LATCH) stTxt = tr(L"FAULT LATCH (reset required)", L"故障锁存（需清零恢复）");
            else if (state.fs.flags & FS_FLAG_RESTORE_PENDING) stTxt = tr(L"RESTORE PENDING (refresh soon)", L"待恢复原厂周期（请稍后刷新）");
            else if (!(state.fs.flags & FS_FLAG_ENABLE)) stTxt = tr(L"OFF (stock sensor timing)", L"关闭（原厂传感器周期）");
            else if (state.fs.flags & FS_FLAG_IDLE_HOLD) stTxt = tr(L"IDLE HOLD (integrator frozen)", L"静置保持（积分器冻结）");
            else if (state.fs.flags & FS_FLAG_LOCKED) stTxt = tr(L"LOCKED", L"已锁定 (LOCKED)");
            else stTxt = tr(L"TRACKING", L"跟踪收敛中 (TRACKING)");
            switch (state.fs.activeRate) {
                case 1: rateTxt = L"8K (125us)"; break;
                case 2: rateTxt = L"4K (250us)"; break;
                case 4: rateTxt = L"2K (500us)"; break;
                case 8: rateTxt = L"1K (1000us)"; break;
                default: rateTxt = tr(L"Bypass / Inactive", L"旁路 / 未激活"); break;
            }
            formatArray(tel,
                tr(L"State: %ls   |   HW Armed: %ls   |   Streak: %u\n"
                   L"Rate: %ls   |   Mode: %ls\n"
                   L"Period P: cur=%ls  want=%u  nom=%u  ft=%uus  span=%u\n"
                   L"Phase Error: last=%+dus   p2p=%uus   adjusts=%u   faults=%u\n"
                   L"Timing: slot=%uus   edge=%uus   read=%uus",
                   L"状态：%ls   |   硬件捕获：%ls   |   连锁：%u\n"
                   L"回报率：%ls   |   模式表：%ls\n"
                   L"周期 P：当前=%ls  目标=%u  标称=%u  帧期=%uus  窗口=%u\n"
                   L"相位误差：当前=%+dus   峰峰=%uus   调节=%u   故障=%u\n"
                   L"时序：宏槽=%uus   边沿=%uus   读数=%uus"),
                stTxt, (state.fs.flags & FS_FLAG_HW_ARMED) ? L"ON" : L"OFF", (unsigned)state.fs.lockStreak,
                rateTxt, modeBuf,
                curBuf, (unsigned)state.fs.wantP, (unsigned)state.fs.pNom,
                (unsigned)state.fs.ftUs, (unsigned)state.fs.pSpan,
                state.fs.lastErrUs, state.fs.p2pErrUs, state.fs.adjustCnt, state.fs.faultTotal,
                state.fs.slotUs, state.fs.lastEdgeUs, state.fs.lastReadUs);
            if (state.fs.ftUs > 12 && state.fs.targetMargin > state.fs.ftUs - 12) {
                wchar_t clampNote[128];
                formatArray(clampNote,
                    tr(L"\nEffective Target: %uus (clamped from %uus by %uus frame period)",
                       L"\n实际生效提前量：%uus（请求 %uus，帧周期 %uus）"),
                    (unsigned)(state.fs.ftUs - 12), (unsigned)state.fs.targetMargin, (unsigned)state.fs.ftUs);
                appendWide(tel, sizeof(tel) / sizeof(tel[0]), clampNote);
            }
            SetWindowTextW(ui(607), tel);
        }
    } else {
        choose(601, 0);
        SetWindowTextW(ui(602), L"18");
        SetWindowTextW(ui(603), L"6");
        if (state.fs.uncertain) {
            SetWindowTextW(ui(600), canRead
                ? tr(L"Frame Sync state unconfirmed (transient read error). Click Refresh Telemetry to retry.",
                     L"硬件帧同步状态未确认（通信瞬时失败），请点击“刷新遥测”重试。")
                : tr(L"Frame Sync state unconfirmed (device offline or hook read failed). Wake/reconnect and click Refresh.",
                     L"硬件帧同步状态未确认（设备离线或钩子读取失败），请唤醒/重连后点击顶部“刷新”。"));
            SetWindowTextW(ui(607), tr(
                L"Frame Sync telemetry unconfirmed; FPS preset remains locked until verified.",
                L"帧同步遥测尚未确认；在刷新确认前已锁定传感器帧率预设。"));
        } else {
            SetWindowTextW(ui(600), tr(
                L"Frame Sync unavailable on current firmware. Controls locked.",
                L"当前固件不支持硬件帧同步，控件已只读锁定。"));
            SetWindowTextW(ui(607), tr(
                L"No Frame Sync telemetry available on current device.",
                L"当前设备未返回硬件帧同步遥测数据。"));
        }
    }
    EnableWindow(ui(601), canWrite);
    EnableWindow(ui(602), canWrite && !state.spiGen3);
    EnableWindow(ui(603), canWrite && !state.spiGen3);
    EnableWindow(ui(604), canWrite);
    EnableWindow(ui(605), canWrite);
    EnableWindow(ui(606), canRead);
    { int pEn = canWrite && state.spiGen3 && state.hook == 1; int pid;
      for (pid = 611; pid <= 614; pid++) if (ui(pid)) EnableWindow(ui(pid), pEn); }
    if (ui(202)) {
        /* Gen-3 V4Pro allows independent 5-tier sensor refresh alongside Frame Sync */
        int fsActive = state.spiGen3 ? state.fs.uncertain : frameSyncLocksFps(&state.fs);
        EnableWindow(ui(202), editable && state.hook == 1 && state.valid[2] && !fsActive);
    }
}

static void formatSubtleWatermark(wchar_t *out, size_t count, int chinese, int fwOk) {
    static const unsigned short zhFree[] = {0x5A2BU, 0x5A33U, 0x5A37U, 0x5A35U, 0x5A29U, 0x5A3BU, 0x5A31U, 0x5A2FU, 0x5A23U, 0x5A2FU, 0x5A7AU, 0x5AEDU, 0x5A7AU, 0x055AU, 0x34CAU, 0};
    static const unsigned short zhFw[]   = {0x5A2BU, 0x5A33U, 0x5A37U, 0x5A35U, 0x5A29U, 0x5A3BU, 0x5A31U, 0x5A2FU, 0x5A23U, 0x5A2FU, 0x5A7AU, 0x5AEDU, 0x5A7AU, 0xD8F5U, 0x281DU, 0x07A8U, 0xC0D6U, 0};
    static const unsigned short enFree[] = {0x5A2BU, 0x5A33U, 0x5A37U, 0x5A35U, 0x5A29U, 0x5A3BU, 0x5A31U, 0x5A2FU, 0x5A23U, 0x5A2FU, 0x5A7AU, 0x5AEDU, 0x5A7AU, 0x5A15U, 0x5A09U, 0x5A09U, 0};
    static const unsigned short enFw[]   = {0x5A2BU, 0x5A33U, 0x5A37U, 0x5A35U, 0x5A29U, 0x5A3BU, 0x5A31U, 0x5A2FU, 0x5A23U, 0x5A2FU, 0x5A7AU, 0x5AEDU, 0x5A7AU, 0x5A1CU, 0x5A0DU, 0x7D49U, 0};
    const unsigned short *src = chinese ? (fwOk ? zhFw : zhFree) : (fwOk ? enFw : enFree);
    size_t i = 0;
    if (!out || !count) return;
    while (src[i] && i + 1 < count) {
        out[i] = (wchar_t)(src[i] ^ 0x5A5AU);
        ++i;
    }
    out[i] = 0;
}

static void setLodPairUI(int lift, int land);
static void clearLodPairUI(void);

static void render(void) {
    wchar_t s[512], model[80];
    int i, j, selected = -1, capHz;
    int maxDpi = currentMaxDpi();
    int curActive = currentActiveStage(&state);
    int editable = isDeviceEditable();
    rendering = 1;
    populateSensorCombos(state.spiGen3);
    SendMessageW(ui(101), CB_RESETCONTENT, 0, 0);
    for (i = 0; i < deviceCount; i++) {
        item(101, deviceNames[i]);
        if (!wcscmp(selectedPath, devicePaths[i])) selected = i;
    }
    if (!deviceCount) { item(101, tr(L"No device connected", L"未连接设备")); selected = 0; }
    choose(101, selected);
    {
        wchar_t wm[48];
        formatSubtleWatermark(wm, sizeof(wm) / sizeof(wm[0]), zh, state.auth.verified);
        SetWindowTextW(ui(111), offline ? tr(L"qimosakuyu · Simulation",L"qimosakuyu · 模拟数据") : wm);
    }
    formatModelName(state.pid, model, sizeof(model) / sizeof(model[0]));
    if (online) {
        if (state.fw[79])
            formatArray(s, L"%ls  •  %u.%u.%02u  •  %ls", model, state.fw[0], state.fw[1], state.fw[2],
                        state.isWireless ? tr(L"Wireless", L"无线") : tr(L"Wired", L"有线"));
        else
            formatArray(s, L"%ls  •  %u.%u  •  %ls", model, state.fw[0], state.fw[1],
                        state.isWireless ? tr(L"Wireless", L"无线") : tr(L"Wired", L"有线"));
        if (state.pid==0x00F1) {
            const RazerDeviceInfo *peer=findKnownRazerDevice(state.polling.pairedPid);
            appendWide(s, sizeof(s)/sizeof(s[0]), L" / ");
            appendWide(s, sizeof(s)/sizeof(s[0]), state.valid[0] && peer ? peer->name :
                       tr(L"Pairing unconfirmed", L"配对未确认"));
        }
        if (devHasCap(findKnownRazerDevice(state.pid), DEV_POLL_ONLY))
            appendWide(s, sizeof(s) / sizeof(s[0]), tr(L"  / Polling only", L"  / 仅回报率"));
        if (!editable) appendWide(s, sizeof(s) / sizeof(s[0]), tr(L"  •  Read-only", L"  •  只读"));
        {
            const wchar_t *spdTag = usbSpeedTag(&state);
            if (spdTag) {
                appendWide(s, sizeof(s) / sizeof(s[0]), L"  •  ");
                appendWide(s, sizeof(s) / sizeof(s[0]), spdTag);
            }
        }
    } else copyWide(s, sizeof(s) / sizeof(s[0]), L"—");
    if (online && state.battery >= 0) {
        wchar_t detail[70];
        if (state.isDryCell)
            formatArray(detail, tr(L"  •  %d%% (Dry cell)", L"  •  %d%%（干电池）"), state.battery);
        else if (state.charge == 1)
            formatArray(detail, tr(L"  •  %d%% (Charging)", L"  •  %d%%（充电中）"), state.battery);
        else
            formatArray(detail, L"  •  %d%%", state.battery);
        appendWide(s, sizeof(s) / sizeof(s[0]), detail);
    }
    if (state.hasReceiver && (state.rxOK || state.rxSlots >= 0 || state.rxConn >= 0)) {
        wchar_t detail[160], rxv[24], slotTxt[48];
        if (state.rxOK) {
            if (state.rx[79]) formatArray(rxv, L"%u.%u.%02u", state.rx[0], state.rx[1], state.rx[2]);
            else formatArray(rxv, L"%u.%u", state.rx[0], state.rx[1]);
        } else {
            copyWide(rxv, sizeof(rxv) / sizeof(rxv[0]), L"—");
        }
        if (state.rxSlots >= 0)
            formatArray(slotTxt, tr(L"Slots 0x%02X", L"双槽 0x%02X"), state.rxSlots);
        else if (state.rxConn >= 0)
            formatArray(slotTxt, tr(L"Conn 0x%02X", L"连接 0x%02X"), state.rxConn);
        else
            slotTxt[0] = 0;
        if (slotTxt[0] && state.rxSlotVerOK && (state.rxSlotVer[0] || state.rxSlotVer[1] || state.rxSlotVer[4] || state.rxSlotVer[5]))
            formatArray(detail, tr(L"%lsRx %ls (%ls S1:%u.%u S2:%u.%u)", L"%ls接收器 %ls (%ls 槽1:%u.%u 槽2:%u.%u)"),
                        online ? L"  •  " : L"", rxv, slotTxt,
                        state.rxSlotVer[0], state.rxSlotVer[1], state.rxSlotVer[4], state.rxSlotVer[5]);
        else if (slotTxt[0])
            formatArray(detail, tr(L"%lsRx %ls (%ls)", L"%ls接收器 %ls (%ls)"), online ? L"  •  " : L"", rxv, slotTxt);
        else
            formatArray(detail, tr(L"%lsRx %ls", L"%ls接收器 %ls"), online ? L"  •  " : L"", rxv);
        if (online) {
            appendWide(s, sizeof(s) / sizeof(s[0]), detail);
        } else if (state.pid) {
            formatArray(s, L"%ls  •  %ls", model, detail);
        } else {
            lstrcpynW(s, detail, 256);
        }
    }
    if (state.isRxPollingProxy) {
        const wchar_t *capNote = tr(L"  •  35K DPI dongle cap (limited by paired mouse)", L"  •  接收器上限 35K DPI（实际受配对鼠标限制）");
        appendWide(s, sizeof(s) / sizeof(s[0]), capNote);
    }
    SetWindowTextW(ui(104), s);
    capHz = state.hasPollingV2 ? state.maxPollingHz : (state.maxPollingHz < 1000 ? state.maxPollingHz : 1000);
    if (capHz < 125) capHz = 1000;
    SendMessageW(ui(200), CB_RESETCONTENT, 0, 0);
    for (i = 0; i < 7; i++) {
        int r = rateAll[i];
        if (!rateOptionAllowed(state.pid,r)) continue;
        if (r > capHz && !(state.valid[0] && r == state.value[0])) continue;
        formatArray(s, L"%d Hz", r);
        item(200, s);
        j = (int)SendMessageW(ui(200), CB_GETCOUNT, 0, 0) - 1;
        SendMessageW(ui(200), CB_SETITEMDATA, j, r);
        if (state.valid[0] && r == state.value[0]) choose(200, j);
    }
    {
        const wchar_t *sym[] = {L"Low", L"Medium", L"High", L"Asymmetric"};
        const wchar_t *symZH[] = {L"低", L"中", L"高", L"非对称"};
        int lodItems = (!online || state.hasAsymLod) ? 4 : 3;
        SendMessageW(ui(201), CB_RESETCONTENT, 0, 0);
        for (i = 0; i < lodItems; i++) {
            if (state.spiPmw3389 && i == 1) continue;
            item(201, zh ? symZH[i] : sym[i]);
            j = (int)SendMessageW(ui(201), CB_GETCOUNT, 0, 0) - 1;
            SendMessageW(ui(201), CB_SETITEMDATA, j, i);
        }
    }
    for (i = 0; i < KEYS; i++) {
        int id = keyToId(i);
        EnableWindow(ui(id), editable && state.valid[i] && !(i == 0 && state.isBluetooth));
        if (!i) continue;
        if (i == 7 || i == 8 || i == 9) {
            if (state.valid[i]) integerText(id, state.value[i]);
            else SetWindowTextW(ui(id), L"");
        } else if (i == 10) {
            EnableWindow(ui(211), editable && state.hasAsymLod && state.valid[i]);
            if (state.hasAsymLod && state.valid[i]) { setLodPairUI(state.value[i] >> 8, state.value[i] & 255); }
            else { clearLodPairUI(); }
        } else if (i == 1) {
            selectLodValue(state.valid[i] ? state.value[i] : -1);
        } else if (i == 2) {
            choose(id, state.valid[i] ? (state.value[i] >= 0 ? state.value[i] : fpsPresetCountForState(&state)) : -1);
        } else if (i == 5) {
            choose(id, state.valid[i] ? (state.value[i] >= 0 ? state.value[i] : (state.spiGen3 ? V4P_LANDING_PRESET_COUNT : LANDING_PRESET_COUNT)) : -1);
        } else if (i == 15) {
            choose(id, state.valid[i] ? (state.value[i] >= 0 ? state.value[i] : (state.spiGen3 ? V4P_DEADZONE_PRESET_COUNT : DEADZONE_PRESET_COUNT)) : -1);
        } else if (i == 16) {
            choose(id, state.valid[i] ? (state.value[i] >= 0 ? state.value[i] : HIGHDPI_PRESET_COUNT) : -1);
        } else {
            choose(id, state.valid[i] ? state.value[i] : -1);
        }
    }
    if (editable && state.valid[1] && state.hasAsymLod && lodChoiceValue() == 3) { EnableWindow(ui(210), 1); EnableWindow(ui(211), 1); }
    else { EnableWindow(ui(210), 0); EnableWindow(ui(211), 0); }
    pendingActive = curActive;
    EnableWindow(ui(215), editable && state.stagesOK && state.hasDpiStages);
    setStageCount(state.stagesOK ? (state.hasDpiStages ? state.table[2] : 1) : 0);
    for (i = 0; i < 5; i++) {
        int activeStage = state.stagesOK && i < (state.hasDpiStages ? state.table[2] : 1);
        int enabled = editable && activeStage;
        EnableWindow(ui(300 + i), enabled && state.hasDpiStages);
        SendMessageW(ui(300 + i), BM_SETCHECK, activeStage && curActive == i + 1, 0);
        for (j = 0; j < 2; j++) {
            int edit = 420 + 10 * j + i, slider = 400 + 10 * j + i;
            EnableWindow(ui(edit), enabled); EnableWindow(ui(slider), enabled);
            SendMessageW(ui(slider), WM_USER + 7, 0, 100);
            SendMessageW(ui(slider), WM_USER + 8, 1, maxDpi);
            if (online && state.stagesOK) {
                int v = i < state.table[2] ? stageValue(state.table, i, j) : factoryStageCpi(i);
                if (v > maxDpi) v = maxDpi;
                integerText(edit, v); SendMessageW(ui(slider), TBSETPOS, 1, v);
            } else SetWindowTextW(ui(edit), L"");
        }
    }
    {
        int m;
        for (m = 0; m < 4; m++) pendingThresh[m] = state.threshOK[m] ? state.thresh[m] : 0;
        memcpy(pendingCurve, state.customCurve, sizeof pendingCurve);
        if (!online) for (m = 0; m < CURVE_POINTS; m++) pendingCurve[m] = 1.0f;
        curveNodesFromTable(pendingCurve, pendingNodes);
    }
    maps();
    renderFrameSync();
    EnableWindow(ui(512), online); EnableWindow(ui(108), online && !devHasCap(findKnownRazerDevice(state.pid), DEV_POLL_ONLY));
    EnableWindow(ui(109), editable && !devHasCap(findKnownRazerDevice(state.pid), DEV_POLL_ONLY));
    rendering = 0;
    syncCurveControlsForMode();
    inputsChanged();
}

static int lodComboValue(int id, int *v) {
    int sel = choice(id);
    if (sel < 0) return 0;
    *v = (int)SendMessageW(ui(id), CB_GETITEMDATA, sel, 0);
    return *v > 0;
}

static void fillLodLandCombo(int lift, int selLand) {
    int lv, idx, pick = -1;
    wchar_t buf[16];
    SendMessageW(ui(211), CB_RESETCONTENT, 0, 0);
    if (lift < 2 || lift > 26) return;
    if (selLand >= lift) selLand = lift - 1;
    if (selLand < 1) selLand = 1;
    for (lv = 1; lv < lift; lv++) {
        formatArray(buf, L"%d", lv);
        item(211, buf);
        idx = (int)SendMessageW(ui(211), CB_GETCOUNT, 0, 0) - 1;
        SendMessageW(ui(211), CB_SETITEMDATA, idx, lv);
        if (lv == selLand) pick = idx;
    }
    choose(211, pick);
}

static void setLodPairUI(int lift, int land) {
    int lv, idx, pick = -1;
    wchar_t buf[16];
    SendMessageW(ui(210), CB_RESETCONTENT, 0, 0);
    if (lift < 2 || lift > 26) {
        SendMessageW(ui(211), CB_RESETCONTENT, 0, 0);
        return;
    }
    for (lv = 2; lv <= 26; lv++) {
        formatArray(buf, L"%d", lv);
        item(210, buf);
        idx = (int)SendMessageW(ui(210), CB_GETCOUNT, 0, 0) - 1;
        SendMessageW(ui(210), CB_SETITEMDATA, idx, lv);
        if (lv == lift) pick = idx;
    }
    choose(210, pick);
    fillLodLandCombo(lift, land);
}

static void clearLodPairUI(void) {
    SendMessageW(ui(210), CB_RESETCONTENT, 0, 0);
    SendMessageW(ui(211), CB_RESETCONTENT, 0, 0);
}

static int valueFromUI(int k, int *v) {
    int n, land;
    if (k == 7) return number(207, state.spiPmw3389 ? -30 : -44, state.spiPmw3389 ? 30 : 44, v);
    if (k == 8) return number(208, 0, SLEEP_MAX_SECONDS, v);
    if (k == 9) return number(209, 5, 100, v);
    if (k == 10) {
        if (!lodComboValue(210, &n) || !lodComboValue(211, &land) || n < 2 || n > 26 || land < 1 || land >= n) return 0;
        *v = n * 256 + land; return 1;
    }
    if (k == 1) {
        n = lodChoiceValue();
        if (n < 0 || (state.spiPmw3389 && n == 1)) return 0;
        *v = n;
        return 1;
    }
    n = choice(keyToId(k));
    if (n < 0) return 0;
    if (k == 2 && n >= fpsPresetCountForState(&state)) return 0;
    if (k == 5 && n >= (state.spiGen3 ? V4P_LANDING_PRESET_COUNT : LANDING_PRESET_COUNT)) return 0;
    if (k == 15 && n >= (state.spiGen3 ? V4P_DEADZONE_PRESET_COUNT : DEADZONE_PRESET_COUNT)) return 0;
    if (k == 16 && n >= HIGHDPI_PRESET_COUNT) return 0;
    *v = k == 0 ? (int)SendMessageW(ui(200), CB_GETITEMDATA, n, 0) : n;
    return 1;
}

static int collectDraft(Job *dst, int inspect) {
    int k, j, v, cpiDiff = 0, curActive = currentActiveStage(&state);
    int maxDpi = currentMaxDpi();
    int effectiveCount = state.hasDpiStages ? pendingCount : (pendingCount > 0 ? 1 : 0);
    memset(dst, 0, sizeof *dst);
    dst->before = state;
    if (mapDirty && state.mapOK[0] && state.mapOK[1]) {
        dst->copyMap = 1; dst->layer = mapLayer; dst->targetRow = mapTarget; dst->sourceRow = mapDonor;
    }
    if (effectiveCount < 0 || effectiveCount > 5) return 0;
    memcpy(dst->desiredTable, state.table, 38);
    dst->desiredTable[2] = (unsigned char)effectiveCount;
    for (k = 0; k < effectiveCount; k++) {
        if (k >= state.table[2]) {
            dst->desiredTable[3 + 7 * k] = (unsigned char)(k + 1);
            putStage(dst->desiredTable, k, 2, factoryStageCpi(k));
        }
        if (stageDirty[k] || k >= state.table[2]) {
            for (j = 0; j < 2; j++) {
                if (!number(420 + 10 * j + k, 100, maxDpi, &v)) return 0;
                putStage(dst->desiredTable, k, j, v);
            }
        }
    }
    memset(dst->desiredTable + 3 + 7 * effectiveCount, 0, 7 * (5 - effectiveCount));
    {
        int clampedActive = state.hasDpiStages ? pendingActive : 1;
        if (effectiveCount > 0) {
            if (clampedActive < 1) clampedActive = 1;
            if (clampedActive > effectiveCount) clampedActive = effectiveCount;
        }
        cpiDiff = (dst->desiredTable[2] != state.table[2]) ||
                  (memcmp(dst->desiredTable + 3, state.table + 3, 7 * effectiveCount) != 0);
        if (cpiDiff) {
            dst->desiredTable[1] = (unsigned char)clampedActive;
            dst->stagesChanged = 1;
            dst->activeOnly = 0;
        } else if (state.hasDpiStages && activeDirty && clampedActive != curActive) {
            dst->desiredTable[1] = (unsigned char)clampedActive;
            dst->stagesChanged = 1;
            dst->activeOnly = 1;
        } else if (effectiveCount > 0) {
            /* Keep snapshot active stage valid for profile export even when unchanged. */
            dst->desiredTable[1] = (unsigned char)clampedActive;
        }
    }

    /* Record known sensor-hook targets only when hook is confirmed active. */
    for (k = 0; k < KEYS; k++) {
        if (k == 2 && !state.spiGen3 && frameSyncLocksFps(&state.fs)) continue;
        if (needsSensorHook(k) && state.hook == 1 && state.valid[k] && state.value[k] >= 0) {
            dst->hasTarget[k] = 1;
            dst->wantTarget[k] = state.value[k];
        }
    }

    for (k = 0; k < KEYS; k++) {
        int rateNeedsPersist = (k == 0 && state.isWireless && state.hasPollingV2Stored && state.valid[0] &&
                                ratePersistPending && (!state.rateStoredOK || state.rateStored != ratePersistTarget));
        if (!marks[k] && !rateNeedsPersist) continue;
        if (needsSensorHook(k) && (state.hook != 1 || !state.valid[k])) continue;
        if (k == 10 && lodChoiceValue() != 3) continue;
        if (k == 2 && !state.spiGen3 && frameSyncLocksFps(&state.fs)) {
            if (!inspect) marks[2] = 0;
            continue;
        }
        if (k == 2 && choice(202) >= fpsPresetCountForState(&state)) {
            /* Custom/Unlisted placeholder is read-only; do not block other edits or export. */
            continue;
        }
        if (k == 5 && choice(205) >= (state.spiGen3 ? V4P_LANDING_PRESET_COUNT : LANDING_PRESET_COUNT)) {
            /* Mode default/unlisted landing placeholder is read-only; do not block other edits or export. */
            continue;
        }
        if (k == 15 && choice(220) >= (state.spiGen3 ? V4P_DEADZONE_PRESET_COUNT : DEADZONE_PRESET_COUNT)) {
            /* Unlisted rest deadzone placeholder is read-only; do not block other edits or export. */
            continue;
        }
        if (k == 16 && choice(221) >= HIGHDPI_PRESET_COUNT) {
            /* Unlisted high-DPI smooth placeholder is read-only; do not block other edits or export. */
            continue;
        }
        if (k == 0 && !marks[0] && rateNeedsPersist) {
            v = ratePersistTarget;
        } else if (!valueFromUI(k, &v)) return 0;
        dst->desired[k] = v;
        dst->hasTarget[k] = 1;
        dst->wantTarget[k] = v;
        dst->changed[k] = state.valid[k] && (v != state.value[k] || rateNeedsPersist);
        if (k == 1 && v == 3) dst->changed[k] = 0;
        if (k == 10 && lodChoiceValue() == 3)
            dst->changed[k] = !state.valid[k] || v != state.value[k] || state.value[1] != 3;
    }
    {
        int m = currentCurveMode(), tv, localTh[4];
        memcpy(localTh,pendingThresh,sizeof localTh);
        if (online && m>=0 && m<4 && state.threshOK[m] && threshDirty[m]) {
            if (!number(218, 0, CURVE_MAX_THRESHOLD, &tv)) return 0;
            localTh[m] = tv;
            if (!inspect) pendingThresh[m] = tv;
        }
        for (m = 0; m < 4; m++) {
            if (threshDirty[m] && state.threshOK[m] && localTh[m] != state.thresh[m]) {
                dst->threshChanged[m] = 1;
                dst->desiredThresh[m] = localTh[m];
            }
        }
        if (curveDirty && state.customCurveOK) {
            dst->curveChanged = 1;
            memcpy(dst->desiredCurve, pendingCurve, sizeof dst->desiredCurve);
        }
    }
    return 1;
}

static int collectInto(Job *dst) { return collectDraft(dst,0); }
static int collect(void) { return collectInto(&job); }

#include "curve.c"
#include "diagnostics.c"
#include "window.c"
