/* ViperV4ProConfig — Standalone RazerConfig-based Win32 driver for Razer Viper V4 Pro (0x00E5 / 0x00E6).
 * Focus Pro 50K Gen-3 register map, 0B:86 Flash persistence & Frame Sync protocol originally authored by:
 *   Qiye-Theideamaker & loannes (https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig)
 * Licensed under the Non-Commercial, No-Repost, Attribution-Required License (see LICENSE). */
/* Win32 HID feature transport for Razer gaming mice (VID 0x1532). */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include <wchar.h>
#include <stdio.h>
#include "devices.h"

enum {
    REPORT_BYTES = 91,
    ARG_BYTES = 80,
    MOUSE_TX = 0x1f,
    ALT_MOUSE_TX = 0x3f,
    RECEIVER_TX = 0xff,
    DEVICE_LIMIT = 32,
    ST_IO_ERROR = -1,
    ST_SHORT_REPLY = -2,
    ST_ACCESS_DENIED = -3,
    ST_DISCONNECTED = -4
};

typedef struct {
    DWORD cbSize;
    GUID InterfaceClassGuid;
    DWORD Flags;
    ULONG_PTR Reserved;
} ViperInterface;

typedef struct {
    DWORD cbSize;
    GUID ClassGuid;
    DWORD DevInst;
    ULONG_PTR Reserved;
} ViperDevInfo;

typedef struct {
    GUID fmtid;
    DWORD pid;
} ViperDevPropKey;

typedef struct {
    ULONG size;
    USHORT vendor, product, version;
} ViperAttributes;

typedef struct {
    USHORT usage, page, inputLen, outputLen, featureLen;
    USHORT reserved[17];
    USHORT links, inBtns, inVals, inData, outBtns, outVals, outData;
    USHORT featBtns, featVals, featData;
} ViperCaps;

typedef void (WINAPI *HidGuidFn)(GUID *);
typedef BOOLEAN (WINAPI *HidAttrFn)(HANDLE, ViperAttributes *);
typedef BOOLEAN (WINAPI *HidPreparsedFn)(HANDLE, void **);
typedef BOOLEAN (WINAPI *HidFreeFn)(void *);
typedef LONG (WINAPI *HidCapsFn)(void *, ViperCaps *);
typedef BOOLEAN (WINAPI *HidReportFn)(HANDLE, void *, ULONG);
typedef HANDLE (WINAPI *SetupListFn)(const GUID *, LPCWSTR, HWND, DWORD);
typedef BOOL (WINAPI *SetupEnumFn)(HANDLE, void *, const GUID *, DWORD, ViperInterface *);
typedef BOOL (WINAPI *SetupDetailFn)(HANDLE, ViperInterface *, void *, DWORD, DWORD *, ViperDevInfo *);
typedef BOOL (WINAPI *SetupDestroyFn)(HANDLE);
typedef HANDLE (WINAPI *SetupCreateFn)(const GUID *, HWND);
typedef BOOL (WINAPI *SetupOpenIfaceFn)(HANDLE, LPCWSTR, DWORD, ViperInterface *);
typedef BOOL (WINAPI *SetupGetPropFn)(HANDLE, const ViperDevInfo *, const ViperDevPropKey *, DWORD *, BYTE *, DWORD, DWORD *, DWORD);
typedef DWORD (WINAPI *CmGetParentFn)(DWORD *, DWORD, ULONG);
typedef DWORD (WINAPI *CmGetDevIdFn)(DWORD, LPWSTR, ULONG, ULONG);
typedef DWORD (WINAPI *CmGetIfaceListSizeFn)(ULONG *, const GUID *, LPCWSTR, ULONG);
typedef DWORD (WINAPI *CmGetIfaceListFn)(const GUID *, LPCWSTR, LPWSTR, ULONG, ULONG);
typedef DWORD (WINAPI *CmGetDevNodeRegPropFn)(DWORD, ULONG, ULONG *, void *, ULONG *, ULONG);

static struct {
    HMODULE hid, setup, cfgmgr;
    HidGuidFn guid;
    HidAttrFn attributes;
    HidPreparsedFn preparsed;
    HidFreeFn freePreparsed;
    HidCapsFn caps;
    HidReportFn set, get;
    SetupListFn list;
    SetupEnumFn enumerate;
    SetupDetailFn detail;
    SetupDestroyFn destroy;
    SetupCreateFn createList;
    SetupOpenIfaceFn openIface;
    SetupGetPropFn getProp;
    CmGetParentFn cmParent;
    CmGetDevIdFn cmDevId;
    CmGetIfaceListSizeFn cmIfaceSize;
    CmGetIfaceListFn cmIfaceList;
    CmGetDevNodeRegPropFn cmRegProp;
    int ready;
} api;

static CRITICAL_SECTION guard;
static volatile LONG guardState;
static HANDLE active = INVALID_HANDLE_VALUE;
static int activePid, activeTx = MOUSE_TX, activeMouseOnlineFlag, lastStatus = ST_IO_ERROR, deviceCount, activeUsbSpeed = -1;
static const RazerDeviceInfo *activeDev;
static const RazerDeviceInfo *probeDev;
static int proxySpiVerifiedPid = 0;
static HANDLE proxySpiVerifiedHandle = INVALID_HANDLE_VALUE;
static int proxySpiVerifiedTx = 0;
static int proxyProbeInFlight = 0;

/* Opt-in, process-lifetime diagnostic. No serials, paths, cursor/button data
   or other configuration requests. No extra device commands. */
static HANDLE rateTrace = INVALID_HANDLE_VALUE;
int startRateTrace(void) {
    wchar_t file[80];
    if (rateTrace != INVALID_HANDLE_VALUE) return 1;
    swprintf(file, 80, L"poll-%lu-%lu.txt", (unsigned long)GetCurrentProcessId(), (unsigned long)GetTickCount());
    rateTrace = CreateFileW(file, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    return rateTrace != INVALID_HANDLE_VALUE;
}
static void rateLine(const char *line) {
    DWORD bytes;
    if (rateTrace != INVALID_HANDLE_VALUE)
        (void)WriteFile(rateTrace, line, (DWORD)strlen(line), &bytes, NULL);
}
void traceRateSample(int pid, int configured, int hz, int intervals) {
    char line[128];
    if (rateTrace == INVALID_HANDLE_VALUE) return;
    snprintf(line, sizeof(line), "%lu PID=%04X config_Hz=%d host_Hz=%d intervals=%d\r\n",
             (unsigned long)GetTickCount(), pid, configured, hz, intervals);
    rateLine(line);
}
static void traceRateCommand(int tx, int cls, int cmd, const BYTE *args, int len,
                             const BYTE *out, int ok, int status) {
    char line[144];
    if (rateTrace == INVALID_HANDLE_VALUE || cls || len < 1 || len > 2 ||
        (cmd!=0xc0 && cmd!=0x40 && cmd!=0x85 && cmd!=5 && cmd!=0x8e && cmd!=0x0e)) return;
    snprintf(line, sizeof(line), "%lu PID=%04X tx=%02X cmd=%02X len=%d args=%02X:%02X status=%d ok=%d reply=%02X:%02X\r\n",
             (unsigned long)GetTickCount(), activePid, tx, cmd, len, args && len>0 ? args[0]:0,
             args && len==2 ? args[1]:0, status, ok, ok && out ? out[0]:0, ok && out && (cmd==0xc0 || cmd==0x8e) ? out[1]:0);
    rateLine(line);
}
static int discoveredPids[DEVICE_LIMIT];
static int discoveredProbed[DEVICE_LIMIT];
static wchar_t discoveredIdentities[DEVICE_LIMIT][128];
wchar_t deviceNames[DEVICE_LIMIT][128];
wchar_t devicePaths[DEVICE_LIMIT][512];

static void enterTransport(void) {
    LONG prev;
    while ((prev = InterlockedCompareExchange(&guardState, 1, 0)) == 1) Sleep(0);
    if (prev == 0) {
        InitializeCriticalSection(&guard);
        InterlockedExchange(&guardState, 2);
    }
    EnterCriticalSection(&guard);
}

#ifndef LOAD_LIBRARY_SEARCH_SYSTEM32
#define LOAD_LIBRARY_SEARCH_SYSTEM32 0x00000800
#endif

static int loadApi(void) {
    if (api.ready) return 1;
    api.hid = LoadLibraryExW(L"hid.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    api.setup = LoadLibraryExW(L"setupapi.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!api.hid || !api.setup) goto fail;
    api.guid = (HidGuidFn)(void *)GetProcAddress(api.hid, "HidD_GetHidGuid");
    api.attributes = (HidAttrFn)(void *)GetProcAddress(api.hid, "HidD_GetAttributes");
    api.preparsed = (HidPreparsedFn)(void *)GetProcAddress(api.hid, "HidD_GetPreparsedData");
    api.freePreparsed = (HidFreeFn)(void *)GetProcAddress(api.hid, "HidD_FreePreparsedData");
    api.caps = (HidCapsFn)(void *)GetProcAddress(api.hid, "HidP_GetCaps");
    api.set = (HidReportFn)(void *)GetProcAddress(api.hid, "HidD_SetFeature");
    api.get = (HidReportFn)(void *)GetProcAddress(api.hid, "HidD_GetFeature");
    api.list = (SetupListFn)(void *)GetProcAddress(api.setup, "SetupDiGetClassDevsW");
    api.enumerate = (SetupEnumFn)(void *)GetProcAddress(api.setup, "SetupDiEnumDeviceInterfaces");
    api.detail = (SetupDetailFn)(void *)GetProcAddress(api.setup, "SetupDiGetDeviceInterfaceDetailW");
    api.destroy = (SetupDestroyFn)(void *)GetProcAddress(api.setup, "SetupDiDestroyDeviceInfoList");
    api.createList = (SetupCreateFn)(void *)GetProcAddress(api.setup, "SetupDiCreateDeviceInfoList");
    api.openIface = (SetupOpenIfaceFn)(void *)GetProcAddress(api.setup, "SetupDiOpenDeviceInterfaceW");
    api.getProp = (SetupGetPropFn)(void *)GetProcAddress(api.setup, "SetupDiGetDevicePropertyW");
    api.cfgmgr = LoadLibraryExW(L"cfgmgr32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (api.cfgmgr) {
        api.cmParent = (CmGetParentFn)(void *)GetProcAddress(api.cfgmgr, "CM_Get_Parent");
        api.cmDevId = (CmGetDevIdFn)(void *)GetProcAddress(api.cfgmgr, "CM_Get_Device_IDW");
        api.cmIfaceSize = (CmGetIfaceListSizeFn)(void *)GetProcAddress(api.cfgmgr, "CM_Get_Device_Interface_List_SizeW");
        api.cmIfaceList = (CmGetIfaceListFn)(void *)GetProcAddress(api.cfgmgr, "CM_Get_Device_Interface_ListW");
        api.cmRegProp = (CmGetDevNodeRegPropFn)(void *)GetProcAddress(api.cfgmgr, "CM_Get_DevNode_Registry_PropertyW");
    }
    api.ready = api.guid && api.attributes && api.preparsed && api.freePreparsed &&
                api.caps && api.set && api.get && api.list && api.enumerate &&
                api.detail && api.destroy;
    if (api.ready) return 1;
fail:
    if (api.hid) { FreeLibrary(api.hid); api.hid = NULL; }
    if (api.setup) { FreeLibrary(api.setup); api.setup = NULL; }
    return 0;
}

/* Zero desired access allows HidD_SetFeature / HidD_GetFeature without
   requiring exclusive read/write permissions on HID collections. */
/* Query Windows negotiated USB link speed via parent USB hub IOCTL_USB_GET_NODE_CONNECTION_INFORMATION_EX.
   Returns 0=Low, 1=Full, 2=High, 3=Super, or -1=Unknown. No admin privileges required. */
static int queryUsbSpeedForPath(const wchar_t *path) {
    static const GUID hubGuid = {0xf18a0e88U, 0xc30cU, 0x11d0U, {0x88, 0x15, 0x00, 0xa0, 0xc9, 0x06, 0xbe, 0xd8}};
    HANDLE set;
    ViperInterface iface;
    ViperDevInfo node;
    DWORD needed = 0, devInst = 0;
    int step;
    if (!path || !path[0] || !api.createList || !api.openIface || !api.detail || !api.destroy ||
        !api.cmParent || !api.cmDevId || !api.cmIfaceSize || !api.cmIfaceList || !api.cmRegProp)
        return -1;
    set = api.createList(NULL, NULL);
    if (set == INVALID_HANDLE_VALUE) return -1;
    memset(&iface, 0, sizeof(iface));
    memset(&node, 0, sizeof(node));
    iface.cbSize = sizeof(iface);
    node.cbSize = sizeof(node);
    if (!api.openIface(set, path, 0, &iface)) {
        api.destroy(set);
        return -1;
    }
    (void)api.detail(set, &iface, NULL, 0, &needed, &node);
    devInst = node.DevInst;
    api.destroy(set);
    if (!devInst) return -1;
    for (step = 0; step < 8; ++step) {
        DWORD parent = 0;
        wchar_t hubId[260];
        ULONG hubLen = 0;
        if (api.cmParent(&parent, devInst, 0) != 0 || !parent) break;
        if (api.cmDevId(parent, hubId, 260, 0) == 0 &&
            api.cmIfaceSize(&hubLen, &hubGuid, hubId, 0) == 0 &&
            hubLen > 2 && hubLen <= 512) {
            wchar_t hubPath[512];
            if (api.cmIfaceList(&hubGuid, hubId, hubPath, hubLen, 0) == 0 && hubPath[0]) {
                DWORD portNum = 0;
                ULONG regType = 0, portLen = sizeof(portNum);
                if (api.cmRegProp(devInst, 0x1DU, &regType, &portNum, &portLen, 0) == 0 && portNum > 0) {
                    HANDLE hHub = CreateFileW(hubPath, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                              NULL, OPEN_EXISTING, 0, NULL);
                    if (hHub == INVALID_HANDLE_VALUE)
                        hHub = CreateFileW(hubPath, 0, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                           NULL, OPEN_EXISTING, 0, NULL);
                    if (hHub != INVALID_HANDLE_VALUE) {
                        BYTE ioBuf[512];
                        DWORD retBytes = 0;
                        BOOL ok;
                        memset(ioBuf, 0, sizeof(ioBuf));
                        ioBuf[0] = (BYTE)(portNum & 0xFFU);
                        ioBuf[1] = (BYTE)((portNum >> 8) & 0xFFU);
                        ioBuf[2] = (BYTE)((portNum >> 16) & 0xFFU);
                        ioBuf[3] = (BYTE)((portNum >> 24) & 0xFFU);
                        ok = DeviceIoControl(hHub, 0x00220448U, ioBuf, (DWORD)sizeof(ioBuf),
                                             ioBuf, (DWORD)sizeof(ioBuf), &retBytes, NULL);
                        CloseHandle(hHub);
                        if (ok && retBytes >= 35) {
                            DWORD connStatus = (DWORD)ioBuf[31] | ((DWORD)ioBuf[32] << 8) |
                                               ((DWORD)ioBuf[33] << 16) | ((DWORD)ioBuf[34] << 24);
                            if (connStatus == 1U && ioBuf[23] <= 3U)
                                return (int)ioBuf[23];
                        }
                    }
                    return -1;
                }
            }
        }
        devInst = parent;
    }
    return -1;
}

static HANDLE openFeature(const wchar_t *path) {
    return CreateFileW(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                       OPEN_EXISTING, 0, NULL);
}

static int compatible(HANDLE h) {
    ViperAttributes attr = { sizeof(attr), 0, 0, 0 };
    void *pp = NULL;
    ViperCaps caps;
    int pid = 0;
    if (!api.attributes(h, &attr) || attr.vendor != 0x1532 || attr.product == 0) return 0;
    if (!api.preparsed(h, &pp)) return 0;
    if (api.caps(pp, &caps) == 0x00110000 && caps.featureLen == REPORT_BYTES) {
        if (findKnownRazerDevice(attr.product)) {
            pid = attr.product;
        } else {
            int nonMouse = (caps.page == 0x01 && caps.usage == 0x06) ||
                           (caps.page == 0x0C) ||
                           (caps.page == 0x01 && caps.usage == 0x80);
            if (!nonMouse) pid = attr.product;
        }
    }
    api.freePreparsed(pp);
    return pid;
}

static int interfaceIdentity(const wchar_t *path, wchar_t outId[128]) {
    static const ViperDevPropKey propContainer = {
        {0x8c7ed206, 0x3f8a, 0x4827, {0xb3, 0xab, 0xae, 0x9e, 0x1f, 0xae, 0xfc, 0x6c}}, 2
    };
    static const ViperDevPropKey propParent = {
        {0x4340a6c5, 0x93fa, 0x4706, {0x97, 0x2c, 0x7b, 0x64, 0x80, 0x08, 0xa5, 0xa7}}, 8
    };
    HANDLE set;
    ViperInterface iface = {0};
    ViperDevInfo node = {0};
    DWORD size = 0, type = 0;
    int ok = 0;
    outId[0] = 0;
    if (!api.createList || !api.openIface || !api.getProp) return 0;
    set = api.createList(NULL, NULL);
    if (set == INVALID_HANDLE_VALUE) return 0;
    iface.cbSize = sizeof(iface);
    node.cbSize = sizeof(node);
    if (api.openIface(set, path, 0, &iface)) {
        GUID cid = {0}, zero = {0};
        wchar_t parent[124] = {0};
        api.detail(set, &iface, NULL, 0, &size, &node);
        if (api.getProp(set, &node, &propContainer, &type, (BYTE *)&cid, sizeof(cid), &size, 0) &&
            type == 13 && size == sizeof(cid) && memcmp(&cid, &zero, sizeof(zero)) != 0) {
            _snwprintf(outId, 127, L"C:%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X",
                       (unsigned long)cid.Data1, cid.Data2, cid.Data3,
                       cid.Data4[0], cid.Data4[1], cid.Data4[2], cid.Data4[3],
                       cid.Data4[4], cid.Data4[5], cid.Data4[6], cid.Data4[7]);
            outId[127] = 0;
            ok = 1;
        } else if (api.getProp(set, &node, &propParent, &type, (BYTE *)parent, sizeof(parent) - sizeof(wchar_t), &size, 0) &&
                   type == 18 && parent[0]) {
            parent[123] = 0;
            _snwprintf(outId, 127, L"P:%ls", parent);
            outId[127] = 0;
            ok = 1;
        }
    }
    api.destroy(set);
    return ok;
}

static BYTE packetXor(const BYTE *p) {
    int j;
    BYTE v = 0;
    for (j = 3; j <= 88; ++j) v ^= p[j];
    return v;
}

static int minReplyLen(int cls, int cmd, int reqLen) {
    if (cls == 0 && cmd == 0x8e && activePid == 0x00EA) return 2;
    if (cls == 0 && cmd == 0xbf && activePid == 0x00F1) return 7;
    if (cls == 0x00 && cmd == 0x81) return 2;
    if (cls == 0x00 && cmd == 0xc0) return reqLen == 1 ? 1 : 2;
    if (cls == 0x00 && cmd == 0x87) return 4;
    if (cls == 0x00 && cmd == 0x93) return 8;
    if (cls == 0x00 && (cmd == 0x85 || cmd == 0xb8 || cmd == 0xba)) return 1;
    if (cls == 0x00 && (cmd == 0x05 || cmd == 0x40)) return 0;
    if (cls == 0x0b && cmd == 0x86) return reqLen == 25 ? 25 : (reqLen == 17 ? 17 : (reqLen == 7 ? 7 : ((reqLen == 6 || reqLen == 5 || reqLen == 8) ? 5 : 4)));
    if (cls == 0x0b && cmd == 0x8b) return 4;
    if (cls == 0x0b && cmd == 0x85) return 5;
    if (cls == 0x04 && cmd == 0x85) return 5;
    if (cls == 0x04 && cmd == 0x86) return 10;
    if (cls == 0x02 && cmd == 0x84) return 2;
    if (cls == 0x02 && cmd == 0x8c) return 10;
    if (cls == 0x0b && cmd == 0x92) return 3;
    if (cls == 0x0b && cmd == 0x93) return reqLen >= 5 ? reqLen : 5;
    if (cls == 0x07 && (cmd == 0x80 || cmd == 0x83 || cmd == 0x84)) return 2;
    if (cls == 0x07 && cmd == 0x95) return 3;
    if (cls == 0x0b && (cmd == 0x90 || cmd == 0x91)) return 2;
    if (cls == 0x0b && cmd == 0x94) return 3;
    return reqLen > 0 ? 1 : 0;
}

static int matches(const BYTE *r, const BYTE *t) {
    return r[0] == 0 && r[2] == t[2] && r[7] == t[7] &&
           r[8] == t[8] && r[89] == packetXor(r);
}

/* Restricted models get only the polling payloads for their connection.
   Validate the transport packet independently of the UI / settings checks. */
static int rateOnlyPacket(int pid, int cmd, int len, const BYTE *args) {
    int code;
    if (cmd != 0x40 || len != 2 || !args) return 0;
    code = args[1];
    if (!code || code > 64 || (code & (code-1))) return 0;
    if (args[0] != 0 && !(pid == 0x00E3 && args[0] == 1)) return 0;
    switch (pid) {
    case 0x00E2: case 0x00E3: case 0x00F1: return 1;
    default: return 0;
    }
}

static BOOL WINAPI defaultCloseTransportHandle(HANDLE h) { return CloseHandle(h); }
static BOOL (WINAPI *closeTransportHandle)(HANDLE) = defaultCloseTransportHandle;

static int classifyIoError(HANDLE h) {
    DWORD err = GetLastError();
    if (err == ERROR_ACCESS_DENIED) return ST_ACCESS_DENIED;
    if (err == ERROR_DEVICE_NOT_CONNECTED || err == ERROR_GEN_FAILURE || err == ERROR_INVALID_HANDLE) {
        if (h != INVALID_HANDLE_VALUE && h == active) {
            active = INVALID_HANDLE_VALUE;
            activePid = 0;
            activeDev = NULL;
            activeTx = MOUSE_TX;
            if (err != ERROR_INVALID_HANDLE && closeTransportHandle) closeTransportHandle(h);
        }
        return ST_DISCONNECTED;
    }
    return ST_IO_ERROR;
}

static int exchangeChecked(HANDLE h, int txid, int cls, int cmd, const BYTE *args,
                           int len, BYTE *out, int *replyStatus, int dockBound) {
    BYTE t[REPORT_BYTES] = {0}, r[REPORT_BYTES];
    int attempt, poll, matched, readOnly;
    int wireless = devHasCap(probeDev ? probeDev : activeDev, DEV_WIRELESS);
    if (replyStatus) *replyStatus = ST_IO_ERROR;
    /* Snapshot the payload first: a caller may reuse its reply buffer. */
    if (len > 0 && len <= ARG_BYTES && args) memcpy(t + 9, args, len);
    if (out) memset(out, 0, ARG_BYTES);
    if (h == INVALID_HANDLE_VALUE || len < 0 || len > ARG_BYTES ||
        (len && !args) || (unsigned)cls > 255 || (unsigned)cmd > 255) return 0;
    readOnly = (cmd & 0x80) != 0;
    if (cls == 0x0b && cmd == 0x86) {
        const RazerDeviceInfo *spiDev = findKnownRazerDevice(activePid);
        int fullSpi = devHasCap(spiDev, DEV_SPI_ALLOW) ||
                      (activePid != 0 && devHasCap(spiDev, DEV_RX_POLLING_PROXY) &&
                       proxySpiVerifiedPid == activePid &&
                       proxySpiVerifiedHandle == h &&
                       proxySpiVerifiedTx == txid);
        int proxyProbe = proxyProbeInFlight && devHasCap(spiDev, DEV_RX_POLLING_PROXY) &&
                         len == 4 && t[9] == 2 && t[10] == 13 && t[11] == 0x48;
        int paw3399Spi = devHasCap(spiDev, DEV_SPI_PAW3399);
        int focusXSpi = devHasCap(spiDev, DEV_SPI_FOCUSX26K);
        int pmw3389Spi = devHasCap(spiDev, DEV_SPI_PMW3389);
        int gen3Spi = devHasCap(spiDev, DEV_SPI_GEN3_V4P);
        if (!spiDev || (!fullSpi && !proxyProbe && !paw3399Spi && !focusXSpi && !pmw3389Spi && !gen3Spi)) {
            if (replyStatus) *replyStatus = 5;
            return 0;
        }
        if (proxyProbe) {
            readOnly = 1;
        } else if (len == 17 && t[9] == 0x1F) {
            readOnly = 1;
        } else if (gen3Spi) {
            /* Viper V4 Pro Gen-3 0B:86 (Credit: Qiye-Theideamaker/ViperV4Pro-OpenConfig):
               op=1 (4B RAM write), op=2 (4B RAM read), op=3 (6B clear/Flash persist), op=4 (7B Flash read). */
            if (len == 4 && (t[9] == 1 || t[9] == 2)) {
                BYTE b = t[10], reg = t[11], val = t[12];
                int allowed = 0;
                if (t[9] == 2) {
                    allowed = (b == 0 && (reg == 0x00 || reg == 0x07 || reg == 0x0F || reg == 0x10 || reg == 0x40 || reg == 0x56)) ||
                              (b == 5 && reg == 0x44) ||
                              (b == 6 && (reg == 0x53 || reg == 0x6B)) ||
                              (b == 12 && reg == 0x4D) ||
                              (b == 24 && (reg == 0x40 || reg == 0x41 || reg == 0x46 || reg == 0x54));
                } else {
                    allowed = (b == 0 && (reg == 0x40 || reg == 0x56)) ||
                              (b == 5 && reg == 0x44) ||
                              (b == 6 && (reg == 0x53 || reg == 0x6B)) ||
                              (b == 7 && reg == 0x40 && (val == 0x40 || val == 0x41)) ||
                              (b == 12 && reg == 0x4D) ||
                              (b == 24 && (reg == 0x40 || reg == 0x41 || reg == 0x46 || reg == 0x54));
                }
                if (!allowed) {
                    if (replyStatus) *replyStatus = 5;
                    return 0;
                }
                readOnly = t[9] == 2;
            } else if ((len == 6 || len == 8) && t[9] == 3) {
                /* v1.13.00 accepts the full 8-byte clear frame; extra tail bytes must be zero. */
                int isClear = (t[10] == 0xFF && t[11] == 0 && t[12] == 0 && t[13] == 0 && t[14] == 0 &&
                              (len == 6 || (t[15] == 0 && t[16] == 0)));
                int isPersist = ((t[10] & ~0x1F) == 0 && t[11] <= 0x3F && t[14] <= 4 &&
                                 (len == 6 || (t[15] == 0 && t[16] == 0)));
                if (!isClear && !isPersist) {
                    if (replyStatus) *replyStatus = 5;
                    return 0;
                }
                readOnly = 0;
            } else if (len == 7 && t[9] == 4) {
                if (t[10] || t[11] || t[12] || t[13] || t[14] || t[15]) {
                    if (replyStatus) *replyStatus = 5;
                    return 0;
                }
                readOnly = 1;
            } else {
                if (replyStatus) *replyStatus = 5;
                return 0;
            }
        } else if (!fullSpi) {
            int allowedReg = 0;
            if (pmw3389Spi) {
                if (len == 4 && (t[9] == 3 || t[9] == 4)) {
                    allowedReg = (t[10] == 0 && t[11] == 0 && t[12] == 0);
                } else if (len == 4 && (t[9] == 1 || t[9] == 2)) {
                    allowedReg = (t[10] == 0 && (t[11] == 0x10 || t[11] == 0x11 || t[11] == 0x42 || t[11] == 0x63) && (t[9] == 1 || t[12] == 0));
                }
            } else if (len == 4 && (t[9] == 1 || (t[9] == 2 && t[12] == 0))) {
                if (paw3399Spi) {
                    allowedReg = (t[10] == 13 && t[11] == 0x48) ||
                                 (t[10] == 0  && t[11] == 0x40) ||
                                 (t[10] == 7  && t[11] == 0x42);
                } else if (focusXSpi) {
                    allowedReg = (t[10] == 0  && t[11] == 0x40) ||
                                 (t[10] == 7  && t[11] == 0x42) ||
                                 (t[10] == 6  && t[11] == 0x62);
                }
            }
            if (!allowedReg) {
                if (replyStatus) *replyStatus = 5;
                return 0;
            }
            readOnly = (t[9] == 2 || t[9] == 4);
        } else if (len == 4 && (t[9] == 1 || t[9] == 2)) {
            readOnly = t[9] == 2;
        } else if (len == 6 && t[9] == 0x10) {
            readOnly = 0;
        } else if (len == 25 && t[9] == 0x11) {
            readOnly = 1;
        } else if (len == 4 && t[9] == 0x12) {
            readOnly = 0;
        } else {
            if (replyStatus) *replyStatus = 5;
            return 0;
        }
    }
    /* A polling-only model must not implicitly unlock every known-device SET.
       Validate the copied packet, including the link-specific selector. */
    if (!readOnly && devHasCap(findKnownRazerDevice(activePid), DEV_POLL_ONLY)) {
        if (txid != MOUSE_TX || cls != 0 || !rateOnlyPacket(activePid,cmd,len,t+9) ||
            (activePid == 0x00F1 && !dockBound)) {
            if (replyStatus) *replyStatus = 5;
            return 0;
        }
    }
    /* Unknown VID 0x1532 PIDs default to strict READ-ONLY at transport layer. */
    if (!readOnly && !findKnownRazerDevice(activePid)) {
        if (replyStatus) *replyStatus = 5;
        return 0;
    }
    t[2] = (BYTE)txid; t[6] = (BYTE)len; t[7] = (BYTE)cls; t[8] = (BYTE)cmd;
    t[89] = packetXor(t);
    for (attempt = 0; attempt < 3; ++attempt) {
        int busyReply = 0, lastMatched = 0, attemptStatus = ST_IO_ERROR;
        int maxPolls = wireless ? 8 : 5;
        if (replyStatus) *replyStatus = ST_IO_ERROR;
        if (!api.set(h, t, REPORT_BYTES)) {
            if (replyStatus) *replyStatus = classifyIoError(h);
            return 0;
        }
        Sleep(wireless ? (attempt ? 80 : 50) : (attempt ? 65 : 30));
        matched = 0;
        for (poll = 0; poll < maxPolls; ++poll) {
            memset(r, 0, sizeof(r));
            if (!api.get(h, r, REPORT_BYTES)) {
                if (replyStatus) *replyStatus = classifyIoError(h);
                return 0;
            }
            matched = matches(r, t);
            if (matched) {
                lastMatched = 1;
                attemptStatus = r[1];
                if (replyStatus) *replyStatus = r[1];
            }
            if (matched && cls == 0x0b && cmd == 0x86 &&
                r[1] == 3 && r[9] == 0xbb) {
                /* Only treat 0B:86 0xBB as retryable BUSY when declared length is valid (4..80). */
                if (r[6] < 4 || r[6] > ARG_BYTES) {
                    if (replyStatus) *replyStatus = ST_IO_ERROR;
                    return 0;
                }
                if (replyStatus) *replyStatus = 1;
                attemptStatus = 1;
                busyReply = 1;
                break;
            }
            if (matched && r[1] == 2) {
                if (r[6] > ARG_BYTES) {
                    if (replyStatus) *replyStatus = ST_IO_ERROR;
                    return 0;
                }
                if (r[6] < (BYTE)minReplyLen(cls, cmd, len) || (cls == 0x02 && cmd == 0x84 && r[9] <= 40 && r[6] < (BYTE)(1 + r[9])) || (cls == 0x0b && cmd == 0x85 && r[6] == 5 && r[11] == 4 && r[12] <= r[13])) {
                    if (replyStatus) *replyStatus = ST_SHORT_REPLY;
                    return 0;
                }
                if (cls == 0x0b && cmd == 0x86) {
                    if (t[9] == 1 || t[9] == 2) {
                        if (r[9] != 0xaa || r[10] != t[10] || r[11] != t[11]) {
                            /* Stock dispatchers echo unchanged arguments as success. */
                            if (replyStatus && !memcmp(r + 9, t + 9, 4)) *replyStatus = 5;
                            return 0;
                        }
                    } else if (r[9] != 0xaa) {
                        if (replyStatus && r[9] == t[9]) *replyStatus = 5;
                        return 0;
                    }
                }
                if (out && r[6] > 0) {
                    int copyLen = r[6];
                    /* OpenRazer / HyperPolling 00:C0 with len=1 replies r[6]=1 while placing the rate mask in r[10]. */
                    if (cls == 0x00 && cmd == 0xc0 && len == 1 && r[6] == 1) copyLen = 2;
                    /* Defensive clamp: never copy beyond ARG_BYTES even if the earlier checks change. */
                    if (copyLen > ARG_BYTES) {
                        if (replyStatus) *replyStatus = ST_IO_ERROR;
                        return 0;
                    }
                    memcpy(out, r + 9, (size_t)copyLen);
                }
                return 1;
            }
            if (matched && r[1] == 1 && r[6] > ARG_BYTES) {
                if (replyStatus) *replyStatus = ST_IO_ERROR;
                return 0;
            }
            /* Status 0 means firmware has not yet overwritten the echoed request frame. */
            if (matched && r[1] != 0 && r[1] != 1) break;
            if (poll + 1 < maxPolls) Sleep(15);
        }
        if (!lastMatched && replyStatus) *replyStatus = ST_IO_ERROR;
        /* Standard Razer BUSY (status 1) or in-flight status 0 (echoed frame not yet consumed on wireless/HyperPolling dongles)
           requires re-sending SetFeature for non-0B:86 commands. */
        if (lastMatched && (attemptStatus == 1 || attemptStatus == 0) && !(cls == 0x0b && cmd == 0x86)) busyReply = 1;
        /* For 0B:86 sensor writes, never retry unless explicit 0xBB BUSY was returned inside the poll loop. */
        if (dockBound) break; /* Do not resend to a potentially different peer. */
        if (busyReply) continue;
        if (!readOnly) break;
        if (lastMatched && attemptStatus != 0 && attemptStatus != 1 && attemptStatus != 4) break;
    }
    return 0;
}

static int exchangeStatus(HANDLE h, int txid, int cls, int cmd, const BYTE *args,
                          int len, BYTE *out, int *replyStatus) {
    return exchangeChecked(h,txid,cls,cmd,args,len,out,replyStatus,0);
}

/* Recheck the dock while holding the transport lock. No raw SET is allowed.
   The dock protocol cannot make radio-side pairing changes atomic. */
int setDockRateForPeer(int expectedPid, int code) {
    BYTE req[80]={0}, reply[80], args[2]={0,(BYTE)code};
    int ok=0, status=5;
    enterTransport();
    if (activePid==0x00F1 && activeTx==MOUSE_TX && expectedPid &&
        code>0 && code<=64 && !(code & (code-1)) &&
        exchangeStatus(active,MOUSE_TX,0,0xbf,req,80,reply,&status)) {
        status=5;
        if (dockRatePeer(reply)==expectedPid) {
            ok=exchangeChecked(active,MOUSE_TX,0,0x40,args,2,reply,&status,1);
            traceRateCommand(MOUSE_TX,0,0x40,args,2,reply,ok,status);
        }
    }
    lastStatus=status;
    LeaveCriticalSection(&guard);
    return ok;
}

static int exchange(HANDLE h, int txid, int cls, int cmd, const BYTE *args,
                    int len, BYTE *out) {
    int status = ST_IO_ERROR;
    int ok = exchangeStatus(h, txid, cls, cmd, args, len, out, &status);
    lastStatus = status;
    return ok;
}

static int buildTxCandidates(const RazerDeviceInfo *dev, int candidates[3]) {
    int n = 0;
    int defTx = (dev && dev->defaultTx && dev->defaultTx != RECEIVER_TX) ? dev->defaultTx : MOUSE_TX;
    candidates[n++] = defTx;
    if (defTx != MOUSE_TX) candidates[n++] = MOUSE_TX;
    if (defTx != ALT_MOUSE_TX) candidates[n++] = ALT_MOUSE_TX;
    return n;
}

static int respondsOnTx(HANDLE h, int tx) {
    BYTE zeros[4] = {0};
    return exchange(h, tx, 0, 0x81, zeros, 2, NULL) ||
           exchange(h, tx, 0, 0x87, zeros, 4, NULL);
}

/* Auto-probe activeTx using 00:81 (with 00:87 fallback). Never uses 0xFF (RECEIVER_TX). */
static int probeActiveTx(HANDLE h, const RazerDeviceInfo *dev, int *foundTx) {
    int candidates[3], count, i, ok = 0;
    const RazerDeviceInfo *prevProbe = probeDev;
    probeDev = dev;
    count = buildTxCandidates(dev, candidates);
    for (i = 0; i < count; ++i) {
        int tx = candidates[i];
        if (respondsOnTx(h, tx)) {
            if (foundTx) *foundTx = tx;
            ok = 1;
            break;
        }
    }
    probeDev = prevProbe;
    return ok;
}

static int receiverResponds(HANDLE h) {
    return respondsOnTx(h, RECEIVER_TX);
}

static int probeInterfaceRank(HANDLE h, const RazerDeviceInfo *dev) {
    const RazerDeviceInfo *prevProbe = probeDev;
    int rank = 0;
    probeDev = dev;
    if (probeActiveTx(h, dev, NULL)) rank = 2;
    else if (devHasCap(dev, DEV_RECEIVER) && receiverResponds(h)) rank = 1;
    probeDev = prevProbe;
    return rank;
}

static void formatDisplayName(wchar_t out[128], int pid, const wchar_t *path) {
    const RazerDeviceInfo *known = findKnownRazerDevice(pid);
    const wchar_t *instance, *end;
    wchar_t id[80];
    size_t n;
    /* Preserve the PnP instance fragment so equal-model choices look distinct. */
    instance = wcschr(path, L'#');
    if (instance) instance = wcschr(instance + 1, L'#');
    instance = instance ? instance + 1 : path;
    end = wcschr(instance, L'#');
    n = end ? (size_t)(end - instance) : wcslen(instance);
    if (n >= 80) n = 79;
    memcpy(id, instance, n * sizeof(wchar_t));
    id[n] = 0;
    if (known) _snwprintf(out, 127, L"%ls  %ls", known->name, id);
    else _snwprintf(out, 127, L"Razer Mouse (0x%04X)  %ls", pid, id);
    out[127] = 0;
}

static void addInterface(const wchar_t *path) {
    HANDLE h;
    int pid, i, dupIdx = -1;
    wchar_t pnpId[128];
    const RazerDeviceInfo *dev;
    if (!path || wcslen(path) >= 512) return;
    for (i = 0; i < deviceCount; ++i)
        if (!_wcsicmp(devicePaths[i], path)) return;
    {
        wchar_t upper[512];
        lstrcpynW(upper, path, 512);
        CharUpperBuffW(upper, lstrlenW(upper));
        if (!wcsstr(upper, L"VID_1532")) return;
    }
    h = openFeature(path);
    if (h == INVALID_HANDLE_VALUE) return;
    pid = compatible(h);
    if (!pid) { CloseHandle(h); return; }
    dev = lookupRazerDevice(pid);
    if (interfaceIdentity(path, pnpId) && pnpId[0]) {
        for (i = 0; i < deviceCount; ++i) {
            if (discoveredPids[i] == pid && discoveredIdentities[i][0] &&
                !_wcsicmp(discoveredIdentities[i], pnpId)) {
                dupIdx = i;
                break;
            }
        }
    }
    if (dupIdx >= 0) {
        int rankNew = probeInterfaceRank(h, dev);
        if (discoveredProbed[dupIdx] < 0) {
            HANDLE hOld = openFeature(devicePaths[dupIdx]);
            if (hOld != INVALID_HANDLE_VALUE) {
                discoveredProbed[dupIdx] = probeInterfaceRank(hOld, dev);
                CloseHandle(hOld);
            } else {
                discoveredProbed[dupIdx] = -1;
            }
        }
        CloseHandle(h);
        if (rankNew > discoveredProbed[dupIdx]) {
            if (!copyWide(devicePaths[dupIdx], sizeof(devicePaths[dupIdx]) / sizeof(devicePaths[dupIdx][0]), path)) return;
            formatDisplayName(deviceNames[dupIdx], pid, path);
            discoveredProbed[dupIdx] = rankNew;
        }
        return;
    }
    CloseHandle(h);
    if (deviceCount >= DEVICE_LIMIT) return;
    if (!copyWide(devicePaths[deviceCount], sizeof(devicePaths[deviceCount]) / sizeof(devicePaths[deviceCount][0]), path)) return;
    formatDisplayName(deviceNames[deviceCount], pid, path);
    lstrcpynW(discoveredIdentities[deviceCount], pnpId, 128);
    discoveredPids[deviceCount] = pid;
    discoveredProbed[deviceCount] = -1;
    ++deviceCount;
}

int discover(void) {
    GUID guid;
    HANDLE list;
    DWORD i;
    int count;
    enterTransport();
    deviceCount = 0;
    if (!loadApi()) goto done;
    api.guid(&guid);
    list = api.list(&guid, NULL, NULL, 0x12); /* PRESENT | DEVICEINTERFACE */
    if (list == INVALID_HANDLE_VALUE) goto done;
    for (i = 0; ; ++i) {
        ViperInterface iface = { 0 };
        BYTE *detail;
        DWORD size = 0;
        iface.cbSize = sizeof(iface);
        if (!api.enumerate(list, NULL, &guid, i, &iface)) break;
        api.detail(list, &iface, NULL, 0, &size, NULL);
        if (size < 6 || size > 65536) continue;
        detail = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
        if (!detail) break;
        *(DWORD *)detail = sizeof(void *) == 8 ? 8 : 6;
        if (api.detail(list, &iface, detail, size, NULL, NULL))
            addInterface((const wchar_t *)(detail + sizeof(DWORD)));
        HeapFree(GetProcessHeap(), 0, detail);
    }
    api.destroy(list);
done:
    count = deviceCount;
    LeaveCriticalSection(&guard);
    return count;
}

/* One read-only probe. Only a matching ACK proves register access.
   BUSY (status 1), timeout (4), or malformed reply stay inconclusive (-1). */
int probeSensorHook(void) {
    BYTE args[4] = {2, 13, 0x48, 0}, out[ARG_BYTES];
    int status, ok, tx, gen3, isProxy;
    const RazerDeviceInfo *dev;
    enterTransport();
    dev = findKnownRazerDevice(activePid);
    gen3 = devHasCap(dev, DEV_SPI_GEN3_V4P);
    isProxy = devHasCap(dev, DEV_RX_POLLING_PROXY);
    if (gen3) {
        args[1] = 0; args[2] = 0x00; /* Focus Pro 50K Gen-3 Product ID (0x5A) */
    } else if (devHasCap(dev, DEV_SPI_FOCUSX26K)) {
        args[1] = 0; args[2] = 0x40;
    } else if (devHasCap(dev, DEV_SPI_PMW3389)) {
        args[1] = 0; args[2] = 0x11;
    }
    tx = activeTx ? activeTx : MOUSE_TX;
    if (isProxy) proxyProbeInFlight = 1;
    ok = exchangeStatus(active, tx, 11, 0x86, args, 4, out, &status);
    proxyProbeInFlight = 0;
    if (ok && gen3 && (out[0] != 0xaa || out[1] != 0 || out[2] != 0 || out[3] != 0x5a)) {
        ok = 0;
        status = 5;
    }
    if (isProxy) {
        proxySpiVerifiedPid = ok ? activePid : 0;
        proxySpiVerifiedHandle = ok ? active : INVALID_HANDLE_VALUE;
        proxySpiVerifiedTx = ok ? tx : 0;
    }
    lastStatus = status;
    LeaveCriticalSection(&guard);
    if (ok) return 1;
    return status == 5 ? 0 : -1;
}

int discoveredPid(int index) {
    int p;
    enterTransport();
    p = (index >= 0 && index < deviceCount) ? discoveredPids[index] : 0;
    LeaveCriticalSection(&guard);
    return p;
}

static const RazerDeviceInfo *currentDeviceInfoUnlocked(void) {
    if (activeDev) return activeDev;
    return activePid ? lookupRazerDevice(activePid) : NULL;
}

const RazerDeviceInfo *activeDeviceInfo(void) {
    const RazerDeviceInfo *dev;
    enterTransport();
    dev = currentDeviceInfoUnlocked();
    LeaveCriticalSection(&guard);
    return dev;
}

int lastCommandStatus(void) {
    int st;
    enterTransport();
    st = lastStatus;
    LeaveCriticalSection(&guard);
    return st;
}

static void closeActive(void) {
    if (active != INVALID_HANDLE_VALUE) CloseHandle(active);
    active = INVALID_HANDLE_VALUE;
    activePid = 0;
    activeTx = MOUSE_TX;
    activeMouseOnlineFlag = 0;
    activeDev = NULL;
    activeUsbSpeed = -1;
    proxySpiVerifiedPid = 0;
    proxySpiVerifiedHandle = INVALID_HANDLE_VALUE;
    proxySpiVerifiedTx = 0;
    proxyProbeInFlight = 0;
    lastStatus = ST_IO_ERROR;
}

int bindDevice(int index) {
    HANDLE h;
    int pid, tx = MOUSE_TX, result = 0;
    const RazerDeviceInfo *dev;
    enterTransport();
    closeActive();
    if (index < 0 || index >= deviceCount) goto done;
    h = openFeature(devicePaths[index]);
    if (h == INVALID_HANDLE_VALUE) goto done;
    pid = compatible(h);
    if (pid) {
        const RazerDeviceInfo *prevProbe = probeDev;
        dev = lookupRazerDevice(pid);
        probeDev = dev;
        if (probeActiveTx(h, dev, &tx)) {
            active = h;
            activePid = pid;
            activeTx = tx;
            activeMouseOnlineFlag = 1;
            activeUsbSpeed = queryUsbSpeedForPath(devicePaths[index]);
            activeDev = dev;
            result = 1;
        } else if (devHasCap(dev, DEV_RECEIVER) && receiverResponds(h)) {
            active = h;
            activePid = pid;
            activeTx = (dev->defaultTx && dev->defaultTx != RECEIVER_TX) ? dev->defaultTx : MOUSE_TX;
            activeMouseOnlineFlag = 0;
            activeUsbSpeed = queryUsbSpeedForPath(devicePaths[index]);
            activeDev = dev;
            result = 1;
        } else {
            CloseHandle(h);
        }
        probeDev = prevProbe;
    } else {
        CloseHandle(h);
    }
done:
    LeaveCriticalSection(&guard);
    return result;
}

int activeMouseOnline(void) {
    int ok;
    enterTransport();
    ok = activeMouseOnlineFlag;
    LeaveCriticalSection(&guard);
    return ok;
}

int connectedUsbSpeed(void) {
    int spd;
    enterTransport();
    spd = activeUsbSpeed;
    LeaveCriticalSection(&guard);
    return spd;
}

int connectedPid(void) {
    int pid;
    enterTransport();
    pid = activePid;
    LeaveCriticalSection(&guard);
    return pid;
}

int proxySpiVerified(void) {
    int ok;
    enterTransport();
    ok = activePid != 0 && proxySpiVerifiedPid == activePid &&
         proxySpiVerifiedHandle == active &&
         proxySpiVerifiedTx == (activeTx ? activeTx : MOUSE_TX) &&
         devHasCap(findKnownRazerDevice(activePid), DEV_RX_POLLING_PROXY);
    LeaveCriticalSection(&guard);
    return ok;
}

void disconnectDevice(void) {
    enterTransport();
    closeActive();
    LeaveCriticalSection(&guard);
}

int commandStatus(int cls, int cmd, unsigned char *args, int len, unsigned char out[80], int *outStatus) {
    int ok = 0, tx, status = ST_IO_ERROR;
    enterTransport();
    if (active == INVALID_HANDLE_VALUE || activePid == 0) {
        if (out) memset(out, 0, ARG_BYTES);
        lastStatus = status;
        LeaveCriticalSection(&guard);
        if (outStatus) *outStatus = status;
        return 0;
    }
    tx = activeTx ? activeTx : MOUSE_TX;
    ok = exchangeStatus(active, tx, cls, cmd, args, len, out, &status);
    traceRateCommand(tx, cls, cmd, args, len, out, ok, status);
    lastStatus = status;
    LeaveCriticalSection(&guard);
    if (outStatus) *outStatus = status;
    return ok;
}

int command(int cls, int cmd, unsigned char *args, int len, unsigned char out[80]) {
    return commandStatus(cls, cmd, args, len, out, NULL);
}

int receiverCommandStatus(int cls, int cmd, unsigned char *args, int len, unsigned char out[80], int *outStatus) {
    int ok = 0, status = 0;
    const RazerDeviceInfo *dev;
    enterTransport();
    if (active == INVALID_HANDLE_VALUE || activePid == 0) {
        if (out) memset(out, 0, ARG_BYTES);
        lastStatus = ST_IO_ERROR;
        LeaveCriticalSection(&guard);
        if (outStatus) *outStatus = ST_IO_ERROR;
        return 0;
    }
    dev = currentDeviceInfoUnlocked();
    /* Wired Viper 8KHz uses FF only for the paired polling SET.
       Do not grant it receiver capabilities or arbitrary FF commands. */
    if (devHasCap(dev, DEV_RECEIVER) ||
        (activePid == 0x0091 && cls == 0 && cmd == 0x40 && len == 2 && args &&
         args[0] == 1 && args[1] && args[1] <= 64 && !(args[1] & (args[1] - 1)))) {
        ok = exchangeStatus(active, RECEIVER_TX, cls, cmd, args, len, out, &status);
        traceRateCommand(RECEIVER_TX, cls, cmd, args, len, out, ok, status);
        lastStatus = status;
    } else {
        if (out) memset(out, 0, ARG_BYTES);
        lastStatus = 0;
    }
    LeaveCriticalSection(&guard);
    if (outStatus) *outStatus = status;
    return ok;
}

int receiverCommand(int cls, int cmd, unsigned char *args, int len, unsigned char out[80]) {
    return receiverCommandStatus(cls, cmd, args, len, out, NULL);
}

static int version(int isReceiver, BYTE *out) {
    BYTE zeros[4] = {0};
    int txid;
    int ok = 0;
    const RazerDeviceInfo *dev;
    enterTransport();
    dev = currentDeviceInfoUnlocked();
    txid = isReceiver ? RECEIVER_TX : (activeTx ? activeTx : MOUSE_TX);
    if (out) memset(out, 0, ARG_BYTES);
    if (!isReceiver || devHasCap(dev, DEV_RECEIVER)) {
        if (exchange(active, txid, 0, 0x87, zeros, 4, out)) {
            if (out) out[79] = 1;
            ok = 1;
        } else if (exchange(active, txid, 0, 0x81, zeros, 2, out)) {
            if (out) { out[2] = 0; out[79] = 0; }
            ok = 1;
        }
    } else {
        lastStatus = 0;
    }
    LeaveCriticalSection(&guard);
    return ok;
}

int mouseVersion(unsigned char out[80]) { return version(0, out); }
int receiverVersion(unsigned char out[80]) { return version(1, out); }
