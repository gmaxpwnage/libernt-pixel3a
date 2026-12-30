/* The display at the ear, in the emulator with the pretended radio and proximity sensor (emu/phone-build-fake.sh). Plays calls and compares the state of
   the display with what it should be. Results: earchk.txt on the log disk. emu/earcheck.sh runs it and holds a finger on the screen. usage: earcheck [real] */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <io.h>
static const GUID Display = { 0x6FE69556, 0x704A, 0x47A0, { 0x8F, 0x24, 0xC2, 0x8D, 0x93, 0x6F, 0xDA, 0x47 } };
static DWORD On = 9, Changes, Bad, Checks; static FILE *Log;
static void Say(const char *F, ...) { va_list A; char B[300]; va_start(A, F); vsprintf(B, F, A); va_end(A); printf("%lu %s\n", GetTickCount(), B); fprintf(Log, "%lu %s\n", GetTickCount(), B); fflush(Log); FlushFileBuffers((HANDLE)_get_osfhandle(_fileno(Log))); }
static LRESULT CALLBACK Proc(HWND W, UINT M, WPARAM w, LPARAM l)
{
    POWERBROADCAST_SETTING *S = (void *)l;
    if (M == WM_POWERBROADCAST && w == PBT_POWERSETTINGCHANGE && IsEqualGUID(&S->PowerSetting, &Display)) { On = *(DWORD *)S->Data; ++Changes; Say("  display %lu", On); }
    return DefWindowProcW(W, M, w, l);
}
static void Pass(DWORD Ms) { DWORD S = GetTickCount(), P; MSG M; while ((P = GetTickCount() - S) < Ms) { MsgWaitForMultipleObjects(0, NULL, FALSE, Ms - P, QS_ALLINPUT); while (PeekMessageW(&M, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&M); } }
static void File(const char *Name, const char *Text) { char P[64]; FILE *F; sprintf(P, "\\phonetest\\%s", Name); F = fopen(P, "w"); if (F) { fputs(Text, F); fclose(F); } }
static void Step(const char *What, DWORD Ms, DWORD WantOn, DWORD WantChanges)
{
    DWORD Before = Changes; const char *W = What;
    if (!strncmp(W, "near", 4)) File("near", "x"); else if (!strncmp(W, "far", 3)) DeleteFileA("\\phonetest\\near");
    else if (!strncmp(W, "ring", 4)) File("ring", "15550101234"); else if (!strncmp(W, "answer", 6)) File("answer", "x"); else if (!strncmp(W, "hang", 4)) File("hang", "x");
    else if (!strncmp(W, "text", 4)) File("sms", "+15550101234 hello"); else if (!strncmp(W, "wake", 4)) SetThreadExecutionState(ES_DISPLAY_REQUIRED);
    Say("%s", What); Pass(Ms); ++Checks;
    if (On != WantOn || Changes - Before != WantChanges) { ++Bad; Say("  WRONG: display %lu after %lu changes, should be %lu after %lu", On, Changes - Before, WantOn, WantChanges); }
}
/* With the real reader and the emulator's tablet as the sensor: earcheck.sh presses its button when it reads PRESS, and lifts it 5 s later */
static void Real(void)
{
    DWORD Before, S; int Round;
    Step("ring", 1500, 1, 0); Step("answer", 1500, 1, 0);
    for (Round = 0; Round < 3; ++Round)
    {
        Before = Changes; Say("PRESS %d", Round);
        for (S = GetTickCount(); GetTickCount() - S < 12000 && Changes - Before < 2;) Pass(50);
        Pass(700); ++Checks; if (Changes - Before != 2 || !On) { ++Bad; Say("  WRONG: display %lu after %lu changes", On, Changes - Before); }
    }
    Say("PRESS 3"); for (S = GetTickCount(); GetTickCount() - S < 8000 && On;) Pass(50);
    Step("hang up at the ear", 1000, 0, 0); Step("the button goes up", 6000, 1, 1);
    Say("DONE: %lu checks, %lu wrong", Checks, Bad);
}
int main(int Count, char **Arguments)
{
    WNDCLASSW C = { 0 }; HWND W; char P[] = "D:\\logdisk.txt", B[200]; FILE *F;
    for (; P[0] <= 'Z' && GetFileAttributesA(P) == INVALID_FILE_ATTRIBUTES; ++P[0]) ;
    strcpy(P + 3, "earchk.txt"); Log = fopen(P, "w"); if (!Log) return 1;
    CreateDirectoryW(L"\\phonetest", NULL); DeleteFileA("\\phonetest\\near"); DeleteFileA("\\phonetest\\sensor.txt");
    system("sc start PhoneSvc");
    C.lpfnWndProc = Proc; C.lpszClassName = L"earcheck"; RegisterClassW(&C); W = CreateWindowW(L"earcheck", L"", 0, 0, 0, 1, 1, NULL, NULL, NULL, NULL);
    RegisterPowerSettingNotification(W, &Display, DEVICE_NOTIFY_WINDOW_HANDLE); Pass(4000); Say("start, display %lu", On); if (Count > 1) { Real(); return 0; }
    Step("near without a call", 1500, 1, 0); Step("far", 800, 1, 0);
    Step("ring", 1500, 1, 0); Step("near while it rings", 1500, 1, 0); Step("far", 800, 1, 0);
    Step("answer", 1500, 1, 0); Step("near", 1500, 0, 1); Step("text at the ear", 2500, 0, 0); Step("far", 1500, 1, 1);
    DeleteFileA("\\phonetest\\near"); Step("near", 1500, 0, 1);
    Say("far for 60 ms"); DeleteFileA("\\phonetest\\near"); Pass(60); Step("near again", 1500, 0, 0);
    Step("hang up at the ear", 2000, 0, 0); Step("far", 1500, 1, 1); Step("near after the call", 1500, 1, 0); Step("far", 800, 1, 0);
    Step("ring", 1000, 1, 0); Step("near", 800, 1, 0); Step("answer at the ear", 1800, 0, 1); Step("wake by hand", 1500, 1, 1); Step("far", 1500, 1, 0); Step("near", 1500, 0, 1); Step("far", 1500, 1, 1);
    Say("TOUCH"); Pass(6000); Step("near with a finger on the screen, which then leaves", 9000, 0, 1); Step("far", 1500, 1, 1); Step("hang up", 1500, 1, 0);
    if ((F = fopen("\\phonetest\\sensor.txt", "r"))) { while (fgets(B, sizeof(B), F)) { B[strcspn(B, "\r\n")] = 0; Say("%s", B); } fclose(F); }
    Say("DONE: %lu checks, %lu wrong", Checks, Bad); return 0;
}
