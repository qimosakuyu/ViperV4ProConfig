/* Viper V4 Pro integration: upstream co-authors Qiye-Theideamaker & loannes | https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig | Non-commercial; see LICENSE. */
#ifndef RAZER_CONFIG_APP_H
#define RAZER_CONFIG_APP_H

#include <windows.h>
#include "devices.h"
#include "settings.h"

#define KEYS 17

int discover(void);
int bindDevice(int index);
int activeMouseOnline(void);
#define USB_SPEED_UNKNOWN (-1)
#define USB_SPEED_LOW     0
#define USB_SPEED_FULL    1
#define USB_SPEED_HIGH    2
#define USB_SPEED_SUPER   3

int connectedPid(void);
int connectedUsbSpeed(void);
int startRateTrace(void);
void traceRateSample(int pid, int configured, int hz, int intervals);
int discoveredPid(int index);
const RazerDeviceInfo *activeDeviceInfo(void);
int lastCommandStatus(void);
int probeSensorHook(void); /* 1 confirmed, 0 rejected, -1 inconclusive/busy */
void disconnectDevice(void);
int command(int cls, int cmd, unsigned char *args, int len, unsigned char out[80]);
int commandStatus(int cls, int cmd, unsigned char *args, int len, unsigned char out[80], int *outStatus);
int receiverCommand(int cls, int cmd, unsigned char *args, int len, unsigned char out[80]);
int receiverCommandStatus(int cls, int cmd, unsigned char *args, int len, unsigned char out[80], int *outStatus);
int receiverVersion(unsigned char out[80]);
int mouseVersion(unsigned char out[80]);
extern wchar_t deviceNames[32][128], devicePaths[32][512];

HWND ui(int id);
int layoutWidth(void);
int layoutHeight(void);
void buildLayout(HWND root, int chinese);
void destroyLayout(void);
void showPage(int page);

#endif
