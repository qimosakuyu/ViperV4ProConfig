/* Viper V4 Pro integration: upstream co-authors Qiye-Theideamaker & loannes | https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig | Non-commercial; see LICENSE. */
/* Offline only: exercise production settings + packet framing against synthetic
   HID profiles. Limits/default TX are a frozen snapshot, not hardware evidence.
   DUAL intentionally acknowledges both protocols but only legacy changes cadence.
   For V2 the endpoint only follows a correctly routed second SET. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#define Sleep(ms) ((void)(ms))
#include "transport.c"
#include "settings.h"

enum Kind { LEGACY, DUAL, SINGLE, PAIR, SAVE, FF_PAIR, FF_SAVE, BT125 };
typedef struct { int pid, tx, dpi, hz; enum Kind kind; } Profile;
static const Profile profiles[] = {
    {0x00E5, 0x1F, 50000, 8000, PAIR   }, /* Viper V4 Pro USB */
    {0x00E6, 0x1F, 50000, 8000, SAVE   }, /* Viper V4 Pro Wireless */
    {0x00C0, 0x1F, 35000, 1000, DUAL   }, /* Viper V3 Pro USB */
    {0x00C1, 0x1F, 35000, 8000, SAVE   }, /* Viper V3 Pro Wireless */
    {0x00DE, 0x1F, 35000, 1000, DUAL   }, /* Viper V3 Pro SE USB */
    {0x00DF, 0x1F, 35000, 1000, DUAL   }, /* Viper V3 Pro SE Wireless */
    {0x00B8, 0x1F, 30000, 1000, DUAL   }, /* Viper V3 HyperSpeed */
    {0x00A5, 0x1F, 30000, 1000, DUAL   }, /* Viper V2 Pro USB */
    {0x00A6, 0x1F, 30000, 1000, DUAL   }, /* Viper V2 Pro Wireless */
    {0x009E, 0x1F, 30000, 1000, PAIR   }, /* Viper Mini SE USB */
    {0x009F, 0x1F, 30000, 8000, SAVE   }, /* Viper Mini SE Wireless */
    {0x0091, 0x1F, 20000, 8000, FF_PAIR}, /* Viper 8KHz */
    {0x008A, 0x1F,  8500, 1000, LEGACY }, /* Viper Mini */
    {0x007A, 0x1F, 20000, 1000, LEGACY }, /* Viper Ultimate USB */
    {0x007B, 0x1F, 20000, 1000, LEGACY }, /* Viper Ultimate Wireless */
    {0x0078, 0x1F, 16000, 1000, LEGACY }, /* Viper */
    {0x00BE, 0x1F, 45000, 8000, PAIR   }, /* DeathAdder V4 Pro USB */
    {0x00BF, 0x1F, 45000, 8000, SAVE   }, /* DeathAdder V4 Pro Wireless */
    {0x00B2, 0x1F, 30000, 8000, PAIR   }, /* DeathAdder V3 */
    {0x00B6, 0x1F, 30000, 1000, DUAL   }, /* DeathAdder V3 Pro USB */
    {0x00B7, 0x1F, 30000, 1000, DUAL   }, /* DeathAdder V3 Pro Wireless */
    {0x00C2, 0x1F, 30000, 1000, DUAL   }, /* DeathAdder V3 Pro USB (Alt) */
    {0x00C3, 0x1F, 30000, 8000, FF_SAVE}, /* DeathAdder V3 Pro Wireless (Alt) */
    {0x00C4, 0x1F, 26000, 1000, DUAL   }, /* DeathAdder V3 HyperSpeed USB */
    {0x00C5, 0x1F, 26000, 1000, DUAL   }, /* DeathAdder V3 HyperSpeed */
    {0x0084, 0x1F, 20000, 1000, LEGACY }, /* DeathAdder V2 */
    {0x007C, 0x1F, 20000, 1000, LEGACY }, /* DeathAdder V2 Pro USB */
    {0x007D, 0x1F, 20000, 1000, LEGACY }, /* DeathAdder V2 Pro Wireless */
    {0x008C, 0x1F,  8500, 1000, LEGACY }, /* DeathAdder V2 Mini */
    {0x00A1, 0x1F,  6400, 1000, DUAL   }, /* DeathAdder V2 Lite */
    {0x009C, 0x1F, 14000, 1000, DUAL   }, /* DeathAdder V2 X HyperSpeed */
    {0x0098, 0x1F,  6400, 1000, LEGACY }, /* DeathAdder Essential (2021) */
    {0x006E, 0x3F,  6400, 1000, LEGACY }, /* DeathAdder Essential */
    {0x0071, 0x3F,  6400, 1000, LEGACY }, /* DeathAdder Essential White */
    {0x005C, 0x3F, 16000, 1000, LEGACY }, /* DeathAdder Elite */
    {0x00E2, 0x1F, 50000, 8000, SINGLE }, /* Basilisk V4 Pro cable */
    {0x00E3, 0x1F, 50000, 8000, PAIR   }, /* Basilisk V4 Pro dongle */
    {0x0099, 0x1F, 26000, 1000, DUAL   }, /* Basilisk V3 */
    {0x00CB, 0x1F, 35000, 1000, DUAL   }, /* Basilisk V3 35K */
    {0x00AA, 0x1F, 30000, 1000, DUAL   }, /* Basilisk V3 Pro USB */
    {0x00AB, 0x1F, 30000, 1000, DUAL   }, /* Basilisk V3 Pro Wireless */
    {0x00CC, 0x1F, 35000, 1000, DUAL   }, /* Basilisk V3 Pro 35K USB */
    {0x00CD, 0x1F, 35000, 1000, DUAL   }, /* Basilisk V3 Pro 35K Wireless */
    {0x00D6, 0x1F, 35000, 1000, DUAL   }, /* Basilisk V3 Pro 35K Phantom USB */
    {0x00D7, 0x1F, 35000, 1000, DUAL   }, /* Basilisk V3 Pro 35K Phantom */
    {0x00B9, 0x1F, 18000, 1000, DUAL   }, /* Basilisk V3 X HyperSpeed */
    {0x00D3, 0x1F, 18000, 1000, DUAL   }, /* Basilisk Mobile USB */
    {0x00D4, 0x1F, 18000, 1000, DUAL   }, /* Basilisk Mobile Wireless */
    {0x0085, 0x1F, 20000, 1000, DUAL   }, /* Basilisk V2 */
    {0x0086, 0x1F, 20000, 1000, LEGACY }, /* Basilisk Ultimate USB */
    {0x0088, 0x1F, 20000, 1000, LEGACY }, /* Basilisk Ultimate Wireless */
    {0x0083, 0x1F, 16000, 1000, LEGACY }, /* Basilisk X HyperSpeed */
    {0x0064, 0x3F, 16000, 1000, LEGACY }, /* Basilisk */
    {0x0065, 0x3F,  6400, 1000, LEGACY }, /* Basilisk Essential */
    {0x00A3, 0x1F,  8500, 1000, LEGACY }, /* Cobra */
    {0x00AF, 0x1F, 30000, 1000, DUAL   }, /* Cobra Pro USB */
    {0x00B0, 0x1F, 30000, 1000, DUAL   }, /* Cobra Pro Wireless */
    {0x00DA, 0x1F, 26000, 1000, DUAL   }, /* Cobra HyperSpeed USB */
    {0x00DB, 0x1F, 26000, 1000, DUAL   }, /* Cobra HyperSpeed */
    {0x00A7, 0x1F, 30000, 1000, DUAL   }, /* Naga V2 Pro USB */
    {0x00A8, 0x1F, 30000, 1000, DUAL   }, /* Naga V2 Pro Wireless */
    {0x00B4, 0x1F, 30000, 1000, DUAL   }, /* Naga V2 HyperSpeed */
    {0x008F, 0x1F, 20000, 1000, DUAL   }, /* Naga Pro USB */
    {0x0090, 0x1F, 20000, 1000, DUAL   }, /* Naga Pro Wireless */
    {0x0096, 0x1F, 18000, 1000, DUAL   }, /* Naga X */
    {0x008D, 0x1F, 20000, 1000, DUAL   }, /* Naga Left-Handed (2020) */
    {0x0067, 0x3F, 16000, 1000, LEGACY }, /* Naga Trinity */
    {0x0094, 0x1F, 18000, 1000, DUAL   }, /* Orochi V2 Wireless */
    {0x0095, 0x1F, 18000,  125, BT125  }, /* Orochi V2 Bluetooth */
    {0x00E0, 0x1F, 18000, 1000, DUAL   }, /* Orochi V2 (2026) Wireless */
    {0x0080, 0x1F, 16000, 1000, DUAL   }, /* Pro Click USB */
    {0x0077, 0x1F, 16000, 1000, DUAL   }, /* Pro Click Wireless */
    {0x009A, 0x1F, 12000, 1000, DUAL   }, /* Pro Click Mini */
    {0x00D0, 0x1F, 30000, 1000, DUAL   }, /* Pro Click V2 USB */
    {0x00D1, 0x1F, 30000, 1000, DUAL   }, /* Pro Click V2 Wireless */
    {0x00C7, 0x1F, 30000, 1000, DUAL   }, /* Pro Click V2 Vertical USB */
    {0x00C8, 0x1F, 30000, 1000, DUAL   }, /* Pro Click V2 Vertical */
    {0x00B3, 0x1F, 35000, 8000, FF_SAVE}, /* HyperPolling Wireless Dongle */
    {0x00F1, 0x1F, 50000, 8000, SINGLE }, /* Dock V2 Pro, peer checked */
    {0x00E7, 0x1F, 50000, 1000, LEGACY }, /* Naga V3 Pro cable */
    {0x00E8, 0x1F, 50000, 1000, LEGACY }, /* Naga V3 Pro receiver */
    {0x00EA, 0x1F, 33000, 1000, LEGACY }, /* Basilisk V4 HS profile, not 85 */
    {0x00EB, 0x1F, 33000, 1000, SINGLE }, /* Basilisk V4 HS cable */
    {0x00A4, 0x1F, 35000, 8000, SAVE   }, /* Mouse Dock Pro */
    {0x006C, 0x3F, 16000, 1000, LEGACY }, /* Mamba Elite */
    {0x0073, 0x3F, 16000, 1000, LEGACY }, /* Mamba Wireless USB */
    {0x0072, 0x3F, 16000, 1000, LEGACY }, /* Mamba Wireless */
    {0x0070, 0x3F, 16000, 1000, LEGACY }, /* Lancehead Wireless USB */
    {0x006F, 0x3F, 16000, 1000, LEGACY }, /* Lancehead Wireless */
    {0x0062, 0x3F,  7200, 1000, LEGACY }, /* Atheris */
    {0x006B, 0x3F,  7200, 1000, LEGACY }, /* Abyssus Essential */
};
static const Profile *model;
static BYTE packet[REPORT_BYTES], stages[38];
static int loseCode=16;
static int live, saved, endpoint, writes, bad, failures, steps, fault, requests;
#define CHECK(x) do { if (!(x)) { \
    printf("FAIL PID=%04X line=%d %s endpoint=%d live=%d writes=%d bad=%d\n", \
           activePid, __LINE__, #x, endpoint, live, writes, bad); failures++; return; \
} } while (0)

static BYTE checksum(const BYTE *p) {
    BYTE v=0;
    for (int i=88; i>=3; --i) v ^= p[i];
    return v;
}
static BOOLEAN WINAPI sendFake(HANDLE h, void *buf, ULONG n) {
    requests++;
    if (h!=active || n!=sizeof packet) { bad++; return FALSE; }
    memcpy(packet,buf,n);
    if (!(packet[8]&128)) writes++;
    if (packet[89]!=checksum(packet)) { bad++; return FALSE; }
    return TRUE;
}
static BOOLEAN WINAPI replyFake(HANDLE h, void *buf, ULONG n) {
    BYTE *p=buf;
    int sel=packet[9], len=packet[6], tx=packet[2], code=packet[10];
    enum Kind k=model->kind;
    int secondTx=(k==FF_PAIR || k==FF_SAVE) ? 0xff : model->tx;
    if (h!=active || n!=sizeof packet) goto invalid;
    memcpy(p,packet,n); p[1]=2;
    if (p[7]==4 && tx==model->tx) {
        if (p[8]==0x86 && len==80 && sel==1) memcpy(p+9,stages,38);
        else if (p[8]==6 && len==80 && sel==1) memcpy(stages,p+9,38);
        else if (p[8]==0x80 && len==1) p[9]=stages[1];
        else if (p[8]==0 && len==1 && sel>=1 && sel<=stages[2]) stages[1]=(BYTE)sel;
        else goto invalid;
    } else if (!p[7] && k!=BT125) {
        switch(p[8]) {
        case 0xbf:
            if (model->pid!=0xf1 || len!=80 || tx!=0x1f) goto invalid;
            p[9]=2; p[10]=1; p[11]=0; p[12]=0xe8;
            p[13]=0; p[14]=p[15]=255;
            if (fault==6) p[6]=4;
            if (fault==7) p[13]=1;
            if (fault==8) p[12]=0xa8;
            if (fault==9 || (fault==10 && writes)) p[12]=0xe3;
            if (fault==11) p[10]=0;
            if (fault==12) p[9]=3;
            if (fault==13) { p[10]=0; p[13]=1; p[14]=0; p[15]=0xe3; }
            if (fault==14 && writes) p[12]=0xe3;
            break;
        case 0x8e:
        case 0x0e:
            if (model->pid!=0xea || tx!=0x1f || len!=2 || sel!=1) goto invalid;
            if (p[8]==0x8e) {
                if (code) goto invalid;
                p[10]=(BYTE)(1000/endpoint);
                if (fault==6) p[6]=1;
                if (fault==7) p[9]=0;
                if (fault==8) p[10]=4;
                if (fault==9 && writes) p[10]=1;
            } else {
                if (code!=1 && code!=2 && code!=8) goto invalid;
                endpoint=1000/code;
                if (fault==1) return FALSE;
            }
            break;
        case 0x85:
            if (model->pid==0xea) goto invalid;
            if (model->pid==0xe7 && fault==6) { p[1]=5; break; }
            if (model->pid==0xe7 && fault==7) { p[1]=4; break; }
            if (model->hz>1000) goto invalid; /* no V2-only fallback */
            if (len!=1 || tx!=model->tx) goto invalid;
            if (k==LEGACY || k==DUAL) p[9]=(BYTE)(1000/endpoint);
            else p[1]=5;
            break;
        case 5:
            if (len!=1 || tx!=model->tx || (k!=LEGACY && k!=DUAL) ||
                (sel!=1 && sel!=2 && sel!=4 && sel!=8)) goto invalid;
            endpoint=1000/sel;
            break;
        case 0xc0:
            if (sel>1 || (len!=1 && len!=2)) goto invalid;
            if (model->pid==0xea || model->pid==0xe8 || model->pid==0xe7) goto invalid;
            if (k==LEGACY) { p[1]=5; break; }
            if ((model->pid==0xeb || model->pid==0xe7 || model->pid==0xf1) &&
                (len!=2 || sel || code)) goto invalid;
            if ((model->pid==0xe2 || model->pid==0xe3) && (len!=1 || sel!=0)) goto invalid;
            if (fault==4) { p[9]=1; p[10]=8; break; }
            if (fault==5) { p[1]=5; break; }
            if (!sel && tx!=model->tx) goto invalid;
            if (sel && k==FF_SAVE && tx!=secondTx) { p[10]=(BYTE)live; break; }
            if (sel && fault==2) { p[1]=5; break; }
            if (sel && fault==3) { p[1]=4; break; }
            p[10]=(BYTE)(sel?saved:live);
            break;
        case 0x40:
            if (len!=2 || sel>1 || !code || code>64 || (code&(code-1)) || k==LEGACY)
                goto invalid;
            if (tx!=(sel?secondTx:model->tx)) goto invalid;
            if (fault==15 && model->pid==0xf1) { p[1]=1; break; }
            if (sel) {
                if (model->pid==0x00E5 || model->pid==0x00E6) {
                    if (live!=code) { saved=code; live=code; endpoint=8000/code; }
                    if (fault==1 && code==loseCode) return FALSE;
                    break;
                }
                saved=code;
                if (k!=DUAL && live==saved) endpoint=8000/code;
                if (fault==1 && code==loseCode) return FALSE; /* lost ACK after SET */
            } else {
                live=code;
                if (k==SINGLE) {
                    endpoint=8000/live;
                    if ((fault==1 && code==loseCode) || fault==14) return FALSE;
                }
            }
            break;
        default: goto invalid;
        }
    } else goto invalid;
    p[89]=checksum(p);
    return TRUE;
invalid:
    bad++;
    return FALSE;
}
static void setup(const Profile *f) {
    static const BYTE initial[38]={1,1,2,1,3,32,3,32,0,0,2,6,64,6,64,0,0};
    model=f; activePid=f->pid; activeTx=f->tx; activeDev=findKnownRazerDevice(activePid);
    live=saved=8; endpoint=f->kind==BT125?125:1000;
    writes=bad=fault=requests=0;
    memcpy(stages,initial,sizeof stages);
}
static void runProfile(const Profile *f) {
    static const int rates[]={500,250,125,1000,2000,4000,8000,1000};
    BYTE old[38], goal[38];
    int rate,stage,w;
    setup(f);
    CHECK(activeDev && activeDev->maxPollingHz==f->hz && activeDev->maxDpi==f->dpi &&
          activeDev->defaultTx==f->tx);
    CHECK((f->hz>1000)==devHasCap(activeDev,DEV_HYPERPOLLING));
    if (f->hz>1000) CHECK(activeDev->pollingProto==POLL_V2_ONLY);
    CHECK(readSetting(0,&rate) && rate==endpoint);
    CHECK(!writeSetting(0,333) && !writeSetting(0,f->hz*2) && !writes);
    if (f->kind==BT125) {
        CHECK(!writeSetting(0,125) && !requests);
        return;
    }
    for (unsigned i=0;i<sizeof rates/sizeof *rates;i++) {
        PollingState baseline;
        if (rates[i]>f->hz || rates[i]==endpoint) continue;
        if (rates[i]==250 && (f->pid==0xea || f->pid==0xe7 || f->pid==0xe8)) {
            w=writes;
            CHECK(!writeSetting(0,250) && writes==w);
            continue;
        }
        CHECK(readPollingState(&baseline) && baseline.rate==endpoint);
        w=writes;
        CHECK(writePollingChecked(rates[i],&baseline));
        CHECK(readSetting(0,&rate) && rate==rates[i] && endpoint==rate && !bad);
        CHECK(writes-w==((f->kind<=SINGLE || f->pid==0x00E5 || f->pid==0x00E6)?1:2));
        CHECK(writeSetting(0,rate) && writes-w==((f->kind<=SINGLE || f->pid==0x00E5 || f->pid==0x00E6)?1:2));
        steps++;
    }
    if (f->pid==0xf1) {
        BYTE args[4]={1,16,0,0},out[80];
        int before=requests;
        PollingState prev;
        CHECK(devHasCap(activeDev,DEV_POLL_ONLY) && !devHasCap(activeDev,DEV_SPI_ALLOW));
        CHECK(!command(4,6,args,4,out) && !command(0x0b,0x86,args,4,out));
        CHECK(!command(0,0x40,args,2,out) && !command(0,0x0e,args,2,out));
        args[0]=0; args[1]=1;
        CHECK(!command(0,0x40,args,2,out));
        CHECK(before==requests);
        for (int n=6;n<=12;n++) {
            if (n==9 || n==10) continue;
            setup(f); fault=n; CHECK(!writeSetting(0,500) && !writes && !bad);
        }
        setup(f); CHECK(readPollingState(&prev) && prev.pairedPid==0xe8);
        fault=9; CHECK(!writePollingChecked(500,&prev) && !writes);
        setup(f); fault=10; CHECK(!writeSetting(0,500) && writes==1 && !bad);
        setup(f); fault=14; CHECK(!writeSetting(0,500) && writes==1 && !bad);
        setup(f); fault=13; CHECK(writeSetting(0,8000) && writes==1 && endpoint==8000 && !bad);
        setup(f); fault=15; CHECK(!writeSetting(0,500) && writes==1 && endpoint==1000 && !bad);
        setup(f); CHECK(!setDockRateForPeer(0xe3,16) && !writes && !bad);
        CHECK(!setDockRateForPeer(0xe8,0x110) && !writes && !bad);
        return;
    }
    if (f->pid==0xea || f->pid==0xeb || f->pid==0xe7 || f->pid==0xe8) {
        BYTE args[4]={1,7,0x42,0x55},out[80];
        int before=requests;
        CHECK(!devHasCap(activeDev,DEV_POLL_ONLY) && !devHasCap(activeDev,DEV_SPI_ALLOW));
        CHECK(!command(0x0b,0x86,args,4,out) && before==requests);
        if (f->pid==0xea) {
            for (int n=6;n<=8;n++) { setup(f); fault=n; CHECK(!writeSetting(0,500) && !writes && !bad); }
            setup(f); fault=9; CHECK(!writeSetting(0,500) && writes==1 && !bad);
            setup(f); fault=1; CHECK(writeSetting(0,500) && endpoint==500 && writes==1 && !bad);
            setup(f);
        }
        if (f->pid==0xe7) {
            PollingState prev;
            setup(f); CHECK(readPollingState(&prev) && !prev.len);
            fault=6; CHECK(!writePollingChecked(500,&prev) && !writes);
            CHECK(!writeSetting(0,500) && !writes && endpoint==1000 && !bad);
            setup(f); fault=7; CHECK(!writeSetting(0,500) && !writes && !bad);
            setup(f);
        }
    }
    if (f->pid==0xe2 || f->pid==0xe3) {
        BYTE args[4]={1,16,0,0},out[80];
        int before=requests;
        CHECK(devHasCap(activeDev,DEV_POLL_ONLY) && !devHasCap(activeDev,DEV_SPI_ALLOW));
        CHECK(!command(4,6,args,4,out) && !command(0,5,args,1,out));
        CHECK(!command(0x0b,0x86,args,4,out) && !receiverCommand(0,0x40,args,2,out));
        if (f->pid==0xe2) CHECK(!command(0,0x40,args,2,out));
        args[1]=3;
        CHECK(!command(0,0x40,args,2,out) && before==requests);
        for (int sel=0;sel<=2;sel++) for (int code=0;code<256;code++) {
            args[0]=(BYTE)sel; args[1]=(BYTE)code;
            if ((sel==0 || (sel==1 && f->pid==0xe3)) &&
                code>0 && code<=64 && !(code&(code-1))) continue;
            CHECK(!command(0,0x40,args,2,out) && before==requests);
        }
        setup(f); fault=4;
        CHECK(!writeSetting(0,8000) && writes==0);
        return;
    }
    if (f->pid==0xc3) {
        setup(f); fault=5;
        CHECK(!writeSetting(0,500) && writes==0 && !bad);
        setup(f);
    }
    CHECK(readStages(old));
    memcpy(goal,old,38); w=writes;
    goal[4]=(BYTE)((f->dpi+1)>>8); goal[5]=(BYTE)(f->dpi+1);
    CHECK(!writeStages(old,goal) && writes==w);
    goal[4]=(BYTE)(f->dpi>>8); goal[5]=(BYTE)f->dpi;
    CHECK(writeStages(old,goal) && !memcmp(stages,goal,38) && writes==w+1);
    CHECK(!writeStages(old,goal) && !writeActiveStage(3) && writes==w+1);
    CHECK(writeActiveStage(2) && readActiveStage(&stage) && stage==2 && writes==w+2 && !bad);
}
static void faults(const Profile *f) {
    setup(f); fault=1;
    CHECK(!writeSetting(0,500) && endpoint==1000 && live==8 && saved==8 && writes==((f->pid==0x00E5 || f->pid==0x00E6)?2:4) && !bad);
    if (f->kind==FF_SAVE) {
        setup(f); fault=2;
        CHECK(!writeSetting(0,500) && !writeSetting(0,1000) && !writes);
        setup(f); fault=3;
        CHECK(!writeSetting(0,500) && !writes);
    }
}
static void denied(void) {
    BYTE a[2]={1,3},out[80];
    static const Profile unknown={0xfefe,0x1f,35000,1000,LEGACY};
    setup(&unknown);
    CHECK(!activeDev && !writeSetting(0,500) && !writeActiveStage(1) && !writeStages(stages,stages));
    CHECK(!command(0,5,a,1,out) && !requests);
    activePid=0x0091; activeDev=findKnownRazerDevice(activePid);
    CHECK(!receiverCommand(0,0x40,a,2,out) && !requests);
    a[1]=16;
    CHECK(!receiverCommand(0,0x40,a,1,out) && !receiverCommand(0,0xc0,a,2,out) && !requests);
    a[0]=0;
    CHECK(!receiverCommand(0,0x40,a,2,out) && !requests);
    activePid=0x009e; activeDev=findKnownRazerDevice(activePid); a[0]=1;
    CHECK(!receiverCommand(0,0x40,a,2,out) && !requests);
}
static void highMatrix(void);
int main(void) {
    int count=0,passed=0;
    knownRazerDevices(&count);
    if (count!=(int)(sizeof profiles/sizeof *profiles)) return 2;
    active=(HANDLE)(ULONG_PTR)1; api.set=sendFake; api.get=replyFake;
    for (int i=0;i<count;i++) {
        const Profile *f=profiles+i;
        int before=failures;
        for (int j=0;j<i;j++) if (profiles[j].pid==f->pid) return 3;
        runProfile(f);
        if (f->kind>=PAIR && f->kind<=FF_SAVE) faults(f);
        if (before==failures) { passed++; printf("PASS PID=%04X cap=%d\n",f->pid,f->hz); }
    }
    denied();
    highMatrix();
    printf("PID matrix: %d/%d profiles, %d rate transitions, %d failures (simulated HID)\n",
           passed,count,steps,failures);
    return failures!=0;
}

static int normal, restored, deniedHigh, wired;
static void cross(const Profile *f, int from, int to, int lose) {
    PollingState prev,now;
    setup(f);
    live=saved=8000/from;
    endpoint=from;
    CHECK(readPollingState(&prev) && prev.rate==from && prev.len==((f->pid==0xe2 || f->pid==0xe3)?1:2));
    loseCode=8000/to;
    fault=lose;
    int result=writePollingChecked(to,&prev);
    int expected=lose?from:to;
    CHECK(result==!lose && !bad && writes==(lose?2:1)*((f->kind==SINGLE || f->pid==0x00E5 || f->pid==0x00E6)?1:2));
    CHECK(readPollingState(&now) && now.rate==expected && endpoint==expected);
    CHECK(live==8000/expected && (f->kind==SINGLE || saved==live) && (!prev.stored || now.stored==expected));
    if (lose) restored++; else normal++;
    if (f->pid==0x91 || f->pid==0xb2 || f->pid==0xbe || f->pid==0xe5 || f->pid==0xe2) wired++;
}
static void cap(const Profile *f, int target) {
    setup(f);
    CHECK(!writeSetting(0,target) && !writes && !bad);
    deniedHigh++;
}
static void highMatrix(void) {
    const int hz[]={125,250,500,1000,2000,4000,8000};
    for (unsigned i=0;i<sizeof profiles/sizeof *profiles;i++) {
        const Profile *f=profiles+i;
        if (f->hz<2000) {
            for (int j=4;j<7;j++) cap(f,hz[j]);
            continue;
        }
        for (int a=0;a<7;a++) for (int b=0;b<7;b++) {
            if (a==b || (a<4 && b<4)) continue;
            cross(f,hz[a],hz[b],0);
            cross(f,hz[a],hz[b],1);
        }
    }
    printf("high-rate: normal=%d lost-ACK-restored=%d wired-total=%d cap-refused=%d failures=%d\n",
           normal,restored,wired,deniedHigh,failures);
    CHECK(normal==420 && restored==420 && wired==300 && deniedHigh==231);
}
