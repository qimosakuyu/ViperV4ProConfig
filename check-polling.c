/* Viper V4 Pro integration: upstream co-authors Qiye-Theideamaker & loannes | https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig | Non-commercial; see LICENSE. */
/* Offline integration test. Actual settings.c + transport.c; only HID Set/Get are fake.
   Keep the reported configuration and the simulated endpoint period independent. */
#include "transport.c"
#include "settings.h"
#include <stdlib.h>
static BYTE last[REPORT_BYTES];
static int legacy, runtime, saved, host, writes, fail, mode, savedWrites;
static BOOLEAN WINAPI setReport(HANDLE h, void *buf, ULONG size) {
    if (h != active || size != sizeof(last)) return FALSE;
    memcpy(last, buf, size);
    if (last[7] || (last[2] != 0x1f && !(mode==12 && last[2]==0xff && last[9]==1)) || last[89] != packetXor(last)) return FALSE;
    return TRUE;
}
static BOOLEAN WINAPI getReport(HANDLE h, void *buf, ULONG size) {
    BYTE *r = buf;
    int sel = last[9];
    if (h != active || size != sizeof(last)) return FALSE;
    memcpy(r,last,size); r[1]=2;
    switch(last[8]) {
    case 0x85:
        if (mode==2 || mode==11) r[9]=(BYTE)legacy;
        else if (mode==6) r[1]=4;
        else r[1]=5;
        break;
    case 0x05:
        if((mode!=2 && mode!=11) || last[6]!=1) return FALSE;
        legacy=last[9]; host=1000/legacy; writes++; if(mode==11) return FALSE; break;
    case 0xc0:
        if (sel>1) return FALSE;
        if (mode==13) { r[6]=1; r[9]=1; r[10]=8; break; }
        if (mode==14 && sel) { r[1]=5; break; }
        if (mode==17 && sel) { r[1]=5; break; }
        if (mode==12 && sel && last[2]==0xff) { r[10]=(BYTE)saved; break; }
        if (mode==12 && sel) { r[10]=(BYTE)runtime; break; }
        if (mode==1 || mode==4 || mode==7) {
            r[6]=1; r[9]=0; r[10]=(BYTE)runtime;
        } else if ((mode==3 || mode==8) && sel && savedWrites && saved==16) {
            r[10]=8; /* returned a stale value on all convergence checks */
        } else if (mode==5 && sel) {
            r[1]=4;
        } else r[10]=(BYTE)(sel?saved:runtime);
        break;
    case 0x40:
        if (sel>1 || last[6]!=2 || !last[10]) return FALSE;
        writes++;
        if (sel) {
            savedWrites++;
            if(mode==4 || mode==17){r[1]=5;break;}
            if(mode==12 && last[2]!=0xff) break;
            if(mode==15 || mode==16) {
                if(runtime != last[10]) { saved=last[10]; runtime=last[10]; host=8000/saved; }
                break;
            }
            saved=last[10];
            if(mode==9 && saved==16) return FALSE; /* SET committed; GET ack lost */
            if (mode!=2 && runtime==saved) host=8000/saved;
        } else {
            runtime=last[10];
            if(mode==10 && runtime==16) return FALSE;
            /* Model 3/8: stored and runtime are independent and begin unequal.
               Model 7: simple V2, only selector zero affects the endpoint. */
            if (mode==3 || mode==8 || mode==7) host=8000/runtime;
        }
        break;
    default: return FALSE;
    }
    r[89]=packetXor(r);
    return TRUE;
}
static void rateCase(int pid,int model) {
    int before=0,after=0,ok,expected;
    activePid=pid;activeDev=lookupRazerDevice(pid);activeTx=MOUSE_TX;
    legacy=1;runtime=8;saved=(model==3 || model==8 || model==9 ? 4:8);host=1000;
    writes=savedWrites=0;mode=model;
    if(model==6) {
        ok=writeSetting(0,500);
        printf("%s PID=%04X model=6 legacy timeout writes=%d\n",!ok&&!writes?"PASS":"FAIL",pid,writes);
        if(ok||writes)fail++;
        return;
    }
    if(model==8){runtime=16;host=500;}
    if(model==16){runtime=16;saved=8;host=500;}
    if(!readSetting(0,&before) || before!=host) exit(2);
    ok=writeSetting(0,500);
    if(!readSetting(0,&after))exit(3);
    if(model==15) expected=ok && after==500 && host==500 && saved==16 && writes==1;
    else if(model==16) expected=ok && after==500 && host==500 && saved==16 && writes==3;
    else if(model==9 || model==10)
        expected=!ok && after==before && host==before && runtime==8 && saved==(model==9?4:8);
    else if(model==11) expected=ok && after==500 && host==500 && writes==1;
    else if(model==12) expected=ok && after==500 && host==500 && saved==16 && writes==2;
    else if(model==1 || model==2 || model==7)
        expected=ok && host==500 && after==500 && writes==(model==1?2:1);
    else
        expected=!ok && after==before && host==before && saved==((model==3||model==8)?4:8) && (model!=5 || !writes);
    printf("%s PID=%04X model=%d target=500 ok=%d read=%d endpoint=%d writes=%d savedCode=%d\n",
          expected?"PASS":"FAIL",pid,model,ok,after,host,writes,saved);
    if(!expected)fail++;
}
static void rejectCase(int model, int change) {
    PollingState initial;
    int ok;
    mode=model; activePid=0xc1; activeDev=lookupRazerDevice(activePid);
    runtime=8; saved=8; writes=savedWrites=0;
    if(mode==13) {
        int value;
        ok=!readSetting(0,&value) && !writeSetting(0,500);
    } else {
        if (!readPollingState(&initial)) exit(4);
        if (change==1) saved=4;
        if (change==2) runtime=4;
        if (change==3) mode=14;
        if (change==4) mode=1;
        if (change==5) { activePid=0xbf; activeDev=lookupRazerDevice(activePid); }
        ok=!writePollingChecked(500,&initial);
    }
    printf("%s model=%d drift=%d writes=%d\n",ok&&!writes?"PASS":"FAIL",model,change,writes);
    if(!ok||writes)fail++;
}
int main(void){
    active=(HANDLE)(ULONG_PTR)1;api.set=setReport;api.get=getReport;
    rateCase(0x00b2,1);rateCase(0x00c1,1);
    rateCase(0x00e5,15);rateCase(0x00e6,15);rateCase(0x00e5,16);rateCase(0x00e6,16);
    rateCase(0x00c0,2);rateCase(0x00b7,2);rateCase(0x00a6,2);
    rateCase(0x00c1,3);rateCase(0x00c1,4);rateCase(0x00c1,5);
    rateCase(0x00c0,6);rateCase(0x00b7,7);rateCase(0x00c1,8);
    rateCase(0x00c1,9);rateCase(0x00c1,10);rateCase(0x00c0,11);rateCase(0x00b3,12);
    rejectCase(13,0);
    for (int i=1;i<=5;i++) rejectCase(0,i);
    /* R3_NO_FLASH_WHEN_STORED_ZERO */
    {
        PollingState ps = {0};
        activePid = 0x00E6; activeDev = lookupRazerDevice(0x00E6); activeTx = MOUSE_TX;
        mode = 17; runtime = 8; saved = 8; host = 1000; writes = 0; savedWrites = 0;
        if (!readPollingState(&ps) || ps.stored != 0) {
            printf("FAIL R3_NO_FLASH_WHEN_STORED_ZERO readPollingState stored=%d\n", ps.stored);
            fail++;
        } else {
            int ok = writePollingChecked(500, &ps);
            if (ok || savedWrites != 1) {
                printf("FAIL R3_NO_FLASH_WHEN_STORED_ZERO ok=%d savedWrites=%d\n", ok, savedWrites);
                fail++;
            } else {
                printf("PASS R3_NO_FLASH_WHEN_STORED_ZERO savedWrites=1 (0 restore flash writes)\n");
            }
        }
    }
    return fail!=0;
}
