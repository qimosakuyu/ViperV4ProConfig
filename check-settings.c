/* Derived integration: Qiye-Theideamaker & loannes, https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig | see LICENSE */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "settings.h"
#include "devices.h"

typedef unsigned char B;
static B reg[32][128], stages[38], activeStage = 1, mode = 1, sym = 1, lift = 0, land = 0, calibration = 0;
static B curveThresh[2][4];
static B customCurveBuf[1000], customCurveActive[1000];
static int customCurveSeq, customCurveCount = 250;
static int badReg = -1, badRead = 0, dropSpiWriteAck = 0, writes = 0, badCmd = -1, mismatchMode = 0, badId = 0, pid = 0xc1;
static B mapped[7]; static int mappedId = -1, mappedLayer = -1, shared = 88;
static int profiles[2][3], angleOn[2], pct = 13, seconds = 300, rates[2] = {8, 8}, rxStoredRate = 8, failPersistRate = 0;
static int failRestoreCurve = 0, mismatchRestoreCurve = 0, dropEnterCustomAck = 0;
static int rxLed = 1, rxConn = 1, rxSlots = 3, charging = 1, sent = 0;
static B rxSlotVer[8] = {1, 15, 9, 0, 1, 14, 0, 0};

/* Multi-device mock flags */
static int mockStatus = -1;
static int mockDropStageAck = 0, mockDropActiveStageAck = 0;
static int mockPollingV2 = 1;       /* 1 = supports 00:C0/00:40, 0 = status 5, 3 = status 3, 2 = status 2 zeroed */
static int mockPollingV2Timeout = 0;/* 1 = 00:C0 fails with status 4; 2 = fails with status -1 (real I/O error) */
static int mockFailStoredRateRead = 0;/* 1 = 00:C0 sel=1 fails with status 4; 2 = fails with status -1 */
static int mockDpiStages = 1;       /* 1 = 80B 04:86, 38 = 38B 04:86, 0 = status 5 -> 04:85, 3 = status 3, 2 = status 2 zeroed, -1 = I/O error */
static int mockSingleX = 1600, mockSingleY = 1600;
static int mockZeroStageReserved = 0; /* 1 = zero stage reserved bytes; 2 = firmware fills non-zero 0x1234 on newly added stages */
static int mockMapCount = 8;        /* 1..16 logical buttons */
static int mockNoHook = 0;          /* 1 = 0B:86 returns status 5 */
static int mockNoCurve = 0;         /* 1 = 0B:92/93 return status 5 */
static int mockPollingV2Short = 0;  /* 1 = 00:C0 len=2 fails (-2), len=1 returns rate in out[1]; 2 = 00:C0 fails (-2) always */
static int mockStoredRateZero = 0;  /* 1 = 00:C0 selector 1 returns status 2 with zeroed payload */
static int mockRxStoredSupport = 0; /* 1 = 0xFF receiver supports 00:C0/00:40 selector 1 */
static int mockFailRxStoredWrite = 0;
static int mockFailRxStoredRead = 0; /* 1 = timeout(4), 2 = io(-1), 3 = busy(1) */
static int mockLodWroteZeroZero = 0;
static int mockNoLodAsym = 0;       /* 1 = 0B:85 returns status 5 (symmetric-only LOD) */
static int mockLodCalibUnsupported = 0; /* 1 = 0B:03 returns status 5 */
static int mockLodBadHeader = 0;    /* 1 = 0B:8B/0B:85 returns wrong header out[1]=0 */

#define CHECK(x) do { ++sent; if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); exit(2); } } while (0)

int connectedPid(void) { return pid; }
int proxySpiVerified(void) { return 0; }
/* This legacy mock has no paired dock. Real transport path: check-pid-matrix.c. */
int setDockRateForPeer(int expected, int code) { (void)expected; (void)code; return 0; }
int lastCommandStatus(void) { return mockStatus; }

int receiverCommandStatus(int cls, int cmd, B *a, int n, B out[80], int *outStatus) {
    const RazerDeviceInfo *dev = lookupRazerDevice(pid);
    int st = 5, ok = 0;
    if (out) memset(out, 0, 80);
    if (!devHasCap(dev, DEV_RECEIVER) || cmd == badCmd || n < 1 || n > 80) {
        st = devHasCap(dev, DEV_RECEIVER) ? 4 : 0;
        goto done;
    }
    if (cls == 7 && cmd == 0x90 && n == 1) { out[0] = (B)rxLed; st = 2; ok = 1; goto done; }
    if (cls == 7 && cmd == 0x10 && n == 1) { if (a[0] > 3) { st = 5; goto done; } ++writes; rxLed = a[0]; st = 2; ok = 1; goto done; }
    if (cls == 0 && cmd == 0xb8 && n == 1) { out[0] = (B)rxConn; st = 2; ok = 1; goto done; }
    if (cls == 0 && cmd == 0xba && n == 1) { out[0] = (B)rxSlots; st = 2; ok = 1; goto done; }
    if (cls == 0 && cmd == 0x93 && n == 8) { memcpy(out, rxSlotVer, 8); st = 2; ok = 1; goto done; }
    if (cls == 0 && (cmd == 0xc0 || cmd == 0x40) && n == 2 && a[0] == 1) {
        if (cmd == 0xc0 && mockFailRxStoredRead) {
            st = (mockFailRxStoredRead == 2) ? -1 : (mockFailRxStoredRead == 3 ? 1 : 4);
            goto done;
        }
        if (!mockRxStoredSupport) { st = 5; goto done; }
        if (cmd == 0x40) {
            ++writes;
            if (mockFailRxStoredWrite) { st = 4; goto done; }
            rxStoredRate = a[1];
        }
        out[0] = 1; out[1] = (B)rxStoredRate; st = 2; ok = 1; goto done;
    }
done:
    mockStatus = st;
    if (outStatus) *outStatus = st;
    return ok;
}

int receiverCommand(int cls, int cmd, B *a, int n, B out[80]) {
    return receiverCommandStatus(cls, cmd, a, n, out, NULL);
}

static B mockFsFlags = 0x13, mockFsMargin = 18, mockFsSpan = 6, mockFsLastReqFlags = 0;
static int mockFsResetCnt = 0, mockFsBadReply = 0, mockAuthBadChk = 0;
static int mockV4pPersistActive = 0;
static B mockV4pFlags = 0, mockV4pDz = 0, mockV4pLandA = 0, mockV4pLandB = 0, mockV4pFps = 0;

int commandStatus(int cls, int cmd, B *a, int n, B out[80], int *outStatus) {
    int i, k, p, ok = 0, st = 5;
    const RazerDeviceInfo *dev = lookupRazerDevice(pid);
    if (out) memset(out, 0, 80);
    if (cls == 11 && cmd == 11 && n == 4 && a[2] == 0 && a[3] == 0) mockLodWroteZeroZero = 1;
    if (cmd == badCmd) { st = 4; goto done; }
    if (n < 1 || n > 80) { st = 5; goto done; }
    if (cls == 11 && cmd == 0x86 && n == 17 && a[0] == 0x1F) {
        static const B payload[14] = {'S','Y',1,0x34,'q','i','m','o','s','a','k','u','y','u'};
        B x = 0xA5U, s = 0;
        if (mockNoHook) { st = 5; goto done; }
        out[0] = 0xAA;
        for (k = 0; k < 14; k++) { out[1 + k] = payload[k]; x ^= payload[k]; s = (B)(s + payload[k]); }
        out[15] = mockAuthBadChk ? (B)(x ^ 1) : x; out[16] = s;
        st = 2; ok = 1; goto done;
    }
    if (cls == 11 && cmd == 0x86 && n == 6 && a[0] == 0x10) {
        if (mockNoHook) { st = 5; goto done; }
        ++writes;
        mockFsLastReqFlags = a[1];
        mockFsFlags = (B)((mockFsFlags & (B)(~(unsigned)(FS_FLAG_ENABLE | FS_FLAG_ALLOW_8K | FS_FLAG_FAULT_LATCH) & 0xFFu)) |
                          (a[1] & (FS_FLAG_ENABLE | FS_FLAG_ALLOW_8K)));
        if (a[1] & 0x08U) mockFsFlags &= (B)(~0x20u & 0xFFu);
        mockFsMargin = a[2];
        mockFsSpan = a[5];
        st = 2; ok = 1;
        out[0] = 0xAA;
        out[1] = mockFsBadReply ? (B)(mockFsFlags ^ FS_FLAG_ENABLE) : mockFsFlags;
        out[2] = mockFsMargin;
        out[3] = 40;
        out[4] = 50;
        goto done;
    }
    if (cls == 11 && cmd == 0x86 && n == 25 && a[0] == 0x11) {
        if (mockNoHook) { st = 5; goto done; }
        st = 2; ok = 1;
        out[0] = 0xAA; out[1] = mockFsFlags; out[2] = mockFsMargin; out[3] = 12;
        out[4] = 40; out[5] = 41;
        out[6] = 0xF4; out[7] = 0xFF;
        out[8] = 44; out[9] = 1;
        out[10] = 0; out[11] = 2;
        out[12] = 2; out[13] = 1;
        out[14] = 244; out[15] = 1;
        out[16] = 226; out[17] = 1;
        out[18] = 243; out[19] = 1;
        out[20] = 40; out[21] = 50; out[22] = 2; out[23] = mockFsSpan; out[24] = 0x08;
        goto done;
    }
    if (cls == 11 && cmd == 0x86 && n == 4 && a[0] == 0x12) {
        if (mockNoHook) { st = 5; goto done; }
        ++writes; ++mockFsResetCnt;
        st = 2; ok = 1;
        out[0] = 0xAA;
        goto done;
    }
    if (cls == 11 && cmd == 0x86 && (n == 6 || n == 8) && a[0] == 3) {
        if (mockNoHook) { st = 5; goto done; }
        ++writes;
        if (n == 8 && (a[6] || a[7]) && a[1] == 0xFF) { st = 5; goto done; }
        if (a[1] == 0xFF) {
            mockV4pPersistActive = 0;
            mockV4pFlags = mockV4pDz = mockV4pLandA = mockV4pLandB = mockV4pFps = 0;
        } else {
            mockV4pPersistActive = 1;
            mockV4pFlags = a[1]; mockV4pDz = (B)(a[2] & 0x3F);
            mockV4pLandA = a[3]; mockV4pLandB = a[4]; mockV4pFps = a[5];
        }
        st = 2; ok = 1; out[0] = 0xAA; out[1] = a[1]; out[2] = a[2]; out[3] = a[3]; out[4] = a[4];
        goto done;
    }
    if (cls == 11 && cmd == 0x86 && n == 7 && a[0] == 4) {
        if (mockNoHook) { st = 5; goto done; }
        st = 2; ok = 1;
        out[0] = 0xAA; out[1] = mockV4pPersistActive ? 0xA5 : 0x00;
        out[2] = mockV4pFlags; out[3] = mockV4pDz; out[4] = mockV4pLandA; out[5] = mockV4pLandB; out[6] = mockV4pFps;
        goto done;
    }
    if (cls == 11 && cmd == 0x86 && n == 4) {
        if (mockNoHook) { st = 5; goto done; }
        if (a[1] >= 32 || a[2] >= 128) { st = 5; goto done; }
        if (a[0] == 1) {
            ++writes;
            if (a[2] == badReg) {
                if (dropSpiWriteAck > 0) { --dropSpiWriteAck; reg[a[1]][a[2]] = a[3]; }
                st = 4; goto done;
            }
            reg[a[1]][a[2]] = a[3];
        }
        if (a[0] == 2 && badRead) { st = 4; goto done; }
        st = 2; ok = 1;
        out[0] = 0xaa; out[1] = a[1]; out[2] = a[2]; out[3] = reg[a[1]][a[2]];
        goto done;
    }
    if (cls == 4 && n == 1) {
        if (!mockDpiStages && (cmd == 0x80 || cmd == 0x00)) { st = 5; goto done; }
        if (cmd == 0x80) { st = 2; ok = 1; out[0] = activeStage; goto done; }
        if (cmd == 0x00) { if (a[0] < 1 || a[0] > stages[2]) { st = 5; goto done; } ++writes; activeStage = a[0]; if (mockDropActiveStageAck) { mockDropActiveStageAck = 0; st = 4; goto done; } st = 2; ok = 1; goto done; }
    }
    if (cls == 4 && n == 7 && (cmd == 0x85 || cmd == 0x05)) {
        if (cmd == 0x05) {
            ++writes;
            mockSingleX = (a[1] << 8) | a[2];
            mockSingleY = (a[3] << 8) | a[4];
        }
        st = 2; ok = 1;
        out[0] = a[0];
        out[1] = (B)(mockSingleX >> 8); out[2] = (B)mockSingleX;
        out[3] = (B)(mockSingleY >> 8); out[4] = (B)mockSingleY;
        goto done;
    }
    if (cls == 4 && (n == 80 || n == 38)) {
        if (mockDpiStages == -1) { st = -1; goto done; }
        if (mockDpiStages == 0) { st = 5; goto done; }
        if (mockDpiStages == 3) { st = 3; goto done; }
        if (mockDpiStages == 2 && cmd == 0x86) { st = 2; ok = 1; goto done; }
        if (mockDpiStages == 38 && n != 38) { st = 5; goto done; }
        if (mockDpiStages == 1 && n != 80) { st = 5; goto done; }
        if (a[0] != 1) { st = 5; goto done; }
        if (cmd == 6) {
            int oldCount = stages[2];
            ++writes;
            memcpy(stages, a, 38);
            if (mockZeroStageReserved == 1) {
                for (i = 0; i < stages[2]; ++i) {
                    stages[8 + 7 * i] = 0;
                    stages[9 + 7 * i] = 0;
                }
            } else if (mockZeroStageReserved == 2) {
                for (i = oldCount; i < stages[2]; ++i) {
                    stages[8 + 7 * i] = 0x12;
                    stages[9 + 7 * i] = 0x34;
                }
            }
            if (mockDropStageAck) { mockDropStageAck = 0; st = 4; goto done; }
        } else if (cmd != 0x86) { st = 5; goto done; }
        st = 2; ok = 1;
        memcpy(out, stages, 38);
        goto done;
    }
    if (cls == 2 && n == 80) {
        if (cmd == 0x84) {
            st = 2; ok = 1;
            out[0] = (B)mockMapCount;
            for (i = 0; i < mockMapCount; i++) out[1 + i] = (B)(2 + i);
            goto done;
        }
        if (cmd == 12) { st = 2; ok = 1; mappedId = a[1]; mappedLayer = !!a[2]; memcpy(mapped, a + 3, 7); goto done; }
        if (cmd == 0x8c) {
            st = 2; ok = 1;
            out[1] = (B)(a[1] + badId); out[2] = (B)shared;
            for (i = 0; i < 7; i++) out[3 + i] = (B)(a[1] + i + 10 * !!a[2]);
            if (a[1] == mappedId && !!a[2] == mappedLayer) memcpy(out + 3, mapped, 7);
            goto done;
        }
    }
    if (cls == 11) {
        switch (cmd) {
        case 3:
            if (n != 3) { st = 5; goto done; }
            if (mockLodCalibUnsupported) { st = 5; goto done; }
            ++writes; calibration = a[2]; st = 2; ok = 1; goto done;
        case 11:
            if (n != 4) { st = 5; goto done; }
            ++writes; mode = a[2]; sym = a[3]; st = 2; ok = 1; goto done;
        case 5:
            ++writes;
            if (n != 4 || !calibration || mode != 4) { st = 5; goto done; }
            lift = a[2]; land = a[3];
            if (mismatchMode) mode = 1;
            st = 2; ok = 1; goto done;
        case 0x8b:
            if (n != 4) { st = 5; goto done; }
            st = 2; ok = 1;
            out[0] = 0; out[1] = mockLodBadHeader ? 0 : 4; out[2] = mode; out[3] = sym;
            goto done;
        case 0x85:
            if (n != 11 || mockNoLodAsym) { st = 5; goto done; }
            st = 2; ok = 1;
            out[0] = 0; out[1] = mockLodBadHeader ? 0 : 4; out[3] = lift; out[4] = land;
            goto done;
        }
        if ((cmd == 0x92 || cmd == 0x12) && n == 3) {
            int p2 = a[0], m = a[1];
            if (mockNoCurve || p2 > 1 || m > 3) { st = 5; goto done; }
            if (cmd == 0x92) { st = 2; ok = 1; out[0] = (B)p2; out[1] = (B)m; out[2] = curveThresh[p2][m]; goto done; }
            if (a[2] > 250) { st = 5; goto done; }
            ++writes; curveThresh[p2][m] = a[2]; st = 2; ok = 1; goto done;
        }
        if (cmd == 0x93 && n >= 5) {
            int total = a[2], start = a[3], cnt = a[4];
            if (mockNoCurve || a[1] != 3 || total > 250 || total > customCurveCount || start + cnt > total || n < 5 + cnt * 4) { st = 5; goto done; }
            st = 2; ok = 1;
            out[0] = a[0]; out[1] = a[1]; out[2] = a[2]; out[3] = a[3]; out[4] = a[4];
            memcpy(out + 5, customCurveBuf + start * 4, cnt * 4);
            goto done;
        }
        if (cmd == 0x13 && n >= 5) {
            int total = a[2], start = a[3], cnt = a[4];
            if (mockNoCurve || a[1] != 3 || total > 250 || start + cnt > total || n < 5 + cnt * 4 || start != customCurveSeq) { st = 5; goto done; }
            ++writes;
            customCurveCount = total;
            memcpy(customCurveBuf + start * 4, a + 5, cnt * 4);
            customCurveSeq += cnt;
            if (customCurveSeq >= total) {
                memcpy(customCurveActive, customCurveBuf, 1000);
                customCurveSeq = 0;
            }
            st = 2; ok = 1; goto done;
        }
        k = (cmd & 127) == 0x10 ? 0 : (cmd & 127) == 0x11 ? 1 : 2;
        p = a[0]; if (p > 1) { st = 5; goto done; }
        if (cmd >= 128) { st = 2; ok = 1; out[0] = (B)p; out[1] = (B)(k == 2 ? angleOn[p] : profiles[p][k]); out[2] = (B)profiles[p][k]; goto done; }
        if (k == 1 && p == 0 && a[1] == 3 && dropEnterCustomAck) {
            ++writes; profiles[0][1] = 3; customCurveSeq = 0; dropEnterCustomAck = 0; st = 4; goto done;
        }
        if (k == 1 && p == 0 && a[1] != 3) {
            if (failRestoreCurve) { st = 4; goto done; }
            if (mismatchRestoreCurve) { ++writes; customCurveSeq = 0; st = 2; ok = 1; goto done; }
        }
        ++writes; profiles[0][k] = profiles[p][k] = (k == 2 ? a[2] : a[1]); angleOn[0] = angleOn[p] = a[1];
        if (k == 1) customCurveSeq = 0;
        st = 2; ok = 1; goto done;
    }
    if (cls == 7) {
        if (!devHasCap(dev, DEV_BATTERY) && (cmd == 0x84 || cmd == 0x83 || cmd == 3 || cmd == 0x81 || cmd == 1)) {
            st = 5; goto done;
        }
        if (cmd == 0x84 && n == 2) { st = 2; ok = 1; out[1] = (B)charging; goto done; }
        if (cmd == 1) { ++writes; pct = a[0]; }
        if (cmd == 3) { ++writes; seconds = a[0] * 256 + a[1]; }
        st = 2;
        if ((cmd & 127) == 1) { out[0] = (B)pct; ok = (n == 1); goto done; }
        out[0] = (B)(seconds >> 8); out[1] = (B)seconds; ok = (n == 2); goto done;
    }
    if (cls == 0) {
        if (cmd == 0xc0 || cmd == 0x40) {
            int sel = a[0] ? 1 : 0;
            if (mockPollingV2Timeout == 1) { st = 4; goto done; }
            if (mockPollingV2Timeout == 2) { st = -1; goto done; }
            if (mockFailStoredRateRead && cmd == 0xc0 && sel == 1) { st = (mockFailStoredRateRead == 2) ? -1 : 4; goto done; }
            if (mockStoredRateZero && cmd == 0xc0 && sel == 1) { st = 2; ok = 1; out[0] = 1; out[1] = 0; goto done; }
            if (mockPollingV2Short == 2 && cmd == 0xc0) { st = -2; goto done; }
            if (mockPollingV2Short == 1 && cmd == 0xc0) {
                if (n == 2) { st = -2; goto done; }
                if (n == 1 && sel == 0) { st = 2; ok = 1; out[0] = 0; out[1] = (B)rates[0]; goto done; }
                st = 5; goto done;
            }
            if (mockPollingV2 == 0) { st = 5; goto done; }
            if (mockPollingV2 == 3) { st = 3; goto done; }
            if (mockPollingV2 == 2 && cmd == 0xc0) { st = 2; ok = 1; out[0] = (B)sel; out[1] = 0; goto done; }
            /* A wired DAV3 has a paired SET, not a readable wireless slot. */
            if (!devHasCap(dev, DEV_WIRELESS) && sel == 1 && !(pid == 0x00b2 && cmd == 0x40)) { st = 5; goto done; }
            if (cmd == 0x40) {
                ++writes;
                if (sel == 1 && failPersistRate) { st = 4; goto done; }
                rates[sel] = a[1];
                if (sel == 1 && (pid == 0x00E5 || pid == 0x00E6)) rates[0] = a[1];
            }
            st = 2; ok = 1;
            out[0] = (B)sel;
            out[1] = (B)rates[sel];
            goto done;
        }
        if (cmd == 0x8e || cmd == 0x0e) {
            if (pid != 0x00ea || n != 2 || a[0] != 1) { st = 5; goto done; }
            if (cmd == 0x0e) {
                if (a[1] != 1 && a[1] != 2 && a[1] != 8) { st = 5; goto done; }
                ++writes; rates[0] = a[1];
            }
            st = 2; ok = 1;
            out[0] = 1; out[1] = (B)rates[0];
            goto done;
        }
        /* A V2-only mock has no legacy divisor; never return its bit mask as one. */
        if (cmd == 0x85 && mockPollingV2Short == 1) { st = 5; goto done; }
        if (cmd == 5) { ++writes; rates[0] = a[0]; }
        st = 2; ok = 1;
        out[0] = (B)rates[0];
        goto done;
    }
done:
    mockStatus = st;
    if (outStatus) *outStatus = st;
    return ok;
}

int command(int cls, int cmd, B *a, int n, B out[80]) {
    return commandStatus(cls, cmd, a, n, out, NULL);
}

int main(void) {
    int v, w, i, hasV2 = 0, hasV2S = 0, hasStages = 0, mapCnt = 0;
    B prev[38], d[38], ids[8], rows[8][7];
    B bigIds[MAX_MAP_BUTTONS], bigRows[MAX_MAP_BUTTONS][7];

    /* 14 runtime mode table FPS tuples + 14 01 01 + unlisted (-1) */
    reg[7][0x42] = 0x14; reg[6][0x53] = 2; reg[6][0x62] = 2;
    CHECK(readSetting(2, &v) && v == 4);
    reg[7][0x42] = 0x25; reg[6][0x53] = 1; reg[6][0x62] = 1;
    CHECK(readSetting(2, &v) && v == 5);
    reg[7][0x42] = 0x28; reg[6][0x53] = 1; reg[6][0x62] = 1;
    CHECK(readSetting(2, &v) && v == 6);
    reg[7][0x42] = 0x28; reg[6][0x53] = 2; reg[6][0x62] = 1;
    CHECK(readSetting(2, &v) && v == 7);
    reg[7][0x42] = 0x19; reg[6][0x53] = 9; reg[6][0x62] = 9;
    CHECK(readSetting(2, &v) && v == -1);

    reg[7][0x42] = 0x14; reg[6][0x53] = 1; reg[6][0x62] = 1; w = writes;
    CHECK(readSetting(2, &v) && v == 3 && writes == w);
    CHECK(writeSetting(2, 0) && reg[7][0x42] == 0x11 && reg[6][0x53] == 1 && reg[6][0x62] == 1);
    CHECK(writes == w + 1 && readSetting(2, &v) && v == 0);
    CHECK(writeSetting(2, 3) && readSetting(2, &v) && v == 3);
    CHECK(writeSetting(2, 0));
    w = writes; CHECK(writeSetting(2, 0) && writes == w);
    /* Partial multi-field failure rolls back already-written field (07:42 -> 0x11) */
    badReg = 0x53; CHECK(!writeSetting(2, 2) && reg[7][0x42] == 0x11 && reg[6][0x62] == 1); badReg = -1;
    CHECK(readSetting(2, &v) && v == 0);
    CHECK(writeSetting(2, 2)); CHECK(readSetting(2, &v) && v == 2);
    badRead = 1; v = 91; CHECK(!readSetting(2, &v) && v == 91); badRead = 0;

    reg[13][0x48] = 0xcc; w = writes; CHECK(readSetting(3, &v) && v == -1);
    CHECK(!writeSetting(3, 1) && reg[13][0x48] == 0xcc && writes == w);
    reg[13][0x48] = 0xfc; CHECK(writeSetting(3, 1) && reg[13][0x48] == 0xfd);
    /* CPI downshift (key 4) & Rest deadzone (key 15) */
    reg[5][0x44] = 0x85; reg[6][0x6b] = 0xa0;
    CHECK(readSetting(4, &v) && v == 0 && readSetting(15, &v) && v == 1);
    CHECK(writeSetting(4, 1) && reg[5][0x44] == 0xc5 && reg[6][0x6b] == 0xa0);
    CHECK(writeSetting(4, 0) && reg[5][0x44] == 0x85 && reg[6][0x6b] == 0xa0);
    CHECK(!writeSetting(4, 2));
    CHECK(writeSetting(15, 0) && reg[6][0x6b] == 0x80 && readSetting(15, &v) && v == 0);
    CHECK(writeSetting(15, 2) && reg[6][0x6b] == 0xbf && readSetting(15, &v) && v == 2);
    CHECK(writeSetting(15, 1) && reg[6][0x6b] == 0xa0 && readSetting(15, &v) && v == 1);
    reg[6][0x6b] = 0x95; CHECK(readSetting(15, &v) && v == -1);
    reg[6][0x6b] = 0xa0;
    CHECK(!writeSetting(15, 3));

    /* Paired Landing Smoothing (key 5) & High-DPI Smoothing (key 16) */
    reg[12][0x4d] = 0x02; reg[24][0x54] = 0x90;
    CHECK(readSetting(5, &v) && v == -1);
    CHECK(writeSetting(5, 0) && reg[12][0x4d] == 0x02 && reg[24][0x54] == 0x02 && readSetting(5, &v) && v == 0);
    badReg = 0x54; CHECK(!writeSetting(5, 1) && !lastPresetRollbackFailed() && reg[12][0x4d] == 0x02 && reg[24][0x54] == 0x02); badReg = -1;
    CHECK(readSetting(5, &v) && v == 0);
    badReg = 0x54; dropSpiWriteAck = 2;
    CHECK(!writeSetting(5, 1) && !lastPresetRollbackFailed() && reg[12][0x4d] == 0x02 && reg[24][0x54] == 0x02);
    badReg = -1; dropSpiWriteAck = 0;
    CHECK(readSetting(5, &v) && v == 0);
    badReg = 0x54; dropSpiWriteAck = 1;
    CHECK(!writeSetting(5, 1) && lastPresetRollbackFailed() && reg[12][0x4d] == 0x02 && reg[24][0x54] == 0x04);
    clearPresetRollbackFailed();
    CHECK(!lastPresetRollbackFailed());
    badReg = -1; dropSpiWriteAck = 0;
    reg[24][0x54] = 0x02;
    CHECK(writeSetting(5, 1) && reg[12][0x4d] == 0x04 && reg[24][0x54] == 0x04 && readSetting(5, &v) && v == 1);
    CHECK(writeSetting(5, 2) && reg[12][0x4d] == 0x90 && reg[24][0x54] == 0x90 && readSetting(5, &v) && v == 2);
    CHECK(writeSetting(5, 3) && reg[12][0x4d] == 0x10 && reg[24][0x54] == 0x10 && readSetting(5, &v) && v == 3);
    CHECK(!writeSetting(5, 4));

    reg[13][0x4f] = 0x18;
    CHECK(readSetting(16, &v) && v == 0);
    CHECK(writeSetting(16, 1) && reg[13][0x4f] == 0x98 && readSetting(16, &v) && v == 1);
    CHECK(writeSetting(16, 2) && reg[13][0x4f] == 0x99 && readSetting(16, &v) && v == 2);
    CHECK(writeSetting(16, 3) && reg[13][0x4f] == 0x9a && readSetting(16, &v) && v == 3);
    CHECK(writeSetting(16, 0) && reg[13][0x4f] == 0x18 && readSetting(16, &v) && v == 0);
    reg[13][0x4f] = 0x1b; CHECK(readSetting(16, &v) && v == -1);
    reg[13][0x4f] = 0x9b; CHECK(readSetting(16, &v) && v == -1);
    reg[13][0x4f] = 0x18;
    CHECK(!writeSetting(16, 4));

    /* LOD asymmetric/symmetric & rollback */
    CHECK(probeLodAsymSupported());
    CHECK(readSetting(1, &v) && v == 1);
    CHECK(!readSetting(10, &v)); CHECK(writeSetting(10, (26 << 8) | 25)); CHECK(readSetting(1, &v) && v == 3);
    CHECK(readSetting(10, &v) && v == ((26 << 8) | 25)); w = writes; CHECK(writeSetting(10, v) && writes == w);
    CHECK(!writeSetting(1, 3) && writes == w); CHECK(!writeSetting(10, (2 << 8) | 2) && writes == w);
    CHECK(writeSetting(1, 0)); CHECK(readSetting(10, &v) && v == ((26 << 8) | 25));
    mismatchMode = 1; CHECK(!writeSetting(10, (2 << 8) | 1)); mismatchMode = 0;
    CHECK(writeSetting(10, (2 << 8) | 1)); CHECK(writeSetting(1, 2)); badCmd = 3; CHECK(!writeSetting(10, (2 << 8) | 1)); badCmd = -1;
    /* Bad header on 0B:8B/0B:85 rejected */
    mockLodBadHeader = 1;
    CHECK(!probeLodAsymSupported() && !readSetting(1, &v));
    mockLodBadHeader = 0;

    CHECK(writeSetting(6, 1) && readSetting(6, &v) && v == 1);
    profiles[0][2] = 0x80; angleOn[0] = 0;
    CHECK(readSetting(7, &v) && v == 0);
    angleOn[0] = 1; CHECK(!readSetting(7, &v)); angleOn[0] = 0;
    CHECK(writeSetting(7, -44) && readSetting(7, &v) && v == -44); CHECK(!writeSetting(7, 45));
    CHECK(writeSetting(11, 3) && readSetting(11, &v) && v == 3); CHECK(!writeSetting(11, 4));
    CHECK(writeSetting(8, 1800) && seconds == 1800); CHECK(writeSetting(8, 901) && seconds == 901);
    CHECK(writeSetting(8, 0) && seconds == 0); CHECK(writeSetting(8, 65535) && seconds == 65535);
    w = writes; CHECK(!writeSetting(8, -1) && !writeSetting(8, 65536) && writes == w);
    CHECK(writeSetting(9, 50) && pct == 128); CHECK(!writeSetting(9, 1));

    /* Wireless dual-selector polling rate: selector-1 write failure MUST roll back selector-0 cleanly! */
    failPersistRate = 1;
    CHECK(!writeSetting(0, 4000) && rates[0] == 8 && rates[1] == 8);
    CHECK(readSetting(0, &v) && v == 1000 && readWirelessRateStored(&v) && v == 1000);
    failPersistRate = 0;
    CHECK(writeSetting(0, 4000) && rates[0] == 2 && rates[1] == 2 && readWirelessRateStored(&v) && v == 4000);
    w = writes; CHECK(writeSetting(0, 4000) && writes == w);

    /* Receiver LED (key 14), charging (07:84), receiver conn (00:B8) */
    CHECK(readSetting(14, &v) && v == 1);
    CHECK(writeSetting(14, 3) && rxLed == 3 && readSetting(14, &v) && v == 3);
    CHECK(!writeSetting(14, 4));
    CHECK(readCharging(&v) && v == 1);
    CHECK(readReceiverConn(&v) && v == 1);
    CHECK(readReceiverSlots(&v) && v == 3);
    {
        B sv[8] = {0};
        CHECK(readReceiverSlotVersions(sv) && sv[0] == 1 && sv[1] == 15 && sv[4] == 1 && sv[5] == 14);
    }

    pid = 0xc0; mockPollingV2 = 0;
    CHECK(!readSetting(14, &v) && !readWirelessRateStored(&v) && !readReceiverSlots(&v));
    CHECK(readCharging(&v) && v == 1); /* Dual-mode wired USB (0x00C0) supports battery/charging! */
    {
        B sv[8] = {0};
        CHECK(!readReceiverSlotVersions(sv));
    }
    CHECK(probePollingCapabilities(&hasV2, &hasV2S) && !hasV2 && !hasV2S);
    CHECK(!writeSetting(0, 8000)); CHECK(writeSetting(0, 125) && rates[0] == 8);

    /* Stages & standalone active stage (04:80 / 04:00) */
    stages[0] = stages[1] = 1; stages[2] = 5;
    for (i = 0; i < 5; i++) {
        int o = 3 + 7 * i;
        stages[o] = (B)(i + 1); stages[o + 1] = stages[o + 3] = 6; stages[o + 2] = stages[o + 4] = 64;
        stages[o + 5] = 123; stages[o + 6] = 213;
    }
    activeStage = 2; stages[1] = 5;
    CHECK(readActiveStage(&v) && v == 2 && readStages(prev) && prev[1] == 5);
    CHECK(writeActiveStage(3) && activeStage == 3 && stages[1] == 5 && readActiveStage(&v) && v == 3);
    mockDropActiveStageAck = 1; CHECK(writeActiveStage(4) && activeStage == 4); CHECK(writeActiveStage(3));
    CHECK(!writeActiveStage(6));
    badCmd = 0x80; w = writes; CHECK(!writeActiveStage(2) && writes == w); badCmd = -1;
    activeStage = 1; stages[1] = 1;
    {
        B badTbl[38];
        memcpy(badTbl, stages, 38);
        badTbl[4] = 0; badTbl[5] = 50;
        CHECK(!writeStages(stages, badTbl));
    }

    CHECK(readStages(prev)); memcpy(d, prev, 38); d[1] = 2; CHECK(writeStages(prev, d) && stages[1] == 2); CHECK(!writeStages(prev, d));
    CHECK(readStages(prev)); memcpy(d, prev, 38); ++d[8]; CHECK(!writeStages(prev, d)); d[8]--; d[1] = 6; CHECK(!writeStages(prev, d));
    memcpy(d, prev, 38); d[1] = d[2] = 1;
    CHECK(writeStages(prev, d) && stages[2] == 1);
    CHECK(readStages(prev) && prev[2] == 1); memcpy(d, prev, 38); d[1] = d[2] = 5;
    for (i = 1; i < 5; ++i) {
        int j, o = 3 + 7 * i, fv = factoryStageCpi(i);
        d[o] = (B)(i + 1);
        for (j = 0; j < 3; ++j) { d[o + 1 + j * 2] = (B)(fv >> 8); d[o + 2 + j * 2] = (B)fv; }
    }
    d[9 + 7 * 4] ^= 1; w = writes; CHECK(!writeStages(prev, d) && writes == w); d[9 + 7 * 4] ^= 1;
    d[4 + 7 * 4] = 0x17; d[5 + 7 * 4] = 0x70;
    CHECK(writeStages(prev, d) && stages[1] == 5 && stages[2] == 5);
    CHECK(stages[8] == 123 && stages[9] == 213 && stages[8 + 28] == 25 && stages[9 + 28] == 0);

    CHECK(readMapping(0, ids, rows) && ids[0] == 2 && rows[7][6] == 15);
    CHECK(readMapping(1, ids, rows) && rows[7][6] == 25);
    rows[0][0] = 77; badId = 1; CHECK(!readMapping(1, ids, rows) && rows[0][0] == 77);
    badId = 0; CHECK(readMapping(1, ids, rows)); CHECK(copyAssignment(1, ids[1], ids[0], rows[1], rows[0]));
    CHECK(!copyAssignment(1, ids[1], ids[0], rows[1], rows[0])); CHECK(readMapping(1, ids, rows) && !memcmp(rows[1], rows[0], 7));
    CHECK(readMapping(0, ids, rows) && memcmp(rows[1], rows[0], 7)); CHECK(!copyAssignment(0, ids[1], ids[0], rows[1], rows[0]));

    reg[0][0x40] = 3; CHECK(writeSetting(13, 1) && reg[0][0x40] == 0x83); CHECK(writeSetting(13, 0) && reg[0][0x40] == 3);
    CHECK(writeSetting(12, 1) && reg[0][0x56] == 13); reg[0][0x56] = 3; CHECK(!writeSetting(12, 0));

    /* 0B:92/12 Curve threshold & 0B:93/13 Custom 250-point float curve tests */
    {
        float curveIn[CURVE_POINTS], curveOut[CURVE_POINTS];
        int ci;
        for (ci = 0; ci < CURVE_POINTS; ci++) {
            float one = 1.0f;
            memcpy(customCurveBuf + ci * 4, &one, 4);
            curveIn[ci] = 1.00f + (float)ci * 0.004f;
        }
        CHECK(readCurveThreshold(2, &v) && v == 0);
        CHECK(writeCurveThreshold(2, 18) && curveThresh[0][2] == 18 && curveThresh[1][2] == 18);
        CHECK(readCurveThreshold(2, &v) && v == 18);
        CHECK(!writeCurveThreshold(2, 251) && !writeCurveThreshold(4, 10));
        CHECK(readCustomCurve(curveOut) && curveOut[0] == 1.0f && curveOut[249] == 1.0f);
        customCurveSeq = 7;
        CHECK(writeCustomCurve(curveIn));
        CHECK(readCustomCurve(curveOut) && memcmp(curveOut, curveIn, sizeof curveIn) == 0);
        CHECK(memcmp(customCurveActive, curveIn, sizeof curveIn) == 0);

        badCmd = 0x91; w = writes; CHECK(!writeCustomCurve(curveIn) && writes == w); badCmd = -1;
        profiles[0][1] = 1; profiles[1][1] = 1; customCurveSeq = 7;
        CHECK(writeCustomCurve(curveIn));
        CHECK(readSetting(11, &v) && v == 1);
        profiles[0][1] = 1; profiles[1][1] = 1; dropEnterCustomAck = 1;
        CHECK(!writeCustomCurve(curveIn));
        CHECK(readSetting(11, &v) && v == 1);
        profiles[0][1] = 1; badCmd = 0x13;
        CHECK(!writeCustomCurve(curveIn));
        badCmd = -1; CHECK(readSetting(11, &v) && v == 1);
        profiles[0][1] = 2; failRestoreCurve = 1;
        CHECK(!writeCustomCurve(curveIn) && lastCurveRestoreFailed());
        clearCurveRestoreFailed(); CHECK(!lastCurveRestoreFailed());
        failRestoreCurve = 0;
        profiles[0][1] = 2; mismatchRestoreCurve = 1;
        CHECK(!writeCustomCurve(curveIn) && lastCurveRestoreFailed());
        clearCurveRestoreFailed();
        mismatchRestoreCurve = 0;
        profiles[0][1] = 3;

        curveIn[0] = 0.15f; curveIn[1] = 4.50f;
        CHECK(writeCustomCurve(curveIn) && readCustomCurve(curveOut) &&
              curveOut[0] == 0.15f && curveOut[1] == 4.50f);
        curveIn[10] = 5.5f;
        CHECK(!writeCustomCurve(curveIn));
        curveIn[10] = 1.0f; curveIn[0] = 0.05f;
        CHECK(!writeCustomCurve(curveIn));
        {
            unsigned nanBits = 0x7fc00000u;
            float nanVal;
            memcpy(&nanVal, &nanBits, 4);
            curveIn[0] = nanVal;
            CHECK(!writeCustomCurve(curveIn));
        }
    }

    /* Profile (a): Viper V3 Pro Wireless 8K (0x00C1) */
    pid = 0xc1; mockPollingV2 = 1; mockDpiStages = 1; mockZeroStageReserved = 0;
    mockMapCount = 8; mockNoHook = 0; mockNoCurve = 0;
    CHECK(probePollingCapabilities(&hasV2, &hasV2S) && hasV2 && hasV2S);
    CHECK(readStagesEx(prev, &hasStages) && hasStages);
    /* HyperPolling device must NEVER fall back to legacy 00:05 on write */
    mockPollingV2 = 0; w = writes;
    CHECK(!writeSetting(0, 1000) && writes == w);
    mockPollingV2 = 1;

    /* Profile (b): DeathAdder V3 Wired 8K (0x00B2) - pure wired, no battery/receiver, 8K 00:C0, 0B:86 livehook */
    pid = 0x00B2; mockPollingV2 = 1; mockDpiStages = 1; mockZeroStageReserved = 2;
    mockNoHook = 0; mockNoCurve = 0; rates[0] = 8;
    CHECK(probePollingCapabilities(&hasV2, &hasV2S) && hasV2 && !hasV2S);
    CHECK(!readWirelessRateStored(&v) && !readCharging(&v) && !readReceiverConn(&v) && !readSetting(14, &v));
    w = writes;
    CHECK(writeSetting(0, 8000) && rates[0] == 1 && readSetting(0, &v) && v == 8000);
    CHECK(writes == w + 2 && rates[1] == 1);
    CHECK(writeSetting(2, 1) && readSetting(2, &v) && v == 1);
    stages[0] = stages[1] = 1; stages[2] = 1;
    stages[3] = 1; stages[4] = 6; stages[5] = 64; stages[6] = 6; stages[7] = 64; stages[8] = 0; stages[9] = 0;
    CHECK(readStagesEx(prev, &hasStages) && hasStages);
    /* Newly added stage with firmware-filled non-zero reserved bytes (0x1234) accepted on readback */
    memcpy(d, prev, 38); d[1] = 2; d[2] = 2; d[10] = 2;
    d[11] = 0x03; d[12] = 0x20; d[13] = 0x03; d[14] = 0x20;
    d[15] = (B)(factoryStageCpi(1) >> 8); d[16] = (B)factoryStageCpi(1);
    CHECK(writeStages(prev, d) && stages[2] == 2 && stages[15] == 0x12 && stages[16] == 0x34);
    CHECK(readStagesEx(prev, &hasStages)); memcpy(d, prev, 38); d[1] = 1; mockDropStageAck = 1; CHECK(writeStages(prev, d) && stages[1] == 1);
    mockZeroStageReserved = 1;
    CHECK(readStagesEx(prev, &hasStages));
    memcpy(d, prev, 38); d[4] = (35000 >> 8); d[5] = (35000 & 255);
    CHECK(!writeStages(prev, d));

    /* Profile (c): Basilisk V3 Wired 1K (0x0099) */
    pid = 0x0099; mockPollingV2 = 0; mockDpiStages = 1; mockZeroStageReserved = 1;
    mockMapCount = 11; mockNoHook = 1; mockNoCurve = 1; rates[0] = 4;
    CHECK(probePollingCapabilities(&hasV2, &hasV2S) && !hasV2 && !hasV2S);
    CHECK(readSetting(0, &v) && v == 250);
    CHECK(writeSetting(0, 500) && rates[0] == 2 && readSetting(0, &v) && v == 500);
    CHECK(writeSetting(0, 250) && rates[0] == 4 && readSetting(0, &v) && v == 250);
    CHECK(writeSetting(0, 1000) && rates[0] == 1 && readSetting(0, &v) && v == 1000);
    CHECK(!writeSetting(0, 2000));
    CHECK(readMappingEx(0, &mapCnt, bigIds, bigRows) && mapCnt == 11 && bigIds[10] == 12);
    CHECK(!readMapping(0, ids, rows));
    CHECK(!readSetting(2, &v)); /* Blocked locally by DEV_SPI_ALLOW whitelist */
    CHECK(!readCurveThreshold(0, &v) && lastCommandStatus() == 5);
    CHECK(readStagesEx(prev, &hasStages));
    memcpy(d, prev, 38); d[4] = (27000 >> 8); d[5] = (27000 & 255);
    CHECK(!writeStages(prev, d));
    pid = 0x0098;
    CHECK(readStagesEx(prev, &hasStages));
    memcpy(d, prev, 38); d[4] = (8000 >> 8); d[5] = (8000 & 255);
    CHECK(!writeStages(prev, d));

    /* Profile (d): Legacy Razer Mouse (0x005C DeathAdder Elite) - 04:85 single XY DPI */
    pid = 0x005C; mockPollingV2 = 0; mockDpiStages = 0; mockSingleX = 1200; mockSingleY = 1200;
    CHECK(readStagesEx(prev, &hasStages) && !hasStages && prev[2] == 1 && ((prev[4] << 8) | prev[5]) == 1200);
    memcpy(d, prev, 38); d[4] = (3200 >> 8); d[5] = (3200 & 255); d[6] = (3200 >> 8); d[7] = (3200 & 255);
    CHECK(writeStages(prev, d) && mockSingleX == 3200 && mockSingleY == 3200);
    CHECK(readStagesEx(prev, &hasStages));
    memcpy(d, prev, 38); d[2] = 2; d[10] = 2; d[11] = 3; d[12] = 32; d[13] = 3; d[14] = 32;
    CHECK(!writeStages(prev, d));

    /* Profile (e): Unknown Future Razer PID (0x00FF) - read-only probing works, writes refused! */
    pid = 0x00FF; mockPollingV2 = 1; mockDpiStages = 1; mockZeroStageReserved = 1;
    mockNoHook = 0; mockNoCurve = 0; rates[0] = 1;
    CHECK(probePollingCapabilities(&hasV2, &hasV2S) && hasV2 && !hasV2S);
    CHECK(readSetting(0, &v) && v == 8000);
    CHECK(!writeSetting(0, 4000));
    pid = 0x00E5;
    CHECK(readStagesEx(prev, &hasStages));
    memcpy(d, prev, 38); d[4] = (50000 >> 8); d[5] = (50000 & 255); d[6] = (50000 >> 8); d[7] = (50000 & 255);
    CHECK(writeStages(prev, d));
    CHECK(readStagesEx(prev, &hasStages));
    memcpy(d, prev, 38); d[4] = (50050 >> 8); d[5] = (50050 & 255);
    CHECK(!writeStages(prev, d));
    pid = 0x00FF;
    /* Timeout (4) or real I/O error (-1) on 00:C0 or 04:86 MUST NEVER fall back */
    mockPollingV2Timeout = 1;
    CHECK(!probePollingCapabilities(&hasV2, &hasV2S) && !readSetting(0, &v) && lastCommandStatus() == 4);
    mockPollingV2Timeout = 2;
    CHECK(!probePollingCapabilities(&hasV2, &hasV2S) && !readSetting(0, &v) && lastCommandStatus() == -1);
    mockPollingV2Timeout = 0;
    mockDpiStages = -1;
    CHECK(!readStagesEx(prev, &hasStages) && lastCommandStatus() == -1);
    mockDpiStages = 1;
    /* NOT_SUPPORTED (5), FAILURE (3), zeroed (2) fall back cleanly on read */
    mockPollingV2 = 0; rates[0] = 4;
    CHECK(probePollingCapabilities(&hasV2, &hasV2S) && !hasV2 && !hasV2S && readSetting(0, &v) && v == 250);
    mockPollingV2 = 3; rates[0] = 2;
    CHECK(probePollingCapabilities(&hasV2, &hasV2S) && !hasV2 && !hasV2S && readSetting(0, &v) && v == 500);
    mockPollingV2 = 2; rates[0] = 1;
    CHECK(probePollingCapabilities(&hasV2, &hasV2S) && !hasV2 && !hasV2S && readSetting(0, &v) && v == 1000);
    mockDpiStages = 3; mockSingleX = 1600; mockSingleY = 1600;
    CHECK(readStagesEx(prev, &hasStages) && !hasStages && ((prev[4] << 8) | prev[5]) == 1600);
    mockDpiStages = 2; mockSingleX = 2400; mockSingleY = 2400;
    CHECK(readStagesEx(prev, &hasStages) && !hasStages && ((prev[4] << 8) | prev[5]) == 2400);
    /* Wireless mouse with transient selector-1 read timeout (4) or I/O error (-1) fails probe & write */
    pid = 0xc1; mockPollingV2 = 1; mockDpiStages = 1; rates[0] = 8; rates[1] = 4;
    mockFailStoredRateRead = 1;
    CHECK(!probePollingCapabilities(&hasV2, &hasV2S) && !writeSetting(0, 1000));
    mockFailStoredRateRead = 2;
    CHECK(!probePollingCapabilities(&hasV2, &hasV2S) && !writeSetting(0, 1000));
    mockFailStoredRateRead = 0;

    /* Profile (f): DeathAdder V3 Pro Wired (0x00B6) - short reply (-2) falls back to 00:85/00:05, 38B stages, stock LOD mode=0, dual-mode charging */
    pid = 0x00B6; mockPollingV2 = 1; mockPollingV2Short = 2; mockDpiStages = 38; mockZeroStageReserved = 1;
    mockNoHook = 1; mockNoCurve = 1; rates[0] = 2;
    CHECK(readCharging(&v) && v == 1);
    CHECK(probePollingCapabilities(&hasV2, &hasV2S) && !hasV2 && !hasV2S);
    CHECK(readSetting(0, &v) && v == 500);
    CHECK(writeSetting(0, 1000) && rates[0] == 1 && readSetting(0, &v) && v == 1000);
    CHECK(!writeSetting(0, 2000));
    stages[0] = stages[1] = 1; stages[2] = 2;
    stages[3] = 1; stages[4] = 0x03; stages[5] = 0x20; stages[6] = 0x03; stages[7] = 0x20; stages[8] = 0; stages[9] = 0;
    stages[10] = 2; stages[11] = 0x06; stages[12] = 0x40; stages[13] = 0x06; stages[14] = 0x40; stages[15] = 0; stages[16] = 0;
    CHECK(readStagesEx(prev, &hasStages) && hasStages && prev[2] == 2);
    memcpy(d, prev, 38); d[1] = 2; d[11] = 0x0C; d[12] = 0x80; d[13] = 0x0C; d[14] = 0x80;
    CHECK(writeStages(prev, d) && stages[1] == 2 && stages[11] == 0x0C && stages[12] == 0x80);
    /* Stock LOD mode=0 returns -1 (distinct from sym Low=0), and failing mid-write flags lodRollbackFailed without writing (0,0) */
    mode = 0; sym = 0; mockNoLodAsym = 0;
    CHECK(readSetting(1, &v) && v == -1);
    badCmd = 11;
    CHECK(!writeSetting(1, 0) && lastLodRollbackFailed() && mode == 0);
    clearLodRollbackFailed(); CHECK(!lastLodRollbackFailed());
    badCmd = -1;
    CHECK(writeSetting(1, 0) && mode == 1 && sym == 0 && readSetting(1, &v) && v == 0);
    CHECK(writeSetting(1, 2) && mode == 1 && sym == 2 && readSetting(1, &v) && v == 2);

    /* Profile (g): DeathAdder V3 Pro Stock 1K Wireless (0x00B7) - max 1000 Hz, 1-byte 00:C0, symmetric-only LOD + 0B:03 status 5 */
    pid = 0x00B7; mockPollingV2 = 1; mockPollingV2Short = 1; mockStoredRateZero = 1; rates[0] = 8;
    CHECK(probePollingCapabilities(&hasV2, &hasV2S) && hasV2 && !hasV2S);
    CHECK(readSetting(0, &v) && v == 1000);
    CHECK(!writeSetting(0, 4000) && !writeSetting(0, 8000)); /* Stock 1K dongle caps at 1000 Hz */
    CHECK(writeSetting(0, 500) && rates[0] == 16 && readSetting(0, &v) && v == 500);
    mockNoLodAsym = 1; mockLodCalibUnsupported = 1; mode = 1; sym = 1;
    CHECK(!probeLodAsymSupported());
    CHECK(writeSetting(1, 0) && mode == 1 && sym == 0 && readSetting(1, &v) && v == 0);
    mockNoLodAsym = 0; mockLodCalibUnsupported = 0;

    /* Profile (h): HyperPolling Wireless Dongle (0x00B3) - 8K + verified 0xFF stored rate probe/write/rollback */
    pid = 0x00B3; mockPollingV2 = 1; mockPollingV2Short = 1; mockStoredRateZero = 1; mockRxStoredSupport = 1;
    rates[0] = 8; rxStoredRate = 8;
    CHECK(probePollingCapabilities(&hasV2, &hasV2S) && hasV2 && hasV2S);
    CHECK(readWirelessRateStored(&v) && v == 1000);
    CHECK(writeSetting(0, 2000) && rates[0] == 4 && rxStoredRate == 4 && readSetting(0, &v) && v == 2000);
    CHECK(readWirelessRateStored(&v) && v == 2000);
    CHECK(writeSetting(0, 4000) && rates[0] == 2 && rxStoredRate == 2 && readSetting(0, &v) && v == 4000);
    mockFailRxStoredWrite = 1;
    CHECK(!writeSetting(0, 8000) && rates[0] == 2 && rxStoredRate == 2); /* Selector-0 rolled back on 0xFF selector-1 fail */
    mockFailRxStoredWrite = 0;
    /* 0xFF probe transient failure (4 / -1 / 1) must abort writeSetting without writing selector 0 */
    {
        int prevW = writes;
        mockFailRxStoredRead = 1; CHECK(!writeSetting(0, 8000) && writes == prevW);
        mockFailRxStoredRead = 2; CHECK(!writeSetting(0, 8000) && writes == prevW);
        mockFailRxStoredRead = 3; CHECK(!writeSetting(0, 8000) && writes == prevW);
        mockFailRxStoredRead = 0;
    }
    CHECK(writeSetting(0, 8000) && rates[0] == 1 && rxStoredRate == 1 && readSetting(0, &v) && v == 8000);
    /* Profile (h) DPI 35K support on 0x00B3 */
    mockDpiStages = 1;
    memset(stages, 0, sizeof stages); stages[0] = 1; stages[1] = 1; stages[2] = 1;
    stages[3] = 1; stages[4] = 0x88; stages[5] = 0xB8; stages[6] = 0x88; stages[7] = 0xB8; /* 35000 DPI */
    CHECK(readStages(prev) && prev[4] == 0x88 && prev[5] == 0xB8);
    mockPollingV2Short = 0; mockStoredRateZero = 0; mockRxStoredSupport = 0;

    /* Profile (i): Mouse Dock Pro (0x00A4) & Viper V3 Pro SE 1K Wireless (0x00DF) */
    pid = 0x00A4; mockPollingV2 = 1; mockPollingV2Short = 1; mockStoredRateZero = 1; mockRxStoredSupport = 1;
    rates[0] = 8; rxStoredRate = 8;
    CHECK(probePollingCapabilities(&hasV2, &hasV2S) && hasV2 && hasV2S);
    CHECK(writeSetting(0, 8000) && rates[0] == 1 && rxStoredRate == 1 && readSetting(0, &v) && v == 8000);
    mockPollingV2Short = 0; mockStoredRateZero = 0; mockRxStoredSupport = 0;
    pid = 0x00DF; mockPollingV2 = 1; mockPollingV2Short = 1; mockStoredRateZero = 1; rates[0] = 8;
    CHECK(readSetting(0, &v) && v == 1000);
    CHECK(!writeSetting(0, 4000) && !writeSetting(0, 8000)); /* Stock 1K dongle caps at 1000 Hz */
    CHECK(writeSetting(0, 500) && rates[0] == 16 && readSetting(0, &v) && v == 500);
    mockPollingV2Short = 0; mockStoredRateZero = 0;

    /* L3 Power/Battery gating & validation + writeActiveStage bounds + mode==0 asym 0B:05 fail */
    pid = 0x00B2; /* Pure wired, no battery */
    CHECK(!readCharging(&v) && !readSetting(8, &v) && !readSetting(9, &v));
    CHECK(!writeSetting(8, 300) && !writeSetting(9, 20));
    pid = 0x00C1;
    charging = 2; CHECK(!readCharging(&v)); /* Reject non-0/1 charging byte */
    charging = 0; CHECK(readCharging(&v) && v == 0);
    charging = 1; CHECK(readCharging(&v) && v == 1);
    pct = 0; CHECK(!readSetting(9, &v)); /* Reject decoded low-battery < 5 */
    pct = 51; CHECK(readSetting(9, &v) && v == 20);
    {
        int prevW = writes;
        CHECK(!writeSetting(9, 4) && !writeSetting(9, 101) && writes == prevW);
        CHECK(!writeSetting(8, -1) && !writeSetting(8, 65536) && writes == prevW);
    }
    /* writeActiveStage rejects stage > count */
    mockDpiStages = 1;
    memset(stages, 0, sizeof stages); stages[0] = 1; stages[1] = 1; stages[2] = 2;
    stages[3] = 1; stages[4] = 0x03; stages[5] = 0x20; stages[6] = 0x03; stages[7] = 0x20;
    stages[10] = 2; stages[11] = 0x06; stages[12] = 0x40; stages[13] = 0x06; stages[14] = 0x40;
    CHECK(!writeActiveStage(3));
    CHECK(writeActiveStage(2) && activeStage == 2);
    /* mode==0 write asymmetric LOD failing at 0B:05 NEVER writes (0,0) to 0B:0B */
    mode = 0; sym = 0; lift = 0; land = 0; calibration = 0; mockLodWroteZeroZero = 0;
    badCmd = 5;
    CHECK(!writeSetting(10, (2 << 8) | 1) && lastLodRollbackFailed() && !mockLodWroteZeroZero);
    clearLodRollbackFailed();
    badCmd = -1;

    /* L3 differentiation checks: dry-cell, BT fixed 125 Hz, rx LED gate, SPI whitelist */
    pid = 0x0083; /* Basilisk X HyperSpeed: dry-cell AA */
    CHECK(!readCharging(&v));
    CHECK(readSetting(8, &v) && readSetting(9, &v));
    pid = 0x0095; /* Orochi V2 Bluetooth: fixed 125 Hz read-only, dry-cell */
    CHECK(!readCharging(&v));
    CHECK(readSetting(0, &v) && v == 125);
    CHECK(!writeSetting(0, 1000) && !writeSetting(0, 125));
    CHECK(!readWirelessRateStored(&v));
    {
        int hv2 = 99, hvs = 99;
        CHECK(probePollingCapabilities(&hv2, &hvs) && hv2 == 0 && hvs == 0);
    }
    pid = 0x00B7; /* Stock 1K mini dongle: no configurable receiver LED */
    CHECK(!readSetting(14, &v) && !writeSetting(14, 1));
    pid = 0x00C1; /* Native 8K dongle: configurable indicator LED */
    CHECK(readSetting(14, &v));
    /* Viper V4 Pro Gen-3 (0x00E5 / 0x00E6) full livehook + Flash persist + Frame Sync test suite
       (Protocol credit: Qiye-Theideamaker/ViperV4Pro-OpenConfig) */
    {
        FrameSyncInfo v4fs;
        pid = 0x00E6; mockPollingV2 = 1; mockNoHook = 0; rates[0] = 1; rates[1] = 1; /* 8000 Hz */
        mockV4pPersistActive = 0; mockV4pFlags = mockV4pDz = mockV4pLandA = mockV4pLandB = mockV4pFps = 0;
        reg[0][0x00] = 0x5A; reg[0][0x07] = 0xE6; reg[0][0x0F] = 0x01; reg[0][0x10] = 0x01;
        reg[0][0x40] = 0x83; reg[0][0x56] = 0x00; reg[5][0x44] = 0x44; reg[6][0x6B] = 0x28;
        reg[12][0x4D] = 0x02; reg[24][0x54] = 0x20;
        reg[24][0x40] = 0x41; reg[24][0x41] = 0x11; reg[24][0x46] = 0x80; reg[6][0x53] = 0x02;
        CHECK(readSetting(2, &v) && v == 0);
        CHECK(!readSetting(3, &v) && !writeSetting(3, 1));
        CHECK(!readSetting(16, &v) && !writeSetting(16, 1));
        CHECK(readSetting(4, &v) && v == 0);
        CHECK(readSetting(5, &v) && v == 2);
        CHECK(readSetting(12, &v) && v == 0);
        CHECK(readSetting(13, &v) && v == 1);
        CHECK(readSetting(15, &v) && v == 2);
        CHECK(writeSetting(4, 1) && readSetting(4, &v) && v == 1 && (reg[5][0x44] & 0x40) == 0 && mockV4pPersistActive);
        CHECK(writeSetting(5, 1) && readSetting(5, &v) && v == 1 && reg[12][0x4D] == 0x02 && reg[24][0x54] == 0x02 && mockV4pLandB == 0x02);
        CHECK(writeSetting(5, 0) && readSetting(5, &v) && v == 0 && reg[12][0x4D] == 0x00 && reg[24][0x54] == 0x00 && mockV4pLandA == 0x00);
        CHECK(writeSetting(12, 1) && readSetting(12, &v) && v == 1 && reg[0][0x56] == 0x0D && (mockV4pFlags & 0x02));
        CHECK(writeSetting(13, 0) && readSetting(13, &v) && v == 0 && (reg[0][0x40] & 0x80) == 0 && !(mockV4pFlags & 0x01));
        CHECK(writeSetting(15, 0) && readSetting(15, &v) && v == 0 && (reg[6][0x6B] & 0x3F) == 0x00 && mockV4pDz == 0x00);
        CHECK(!writeSetting(2, 1) && !writeSetting(2, 2));
        /* v1.13.02 contract: 8K+16K writes fpsOverride=0, oc16k=1 (0x08), and reads back as preset 4 */
        CHECK(writeSetting(2, 4) && readSetting(2, &v) && v == 4 && mockV4pFps == 0 && (mockV4pFlags & 0x08) && !(mockV4pFlags & 0x10));
        /* 4K+16K writes fpsOverride=4, oc16k=1 */
        rates[0] = 2; rates[1] = 2;
        CHECK(writeSetting(2, 4) && readSetting(2, &v) && v == 4 && mockV4pFps == 4 && (mockV4pFlags & 0x08));
        /* 4K+4K native follow polling writes fpsOverride=0, oc16k=0 */
        CHECK(writeSetting(2, 2) && readSetting(2, &v) && v == 0 && mockV4pFps == 0 && !(mockV4pFlags & 0x08));
        /* Restore 8K + 16K, then Free Async must preserve oc16k -> flags=0x18 (16K Async) */
        rates[0] = 1; rates[1] = 1;
        CHECK(writeSetting(2, 4) && mockV4pFps == 0 && (mockV4pFlags & 0x08));
        CHECK(readFrameSync(&v4fs) && v4fs.supported && (v4fs.flags & FS_FLAG_ENABLE) && v4fs.pSpan == 0x5A);
        CHECK(v4fs.v4PersistRead && v4fs.v4QualityRead && v4fs.v4DividersRead);
        CHECK(writeFrameSyncConfig(0, 18, 6, 0) && reg[24][0x40] == 0x00 && reg[24][0x46] == 0x00 && reg[6][0x53] == 0x01 && (mockV4pFlags & 0x18) == 0x18);
        CHECK(readFrameSync(&v4fs) && v4fs.supported && !(v4fs.flags & FS_FLAG_ENABLE));
        reg[24][0x40] = 0x41; reg[24][0x46] = 0x80;
        CHECK(writeFrameSyncConfig(2, 18, 6, 0) && reg[24][0x41] == 0x10 && (mockV4pFlags & 0x08) && !(mockV4pFlags & 0x10));
        CHECK(readFrameSync(&v4fs) && (v4fs.flags & (FS_FLAG_ENABLE | FS_FLAG_ALLOW_8K)) == (FS_FLAG_ENABLE | FS_FLAG_ALLOW_8K));
        CHECK(resetFrameSyncTelemetry() && !mockV4pPersistActive && reg[24][0x41] == 0x11 && reg[6][0x6B] == 0x28 && reg[24][0x54] == 0x20);
    }
    pid = 0x005C; /* 5G 16K: raw SPI blocked */
    CHECK(!readSetting(2, &v) && !writeSetting(2, 1));
    pid = 0x00C4; /* Focus X 26K: Motion Sync blocked, FPS+Rest allowed */
    CHECK(!readSetting(3, &v) && !writeSetting(3, 1));
    /* Corrupted 1..5 stage table must fail without falling back to 04:85 */
    pid = 0x00B6; mockDpiStages = 1;
    memset(stages, 0, sizeof stages); stages[0] = 1; stages[1] = 1; stages[2] = 2;
    CHECK(!readStagesEx(prev, &hasStages));
    /* Known-device invariant checks */
    {
        int a, b, cnt = 0;
        const RazerDeviceInfo *tbl = knownRazerDevices(&cnt);
        const RazerDeviceInfo *bt = findKnownRazerDevice(0x0095);
        const RazerDeviceInfo *hp = findKnownRazerDevice(0x00B3);
        const RazerDeviceInfo *dk = findKnownRazerDevice(0x00A4);
        CHECK(tbl != NULL && cnt > 0);
        for (a = 0; a < cnt; a++) {
            CHECK(tbl[a].name && tbl[a].name[0] != 0);
            if (devHasCap(&tbl[a], DEV_RX_POLLING_PROXY)) CHECK(tbl[a].pollingProto == POLL_V2_ONLY);
            if (devHasCap(&tbl[a], DEV_DRY_CELL)) CHECK(!devCanQueryCharge(&tbl[a]));
            for (b = a + 1; b < cnt; b++) CHECK(tbl[a].pid != tbl[b].pid);
        }
        CHECK(bt && bt->pollingProto == POLL_BT_FIXED && !devCanQueryCharge(bt));
        CHECK(hp && dk && devHasCap(hp, DEV_RX_POLLING_PROXY) && devHasCap(dk, DEV_RX_POLLING_PROXY));
    }
    /* copyWide / appendWide boundary contract checks */
    {
        wchar_t buf[5] = L"xxxx";
        CHECK(!copyWide(NULL, 5, L"abc") && !copyWide(buf, 0, L"abc"));
        CHECK(copyWide(buf, 5, NULL) && buf[0] == 0);
        CHECK(!copyWide(buf, 5, L"abcdef") && wcscmp(buf, L"abcd") == 0 && buf[4] == 0);
        CHECK(copyWide(buf, 5, L"ab") && !appendWide(buf, 5, L"cdef") && wcscmp(buf, L"abcd") == 0 && buf[4] == 0);
        CHECK(appendWide(buf, 5, NULL) && !appendWide(buf, 5, L"z") && wcscmp(buf, L"abcd") == 0);
    }
    /* Curve restore failure flag sanity */
    clearCurveRestoreFailed();
    CHECK(!lastCurveRestoreFailed());
    CHECK(frameSyncIsD2Mode(0x02) && frameSyncIsD2Mode(0x05) && frameSyncIsD2Mode(0x08) && frameSyncIsD2Mode(0x0B));
    CHECK(!frameSyncIsD2Mode(0x09) && !frameSyncIsD2Mode(0x0C) && !frameSyncIsD2Mode(0xFF));
    pid = 0x00C1;
    CHECK(!writeFrameSyncConfig(-1, 18, 10, 1) && !writeFrameSyncConfig(3, 18, 10, 1));
    CHECK(!writeFrameSyncConfig(1, 5, 10, 1) && !writeFrameSyncConfig(1, 61, 10, 1));
    CHECK(!writeFrameSyncConfig(1, 18, 0, 1) && !writeFrameSyncConfig(1, 18, 21, 1));
    {
        FrameSyncInfo fs;
        mockNoHook = 0; mockFsBadReply = 0; mockFsResetCnt = 0;
        CHECK(readFrameSync(&fs) && fs.supported == 1 && fs.lastErrUs == -12 &&
              fs.p2pErrUs == 300 && fs.adjustCnt == 512 && fs.faultTotal == 258 &&
              fs.slotUs == 500 && fs.lastEdgeUs == 482 && fs.lastReadUs == 499 &&
              fs.pNom == 40 && fs.ftUs == 50 && fs.activeRate == 2 && fs.activeMode == 0x08 &&
              frameSyncIsD2Mode(fs.activeMode));
        CHECK(writeFrameSyncConfig(1, 18, 6, 0) && (mockFsLastReqFlags & (FS_FLAG_ENABLE | 0x08U)) == (FS_FLAG_ENABLE | 0x08U));
        CHECK(writeFrameSyncConfig(2, 22, 8, 1) && (mockFsLastReqFlags & (FS_FLAG_ENABLE | FS_FLAG_ALLOW_8K | 0x08U | 0x04U)) == (FS_FLAG_ENABLE | FS_FLAG_ALLOW_8K | 0x08U | 0x04U));
        CHECK(writeFrameSyncConfig(0, 18, 6, 0) && (mockFsLastReqFlags & (FS_FLAG_ENABLE | FS_FLAG_ALLOW_8K)) == 0);
        mockFsBadReply = 1;
        CHECK(!writeFrameSyncConfig(1, 18, 6, 0));
        mockFsBadReply = 0;
        CHECK(resetFrameSyncTelemetry() && mockFsResetCnt == 1);
    }
    {
        AuthFingerprintInfo af;
        pid = 0x00E5; mockNoHook = 0; mockAuthBadChk = 0;
        CHECK(readAuthFingerprint(&af) && af.verified == 1 && af.protoVer == 1 && af.modelId == 0x34 && strcmp(af.author, "qimosakuyu") == 0);
        mockAuthBadChk = 1; CHECK(!readAuthFingerprint(&af) && af.verified == 0); mockAuthBadChk = 0;
        pid = 0x00C1; CHECK(readAuthFingerprint(&af) && af.verified == 1);
        {
            static const unsigned short lockedPids[] = {0x007B, 0x0084, 0x0091, 0x00C5, 0x008A};
            int li;
            for (li = 0; li < 5; li++) {
                int wBefore;
                pid = lockedPids[li]; wBefore = writes;
                CHECK(!probeLodAsymSupported());
                CHECK(!writeSetting(1, 3) && !writeSetting(10, (10 << 8) | 5) && writes == wBefore);
            }
        }
    }
    pid = 0x005C;
    CHECK(!writeFrameSyncConfig(1, 18, 6, 0) && !resetFrameSyncTelemetry());
    pid = 0x00FF;
    CHECK(!writeFrameSyncConfig(1, 18, 10, 1) && !resetFrameSyncTelemetry());
    /* Unlocked RC5 profiles: 00EA/00EB (Basilisk V4 HS) & 00E7/00E8 (Naga V3 Pro, 33-button mapping); 00F1 stays poll-only */
    {
        const RazerDeviceInfo *dEA = findKnownRazerDevice(0x00EA);
        const RazerDeviceInfo *dEB = findKnownRazerDevice(0x00EB);
        const RazerDeviceInfo *dE7 = findKnownRazerDevice(0x00E7);
        const RazerDeviceInfo *dE8 = findKnownRazerDevice(0x00E8);
        const RazerDeviceInfo *dF1 = findKnownRazerDevice(0x00F1);
        B mapIds[MAX_MAP_BUTTONS], mapRows[MAX_MAP_BUTTONS][7];
        int mapCnt2 = 0;
        CHECK(dEA && !devHasCap(dEA, DEV_POLL_ONLY) && !devHasCap(dEA, DEV_SPI_ALLOW) && devHasCap(dEA, DEV_WIRELESS | DEV_RECEIVER | DEV_BATTERY));
        CHECK(dEB && !devHasCap(dEB, DEV_POLL_ONLY) && !devHasCap(dEB, DEV_SPI_ALLOW) && devHasCap(dEB, DEV_BATTERY) && !devHasCap(dEB, DEV_WIRELESS));
        CHECK(dE7 && !devHasCap(dE7, DEV_POLL_ONLY) && !devHasCap(dE7, DEV_SPI_ALLOW) && devHasCap(dE7, DEV_BATTERY) && !devHasCap(dE7, DEV_WIRELESS));
        CHECK(dE8 && !devHasCap(dE8, DEV_POLL_ONLY) && !devHasCap(dE8, DEV_SPI_ALLOW) && devHasCap(dE8, DEV_WIRELESS | DEV_RECEIVER | DEV_BATTERY));
        CHECK(dF1 && devHasCap(dF1, DEV_POLL_ONLY) && !devHasCap(dF1, DEV_SPI_ALLOW));

        pid = 0x00EA; mockDpiStages = 38; mockZeroStageReserved = 1; mockMapCount = 12; mockNoHook = 1;
        rates[0] = 1; charging = 0; seconds = 300; pct = 51;
        memset(stages, 0, sizeof stages);
        stages[0] = 1; stages[1] = 3; stages[2] = 5;
        for (int s = 0; s < 5; s++) {
            int dpi = 400 << s;
            stages[3 + 7 * s] = (B)(s + 1);
            stages[4 + 7 * s] = (B)(dpi >> 8); stages[5 + 7 * s] = (B)(dpi & 255);
            stages[6 + 7 * s] = (B)(dpi >> 8); stages[7 + 7 * s] = (B)(dpi & 255);
        }
        CHECK(readSetting(0, &v) && v == 1000 && writeSetting(0, 500) && readSetting(0, &v) && v == 500);
        CHECK(!writeSetting(0, 250) && !writeSetting(0, 2000) && !readWirelessRateStored(&v));
        CHECK(readStagesEx(prev, &hasStages) && hasStages && prev[2] == 5);
        memcpy(d, prev, 38); d[4] = (33000 >> 8); d[5] = (33000 & 255); d[6] = (32000 >> 8); d[7] = (32000 & 255);
        CHECK(writeStages(prev, d));
        memcpy(prev, d, 38); d[4] = (33001 >> 8); d[5] = (33001 & 255);
        CHECK(!writeStages(prev, d));
        CHECK(readSetting(8, &v) && v == 300 && writeSetting(8, 301) && readSetting(8, &v) && v == 301);
        CHECK(readSetting(9, &v) && v == 20 && writeSetting(9, 25) && readSetting(9, &v) && v == 25);
        CHECK(readCharging(&v) && v == 0);
        CHECK(readMappingEx(0, &mapCnt2, mapIds, mapRows) && mapCnt2 == 12 && mapIds[11] == 13);
        CHECK(!readSetting(2, &v) && !writeSetting(2, 1));

        pid = 0x00EB; mockPollingV2 = 1; mockDpiStages = 38; mockMapCount = 12; rates[0] = 8; charging = 1;
        CHECK(readSetting(0, &v) && v == 1000 && writeSetting(0, 250) && readSetting(0, &v) && v == 250 && !writeSetting(0, 2000));
        CHECK(readCharging(&v) && v == 1 && readMappingEx(0, &mapCnt2, mapIds, mapRows) && mapCnt2 == 12);
        CHECK(!readSetting(2, &v));

        for (int npid = 0x00E7; npid <= 0x00E8; npid++) {
            pid = npid; mockDpiStages = 1; mockZeroStageReserved = 1; mockMapCount = 33; mockNoHook = 1;
            rates[0] = 1; charging = (npid == 0x00E7);
            CHECK(readSetting(0, &v) && v == 1000 && writeSetting(0, 500) && readSetting(0, &v) && v == 500);
            CHECK(!writeSetting(0, 250) && !writeSetting(0, 2000) && !readWirelessRateStored(&v));
            CHECK(readStagesEx(prev, &hasStages) && hasStages);
            memcpy(d, prev, 38); d[4] = (50000 >> 8); d[5] = (50000 & 255); d[6] = (50000 >> 8); d[7] = (50000 & 255);
            CHECK(writeStages(prev, d));
            memcpy(prev, d, 38); d[4] = (50001 >> 8); d[5] = (50001 & 255);
            CHECK(!writeStages(prev, d));
            CHECK(readCharging(&v) && v == (npid == 0x00E7));
            shared = 0; mappedId = -1; mappedLayer = -1;
            CHECK(readMappingEx(0, &mapCnt2, mapIds, mapRows) && mapCnt2 == 33 && mapIds[32] == 34);
            CHECK(copyAssignment(0, mapIds[32], mapIds[0], mapRows[32], mapRows[0]));
            mockMapCount = MAX_MAP_BUTTONS + 1;
            CHECK(!readMappingEx(0, &mapCnt2, mapIds, mapRows));
            mockMapCount = 33;
            CHECK(!readSetting(2, &v) && !writeSetting(2, 1));
        }
    }
        {
        unsigned char sPrev[38], sGoal[38]; pid = 0x00E6; mockDpiStages = 1;
        memset(stages, 0, sizeof stages); stages[0]=1; stages[1]=1; stages[2]=2;
        stages[3]=1; stages[4]=3; stages[5]=0x20; stages[6]=3; stages[7]=0x20; stages[8]=1; stages[9]=0x90;
        stages[10]=2; stages[11]=6; stages[12]=0x40; stages[13]=6; stages[14]=0x40; stages[15]=3; stages[16]=0x20;
        CHECK(readStages(sPrev)); memcpy(sGoal, sPrev, 38);
        sGoal[4]=(unsigned char)(813 >> 8); sGoal[5]=(unsigned char)(813 & 255); sGoal[6]=(unsigned char)(817 >> 8); sGoal[7]=(unsigned char)(817 & 255);
        sGoal[11]=(unsigned char)(1601 >> 8); sGoal[12]=(unsigned char)(1601 & 255); sGoal[13]=(unsigned char)(1599 >> 8); sGoal[14]=(unsigned char)(1599 & 255);
        CHECK(writeStages(sPrev, sGoal)); CHECK(readStages(sPrev));
        CHECK(((sPrev[4]<<8)|sPrev[5])==813 && ((sPrev[6]<<8)|sPrev[7])==817);
        CHECK(((sPrev[11]<<8)|sPrev[12])==1601 && ((sPrev[13]<<8)|sPrev[14])==1599);
    }
    /* Wave-12: PMW3389 (0x0078) + FocusX26K (0x00C4) + PAW3399 (0x0084) + Gen3 out[6]>4 reject */
    {
        int tv = 0;
        pid = 0x0078; mockNoHook = 0;
        reg[0][0x10] = 0x20; reg[0][0x11] = 0x00; reg[0][0x42] = 0x00; reg[0][0x63] = 0x02;
        CHECK(readSetting(13, &tv) && tv == 0 && writeSetting(13, 1) && readSetting(13, &tv) && tv == 1 && (reg[0][0x10] & 0x20) == 0);
        CHECK(readSetting(12, &tv) && tv == 0 && writeSetting(12, 1) && readSetting(12, &tv) && tv == 1 && (reg[0][0x42] & 0x80) == 0x80);
        CHECK(readSetting(7, &tv) && tv == 0 && writeSetting(7, -15) && readSetting(7, &tv) && tv == -15 && !writeSetting(7, 31));
        CHECK(readSetting(1, &tv) && tv == 0 && writeSetting(1, 2) && readSetting(1, &tv) && tv == 2 && !writeSetting(1, 1));
        CHECK(!readSetting(2, &tv) && !readSetting(3, &tv));
        pid = 0x00C4; reg[0][0x40] = 0x00; reg[7][0x42] = 0x29; reg[6][0x62] = 0x20;
        CHECK(readSetting(2, &tv) && tv == 0 && writeSetting(2, 1) && readSetting(2, &tv) && tv == 1 && !readSetting(3, &tv));
        pid = 0x0084; reg[0][0x40] = 0x00; reg[7][0x42] = 0x2F; reg[13][0x48] = 0xDC;
        CHECK(readSetting(2, &tv) && tv == 0 && readSetting(3, &tv) && tv == 0 && writeSetting(3, 1) && readSetting(3, &tv) && tv == 1);
        pid = 0x00E5; mockV4pPersistActive = 1; mockV4pFps = 5;
        CHECK(!readSetting(2, &tv));
        mockV4pFps = 0;
    }
    /* L3 unknown-PID safety cap regression */
    CHECK(lookupRazerDevice(0xFFFF)->maxDpi == 16000);
    printf("PASS %d offline checks; transport is a mock, no HID.\n", sent);
        /* R3_V4P_V11302: 5-tier matrix, ClassifyLiveRegs, PlanFirmwareMigration, CheckLockHealthy */
    {
        unsigned char ovr = 9, oc16 = 9, fsOff = 9;
        V4pLiveClass lc;
        CHECK(v4pResolveSensorWriteParams(8000, 16000, 0, &ovr, &oc16, &fsOff) && ovr == 0 && oc16 == 1 && fsOff == 0);
        CHECK(v4pResolveSensorWriteParams(8000, 16000, 1, &ovr, &oc16, &fsOff) && ovr == 0 && oc16 == 1 && fsOff == 1);
        CHECK(v4pResolveSensorWriteParams(4000, 16000, 0, &ovr, &oc16, &fsOff) && ovr == 4 && oc16 == 1 && fsOff == 0);
        CHECK(v4pResolveSensorWriteParams(2000, 16000, 0, &ovr, &oc16, &fsOff) && ovr == 4 && oc16 == 1 && fsOff == 0);
        CHECK(v4pResolveSensorWriteParams(1000, 16000, 0, &ovr, &oc16, &fsOff) && ovr == 4 && oc16 == 1 && fsOff == 0);
        /* R5 regression: native follow-polling MUST return ovr=0, oc16=0 */
        CHECK(v4pResolveSensorWriteParams(8000, 8000, 0, &ovr, &oc16, &fsOff) && ovr == 0 && oc16 == 0 && fsOff == 0);
        CHECK(v4pResolveSensorWriteParams(4000, 4000, 0, &ovr, &oc16, &fsOff) && ovr == 0 && oc16 == 0 && fsOff == 0);
        CHECK(v4pResolveSensorWriteParams(2000, 2000, 0, &ovr, &oc16, &fsOff) && ovr == 0 && oc16 == 0 && fsOff == 0);
        CHECK(v4pResolveSensorWriteParams(1000, 1000, 0, &ovr, &oc16, &fsOff) && ovr == 0 && oc16 == 0 && fsOff == 0);
        /* Wireless step-up overrides: 4K->8K (ovr=3), 2K->4K (ovr=2), 1K->4K (ovr=2), 1K->8K (ovr=3) */
        CHECK(v4pResolveSensorWriteParams(4000, 8000, 0, &ovr, &oc16, &fsOff) && ovr == 3 && oc16 == 0);
        CHECK(v4pResolveSensorWriteParams(2000, 4000, 0, &ovr, &oc16, &fsOff) && ovr == 2 && oc16 == 0);
        CHECK(v4pResolveSensorWriteParams(1000, 4000, 0, &ovr, &oc16, &fsOff) && ovr == 2 && oc16 == 0);
        CHECK(v4pResolveSensorWriteParams(1000, 8000, 0, &ovr, &oc16, &fsOff) && ovr == 3 && oc16 == 0);
        /* Wired Mode A matrix: rejects <8K, 8K native->ovr=0, 1K/4K+16K->ovr=4 oc16=1, 8K+16K->ovr=0 oc16=1 */
        CHECK(!v4pIsSensorRefreshAllowedEx(1000, 4000, 0, 1));
        CHECK(!v4pIsSensorRefreshAllowedEx(4000, 4000, 0, 1));
        CHECK(v4pResolveSensorWriteParamsEx(1000, 8000, 0, 1, &ovr, &oc16, &fsOff) && ovr == 0 && oc16 == 0);
        CHECK(v4pResolveSensorWriteParamsEx(4000, 8000, 0, 1, &ovr, &oc16, &fsOff) && ovr == 0 && oc16 == 0);
        CHECK(v4pResolveSensorWriteParamsEx(8000, 8000, 0, 1, &ovr, &oc16, &fsOff) && ovr == 0 && oc16 == 0);
        CHECK(v4pResolveSensorWriteParamsEx(1000, 16000, 0, 1, &ovr, &oc16, &fsOff) && ovr == 4 && oc16 == 1);
        CHECK(v4pResolveSensorWriteParamsEx(8000, 16000, 0, 1, &ovr, &oc16, &fsOff) && ovr == 0 && oc16 == 1);
        CHECK(!v4pIsSensorRefreshAllowed(1000, 2000, 0));
        CHECK(!v4pIsSensorRefreshAllowed(4000, 2000, 0));
        CHECK(v4pIsSensorRefreshAllowed(2000, 2000, 0));
        CHECK(v4pClassifyLiveRegs(0x41, 0x10, 0x80, 0x00, 0x00, 8000, &lc) && lc.locked && lc.fsEnabled && lc.allow8k && lc.healthy);
        CHECK(v4pClassifyLiveRegs(0x41, 0x10, 0x00, 0x00, 0x00, 8000, &lc) && lc.locked && !lc.healthy);
        CHECK(v4pClassifyLiveRegs(0x41, 0x08, 0x00, 0x00, 0x00, 4000, &lc) && lc.locked && lc.healthy);
        CHECK(v4pPlanFirmwareMigration(1, 9, 0, 1, 13, 0) == 1);
        CHECK(v4pPlanFirmwareMigration(1, 13, 0, 1, 13, 2) == 0);
    }
    return 0;
}
