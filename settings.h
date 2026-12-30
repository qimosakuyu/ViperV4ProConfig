/* ViperV4ProConfig — Standalone RazerConfig-based Win32 driver for Razer Viper V4 Pro (0x00E5 / 0x00E6).
 * Focus Pro 50K Gen-3 register map, 0B:86 Flash persistence & Frame Sync protocol originally authored by:
 *   Qiye-Theideamaker & loannes (https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig)
 * Licensed under the Non-Commercial, No-Repost, Attribution-Required License (see LICENSE). */
#ifndef RAZER_CONFIG_SETTINGS_H
#define RAZER_CONFIG_SETTINGS_H

/* 07:03 and 07:83 exchange a big-endian unsigned 16-bit seconds field. */
#define SLEEP_MAX_SECONDS 65535
#define BATTERY_LOW_MIN 5
#define BATTERY_LOW_MAX 100
#define FPS_PRESET_COUNT 8
#define V4P_FPS_PRESET_COUNT 5
#define V4P_LANDING_PRESET_COUNT 3
#define V4P_DEADZONE_PRESET_COUNT 3
#define MAX_MAP_BUTTONS 40

/* All functions return 1 on confirmed success, 0 on failure.
   A readable combination outside the preset list is reported as value -1.
   Stage table: profile, active stage, count, then five 7-byte stage records.
   Initialize desired from a fresh previous table; X/Y are big-endian. */
int readStages(unsigned char table[38]);
int readStagesEx(unsigned char table[38], int *hasStages);
int factoryStageCpi(int index);
int writeStages(unsigned char previous[38], unsigned char desired[38]);
int readActiveStage(int *stage);
int writeActiveStage(int stage);
int readWirelessRateStored(int *rate);
typedef struct {
    int pid, rate, len, stored, rx, pairedPid;
} PollingState;
int readPollingState(PollingState *state);
int writePollingChecked(int value, const PollingState *baseline);
int probePollingCapabilities(int *hasV2, int *hasV2Stored);
int probeLodAsymSupported(void);
int readCharging(int *charging);
int readReceiverConn(int *bitmap);
int readReceiverSlots(int *bitmap);
int readReceiverSlotVersions(unsigned char ver[8]);
int copyAssignment(int layer, int target, int source, const unsigned char *expected, const unsigned char *donor);
int readMapping(int layer, unsigned char ids[8], unsigned char records[8][7]);
int readMappingEx(int layer, int *count, unsigned char ids[MAX_MAP_BUTTONS], unsigned char records[MAX_MAP_BUTTONS][7]);
#define CURVE_POINTS 250
#define CURVE_MAX_THRESHOLD 250
int readSetting(int key, int *value);
int writeSetting(int key, int value);
int lastPresetRollbackFailed(void);
void clearPresetRollbackFailed(void);
int lastLodRollbackFailed(void);
void clearLodRollbackFailed(void);
int readCurveThreshold(int mode, int *value);
int writeCurveThreshold(int mode, int value);
int readCustomCurve(float pts[CURVE_POINTS]);
int writeCustomCurve(const float pts[CURVE_POINTS]);
int lastCurveRestoreFailed(void);
void clearCurveRestoreFailed(void);

#define FS_FLAG_ENABLE      (1U << 0)
#define FS_FLAG_LOCKED      (1U << 1)
#define FS_FLAG_HW_ARMED    (1U << 2)
#define FS_FLAG_FAULT_LATCH (1U << 3)
#define FS_FLAG_IDLE_HOLD   (1U << 4)
#define FS_FLAG_MANUAL_P    (1U << 5)
#define FS_FLAG_ALLOW_8K    (1U << 6)
#define FS_FLAG_RESTORE_PENDING (1U << 7)

typedef struct {
    int supported;
    int uncertain; /* local only: a command outcome is unknown until a fresh 0x11 */
    unsigned char flags;
    unsigned char targetMargin;
    unsigned char lockStreak;
    unsigned char curP;
    unsigned char wantP;
    unsigned char pNom;
    unsigned char ftUs;
    unsigned char activeRate;
    unsigned char pSpan;
    unsigned char activeMode;
    int lastErrUs;
    unsigned int p2pErrUs;
    unsigned int adjustCnt;
    unsigned int faultTotal;
    unsigned int slotUs;
    unsigned int lastEdgeUs;
    unsigned int lastReadUs;
    int v4PersistRead, v4QualityRead, v4DividersRead; /* local validity, not wire data */
} FrameSyncInfo;

static inline int frameSyncLocksFps(const FrameSyncInfo *fs) {
    /* A capability failure cannot revoke an observed register owner. */
    return fs && (fs->uncertain ||
        (fs->flags & (FS_FLAG_ENABLE | FS_FLAG_RESTORE_PENDING | FS_FLAG_FAULT_LATCH)));
}

int frameSyncIsD2Mode(unsigned char modeId);
int readFrameSync(FrameSyncInfo *info);
int writeFrameSyncConfig(int mode, int targetMargin, int pSpan, int resetFault);
int resetFrameSyncTelemetry(void);


typedef struct {
    int verified;
    unsigned char protoVer;
    unsigned char modelId;
    char author[16];
} AuthFingerprintInfo;

int readAuthFingerprint(AuthFingerprintInfo *info);

typedef struct {
    int locked;
    int fsEnabled;
    int allow8k;
    int healthy;
    unsigned char modeId;
} V4pLiveClass;

int v4pIsSensorRefreshAllowedEx(int pollingHz, int sensorHz, int asyncMode, int isWired);
int v4pIsSensorRefreshAllowed(int pollingHz, int sensorHz, int asyncMode);
int v4pResolveSensorWriteParamsEx(int pollingHz, int sensorHz, int asyncMode, int isWired,
                                  unsigned char *fpsOverrideOut, unsigned char *oc16kOut, unsigned char *fsOffOut);
int v4pResolveSensorWriteParams(int pollingHz, int sensorHz, int asyncMode,
                                unsigned char *fpsOverrideOut, unsigned char *oc16kOut, unsigned char *fsOffOut);
int v4pClassifyLiveRegs(unsigned char b40, unsigned char b41, unsigned char b46,
                        unsigned char r056, unsigned char r544, int livePollingHz, V4pLiveClass *out);
int v4pPlanFirmwareMigration(int fromMajor, int fromMinor, int fromPatch,
                             int toMajor, int toMinor, int toPatch);
int v4pCheckLockHealthy(int livePollingHz);

#endif
