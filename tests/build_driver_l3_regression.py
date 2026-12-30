# Viper V4 Pro integration: upstream co-authors Qiye-Theideamaker & loannes | https://github.com/Qiye-Theideamaker/ViperV4Pro-OpenConfig | Non-commercial; see LICENSE.
"""Generate and compile native Windows L3 driver regression harness (probe_l3_reg.exe)."""
import shutil, subprocess, sys
from pathlib import Path

def main():
    drv_src = Path(sys.argv[1])
    out_exe = Path(sys.argv[2])
    work = out_exe.parent / "_l3_reg_src"
    work.mkdir(parents=True, exist_ok=False)  # require an isolated fresh output directory
    for f in drv_src.iterdir():
        if f.suffix in (".h", ".c"):
            (work / f.name).write_bytes(f.read_bytes())

    def edit(name, pairs):
        p = work / name
        s = p.read_text(encoding="utf-8")
        for a, b in pairs:
            assert s.count(a) == 1, f"{name}: anchor not unique/found: {a[:60]}"
            s = s.replace(a, b, 1)
        p.write_text(s, encoding="utf-8")

    edit("main.c", [
        ("static int refreshFs", r"""
static int mockStatus = 0;
static int mockWriteOk = 1;
static int mockReadOk = 1;
static int mockResetOk = 1;
static int mockSetting2Ok = 1;
static int mockSetting2Val = 4;
static int mockLastResetFault = -1;
static int mockReadCalls = 0;
static FrameSyncInfo mockFs;

static int mockReadFs(FrameSyncInfo *p) { mockReadCalls++; if (!mockReadOk) return 0; *p = mockFs; return 1; }
static int mockWriteFs(int m, int mrg, int sp, int rst) {
    (void)m; (void)mrg; (void)sp;
    mockLastResetFault = rst;
    return mockWriteOk;
}
static int mockResetFs(void) { return mockResetOk; }
static int mockLastStatus(void) { return mockStatus; }
static int mockReadSetting(int k, int *v) {
    if (k == 2) { if (!mockSetting2Ok) return 0; *v = mockSetting2Val; return 1; }
    return readSetting(k, v);
}
#define readFrameSync mockReadFs
#define writeFrameSyncConfig mockWriteFs
#define resetFrameSyncTelemetry mockResetFs
#define lastCommandStatus mockLastStatus
#define readSetting mockReadSetting
static int refreshFs"""),
    ])

    edit("window.c", [
        ("if (!testCompatibility()) return 39;", r"""
        FILE *fp = fopen("l3_reg.log", "w");
        if (!fp) return 90;
        #define CHK(cond, msg) do { if (!(cond)) { fprintf(fp, "FAIL: %s\n", msg); fclose(fp); return 91; } else { fprintf(fp, "PASS: %s\n", msg); } } while (0)

        /* 1. DRV-P1-01: handleControl(604) must NOT set job.fsResetFault=1 on live FS_APPLY */
        offline = 0; online = 1; state.fwOK = 1; state.spiAllowed = 1; state.hook = 1;
        state.valid[2] = 1; state.value[2] = 4;
        memset(&state.fs, 0, sizeof state.fs);
        state.fs.supported = 1; state.fs.targetMargin = 18; state.fs.pSpan = 6; state.fs.ftUs = 50;
        renderFrameSync();
        choose(601, 1); integerText(602, 20); integerText(603, 8);
        /* Intercept begin(): test directly via job fields by forcing offline=0? Wait: begin() spawns thread.
           Instead check via static code + real perform() by capturing mockLastResetFault! */
        mockFs = state.fs; mockFs.flags = FS_FLAG_ENABLE; mockFs.targetMargin = 20; mockFs.pSpan = 8;
        mockWriteOk = 1; mockReadOk = 1; mockStatus = 0; mockLastResetFault = -1;
        handleControl(604, BN_CLICKED);
        while (busy) { MSG m; if (GetMessageW(&m, NULL, 0, 0)) { TranslateMessage(&m); DispatchMessageW(&m); } }
        CHK(mockLastResetFault == 0, "DRV-P1-01 handleControl(604) sends fsResetFault=0");

        /* 2. DRV-P1-02: positive transient status (1=BUSY, 4=TIMEOUT) sets uncertain=1; status=5 leaves uncertain=0 */
        memset(&state.fs, 0, sizeof state.fs);
        mockReadOk = 0; mockStatus = 1;
        { Snapshot ds; memset(&ds, 0, sizeof ds); ds.spiAllowed = 1; ds.hook = 1;
          CHK(!refreshFs(&ds.fs), "actual refreshFs reports read failure");
          CHK(ds.fs.uncertain == 1, "DRV-P1-02 BUSY (status=1) sets fs.uncertain=1"); }
        mockStatus = 4;
        { Snapshot ds; memset(&ds, 0, sizeof ds); ds.spiAllowed = 1; ds.hook = 1;
          CHK(!refreshFs(&ds.fs), "actual refreshFs reports read failure");
          CHK(ds.fs.uncertain == 1, "DRV-P1-02 TIMEOUT (status=4) sets fs.uncertain=1"); }
        mockStatus = 5;
        { Snapshot ds; memset(&ds, 0, sizeof ds); ds.spiAllowed = 1; ds.hook = 1;
          CHK(!refreshFs(&ds.fs), "actual refreshFs reports read failure");
          CHK(ds.fs.uncertain == 0, "DRV-P1-02 NOT_SUPPORTED (status=5) keeps fs.uncertain=0"); }

        state.fs.supported = 1; state.fs.uncertain = 0; state.fs.flags = 0;
        /* 3. DRV-P1-03: A rejected or lost write must not resolve the state of a previously supported device */
        memset(&job, 0, sizeof job); job.action = FS_APPLY; job.before = state; job.fsMode = 1; job.fsMargin = 18; job.fsSpan = 6;
        mockWriteOk = 0; mockReadOk = 0; mockStatus = 5;
        perform(NULL);
        CHK(!job.after.fs.supported && job.after.fs.uncertain && frameSyncLocksFps(&job.after.fs), "DRV-P1-03 ambiguous status 5 retains interlock");

        memset(&job, 0, sizeof job); job.action = FS_APPLY; job.before = state; job.fsMode = 1; job.fsMargin = 18; job.fsSpan = 6;
        mockWriteOk = 0; mockReadOk = 1; mockStatus = 1; mockReadCalls = 0;
        mockFs = state.fs; mockFs.flags = 0; mockFs.uncertain = 0;
        perform(NULL);
        CHK(mockReadCalls >= 1 && job.after.fs.uncertain == 0, "DRV-P1-03 transient FS_APPLY failure performs readback & clears uncertain");

        /* 4. DRV-P1-04: Turning FS OFF re-reads setting 2 (value[2]=0) when previously stale -1 */
        memset(&job, 0, sizeof job); job.action = FS_APPLY; job.before = state;
        job.before.fs.flags = FS_FLAG_ENABLE; job.before.value[2] = -1; job.before.valid[2] = 1;
        job.fsMode = 0; job.fsMargin = 18; job.fsSpan = 6;
        mockWriteOk = 1; mockReadOk = 1; mockStatus = 0; mockSetting2Ok = 1; mockSetting2Val = 4;
        mockFs = state.fs; mockFs.flags = 0;
        perform(NULL);
        CHK(job.after.valid[2] == 1 && job.after.value[2] == 4 && canStartFs(&job.after), "DRV-P1-04 FS OFF re-reads setting 2 & unblocks canStartFs()");

        /* 5. DRV-P1-05: FS_REFRESH transitioning supported 0->1 does NOT overwrite live config with 0/18/6 */
        state.fs.supported = 0; state.fs.uncertain = 1; renderFrameSync();
        mockReadOk = 1; mockStatus = 0;
        memset(&mockFs, 0, sizeof mockFs);
        mockFs.supported = 1; mockFs.flags = FS_FLAG_ENABLE; mockFs.targetMargin = 24; mockFs.pSpan = 10; mockFs.ftUs = 50;
        memset(&job, 0, sizeof job); job.before = state; begin(FS_REFRESH);
        while (busy) { MSG m; if (GetMessageW(&m, NULL, 0, 0)) { TranslateMessage(&m); DispatchMessageW(&m); } }
        { int mrg = 0, sp = 0; number(602, 0, 100, &mrg); number(603, 0, 100, &sp);
          CHK(choice(601) == 1 && mrg == 24 && sp == 10, "DRV-P1-05 FS_REFRESH 0->1 shows live device config 1/24/10"); }

        /* 6. DRV-P2-01 & FW-P2-03: unconfirmed copy when !supported&&uncertain; effective clamp shown when targetMargin>ftUs-12 */
        { wchar_t buf[512];
          state.fs.supported = 0; state.fs.uncertain = 1; renderFrameSync();
          GetWindowTextW(ui(600), buf, 512);
          CHK(wcsstr(buf, L"unconfirmed") != NULL || wcsstr(buf, L"未确认") != NULL, "DRV-P2-01 !supported&&uncertain shows unconfirmed copy");
          state.fs.supported = 1; state.fs.uncertain = 0; state.fs.targetMargin = 60; state.fs.ftUs = 50; renderFrameSync();
          GetWindowTextW(ui(607), buf, 512);
          CHK(wcsstr(buf, zh ? L"实际生效提前量：38us（请求 60us，帧周期 50us）" :
                         L"Effective Target: 38us (clamped from 60us by 50us frame period)") != NULL,
              "FW-P2-03 effective/requested/period are 38/60/50 in the right order"); }

        /* 7. DRV-P2-02: failed FS_APPLY preserves user draft 601/602/603 */
        state.fs.supported = 1; state.fs.uncertain = 0; state.fs.flags = 0; state.fs.targetMargin = 18; state.fs.pSpan = 6;
        renderFrameSync();
        choose(601, 2); integerText(602, 27); integerText(603, 12);
        mockWriteOk = 0; mockReadOk = 1; mockStatus = 1; mockFs = state.fs;
        memset(&job, 0, sizeof job); job.before = state; job.fsMode = 2; job.fsMargin = 27; job.fsSpan = 12;
        begin(FS_APPLY);
        while (busy) { MSG m; if (GetMessageW(&m, NULL, 0, 0)) { TranslateMessage(&m); DispatchMessageW(&m); } }
        { int mrg = 0, sp = 0; number(602, 0, 100, &mrg); number(603, 0, 100, &sp);
          CHK(choice(601) == 2 && mrg == 27 && sp == 12, "DRV-P2-02 failed FS_APPLY preserves user draft 2/27/12"); }

        /* 8. DRV-P2-03: restoreSavedDraftIfMatching skips marks[2] while frameSyncLocksFps(&state.fs) */
        state.fs.supported = 1; state.fs.flags = FS_FLAG_ENABLE;
        memset(&savedDraft, 0, sizeof savedDraft);
        savedDraft.active = 1; lstrcpynW(savedDraft.devicePath, selectedPath, (int)(sizeof(savedDraft.devicePath) / sizeof(savedDraft.devicePath[0])));
        savedDraft.keepMarks[2] = 1; savedDraft.keyVal[2] = 1;
        marks[2] = 0;
        restoreSavedDraftIfMatching();
        CHK(marks[2] == 0, "DRV-P2-03 restoreSavedDraftIfMatching skips marks[2] while FS locks FPS");

        /* 9. Preserve guard through same-device readAll even if another command
           returned unsupported, but never copy it to an unrelated device. */
        {
            Snapshot old = state, next = {0};
            old.fs.supported = 1; old.fs.flags = FS_FLAG_ENABLE;
            keepFsGuard(&next, &old, 0);
            CHK(!frameSyncLocksFps(&next.fs), "different device starts with its own state");
            keepFsGuard(&next, &old, 1);
            CHK(next.fs.uncertain && frameSyncLocksFps(&next.fs), "same-device rescan retains interlock");
            next.fs.supported = 1; next.fs.flags = 0; next.fs.uncertain = 0;
            keepFsGuard(&next, &old, 1);
            CHK(!frameSyncLocksFps(&next.fs), "fresh OFF supersedes the previous snapshot");
        }
        /* 9. DRV-P2-01: !supported && uncertain && !canRead must NOT instruct clicking disabled Refresh Telemetry */
        { wchar_t buf[512];
          state.fs.supported = 0; state.fs.uncertain = 1; state.hook = -1; renderFrameSync();
          GetWindowTextW(ui(600), buf, 512);
          CHK(!IsWindowEnabled(ui(606)) && wcsstr(buf, L"Refresh Telemetry") == NULL && wcsstr(buf, L"刷新遥测") == NULL,
              "DRV-P2-01 disabled 606 does not instruct clicking Refresh Telemetry");
          state.hook = 1; }

        /* 10. DRV-P2-02: clicking Apply FS (604) with m>0 clears marks[2] AND resets ui(202) to state.value[2] */
        state.fs.supported = 1; state.fs.uncertain = 0; state.fs.flags = 0;
        state.valid[2] = 1; state.value[2] = 4; offline = 1;
        renderFrameSync();
        choose(202, 0); marks[2] = 1;
        choose(601, 1); integerText(602, 18); integerText(603, 6);
        handleControl(604, BN_CLICKED);
        CHK(marks[2] == 0 && choice(202) == 4, "DRV-P2-02 Apply FS resets discarded ui(202) back to state.value[2]");

        fprintf(fp, "ALL_L3_DRIVER_REGRESSIONS_PASSED\n");
        fclose(fp);
        return 0;
        if (!testCompatibility()) return 39;"""),
    ])

    srcs = [str(work / "main.c"), str(work / "settings.c"), str(work / "transport.c"), str(work / "devices.c")]
    gcc = shutil.which("x86_64-w64-mingw32-gcc") or shutil.which("gcc")
    zig = shutil.which("zig")
    cl = shutil.which("cl")
    if gcc:
        cmd = [gcc, "-Wall", "-Wextra", "-Werror", "-mwindows", "-Os", *srcs, "-luser32", "-lgdi32", "-o", str(out_exe)]
    elif zig:
        cmd = [zig, "cc", "-target", "x86_64-windows-gnu", "-Wall", "-Wextra", "-Werror", "-Os", "-Wl,--subsystem,windows", *srcs, "-luser32", "-lgdi32", "-o", str(out_exe)]
    elif cl:
        obj_dir = str(work / "obj") + "\\"
        (work / "obj").mkdir(exist_ok=True)
        cmd = [cl, "/nologo", "/O2", "/W4", "/WX", "/utf-8", "/D_CRT_SECURE_NO_WARNINGS", f"/Fo{obj_dir}", f"/Fe:{out_exe}", *srcs, "user32.lib", "gdi32.lib", "kernel32.lib", "/link", "/SUBSYSTEM:WINDOWS"]
    else:
        raise FileNotFoundError("No supported C compiler found in PATH (tried x86_64-w64-mingw32-gcc, gcc, zig, cl)")
    subprocess.run(cmd, check=True)
    print(f"BUILT {out_exe} ({out_exe.stat().st_size} B)")

if __name__ == "__main__":
    main()
