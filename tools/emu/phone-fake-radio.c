/* A radio that only pretends, to look at the Phone Service and the Phone app in the emulator.
   Files in \phonetest on the system drive make things happen: sms ("+1555... text"), long (the same, in two parts), part (only the second half), ring (a number), answer, hang */
#include <windows.h>
#include <stdio.h>
#include <wchar.h>
#include <libernt/drivers/cellradio.h>
#include "radio.h"
static CELLRADIO_STATUS St; static ULONG Next, State = 1; static DWORD CallAt, SendAt, ReplyAt; static CELLRADIO_MESSAGE Queue[32]; static ULONG Count; static CHAR Peer[90]; static CHAR LastPeer[90];
static void Note(const char *T) { HANDLE F = CreateFileW(L"\\phonetest\\log.txt", FILE_APPEND_DATA, 7, NULL, OPEN_ALWAYS, 0, NULL); DWORD B; WriteFile(F, T, (DWORD)strlen(T), &B, NULL); CloseHandle(F); }
static BOOL Take(PCWSTR Name, char *Text, DWORD Size)
{
    WCHAR P[64]; DWORD B = 0; HANDLE F; swprintf(P, 64, L"\\phonetest\\%ls", Name);
    F = CreateFileW(P, GENERIC_READ | DELETE, 0, NULL, OPEN_EXISTING, FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (F == INVALID_HANDLE_VALUE) return FALSE;
    ReadFile(F, Text, Size - 1, &B, NULL); Text[B] = 0; CloseHandle(F);
    while (B && (Text[B - 1] == '\r' || Text[B - 1] == '\n' || Text[B - 1] == ' ')) Text[--B] = 0;
    return TRUE;
}
static UCHAR Bcd(int v) { return (UCHAR)((v % 10) << 4 | v / 10); }
static void Deliver(const char *From, const char *Text, int Part, int Parts)
{
    CELLRADIO_MESSAGE *M = &Queue[Count]; UCHAR *p = M->Pdu; SYSTEMTIME t; int n = 0, i, d = 0, L = (int)strlen(Text); const char *f = From + (*From == '+');
    if (Count == 32) return; GetSystemTime(&t);
    p[n++] = Parts > 1 ? 0x44 : 0x04; d = (int)strlen(f); p[n++] = (UCHAR)d; p[n++] = 0x91;
    for (i = 0; i < d; i += 2) p[n++] = (UCHAR)((i + 1 < d ? f[i + 1] - '0' : 15) << 4 | (f[i] - '0'));
    p[n++] = 0; p[n++] = 8; p[n++] = Bcd(t.wYear % 100); p[n++] = Bcd(t.wMonth); p[n++] = Bcd(t.wDay); p[n++] = Bcd(t.wHour); p[n++] = Bcd(t.wMinute); p[n++] = Bcd(t.wSecond); p[n++] = 0;
    p[n++] = (UCHAR)(L * 2 + (Parts > 1 ? 6 : 0));
    if (Parts > 1) { p[n++] = 5; p[n++] = 0; p[n++] = 3; p[n++] = 77; p[n++] = (UCHAR)Parts; p[n++] = (UCHAR)Part; }
    for (i = 0; i < L; ++i) { p[n++] = 0; p[n++] = Text[i]; }
    M->Length = (UCHAR)n; ++Count; ++State;
}
static void Split(char *T, char **Text) { char *s = strchr(T, ' '); *Text = s ? s + 1 : (char *)""; if (s) *s = 0; }
static void Tick2(void)
{
    DWORD t = GetTickCount(); char B[400], *X; UCHAR Before = St.Calls[0].State;
    strcpy(St.Operator, "T-Mobile"); St.Radio = 8; St.Registration = 1; St.Sim = 2; St.SignalPower = -95; St.VoiceReady = St.MessagesReady = 1;
    if (Take(L"sms", B, 200)) { Split(B, &X); X[60] = strlen(X) > 60 ? 0 : X[60]; Deliver(B, X, 1, 1); }
    if (Take(L"long", B, 200)) { Split(B, &X); Deliver(B, "second half", 2, 2); Deliver(B, "First half and the ", 1, 2); }
    if (Take(L"part", B, 200)) { Split(B, &X); Deliver(B, "only half", 2, 2); }
    if (Take(L"ring", B, 80) && !St.Calls[0].State) { St.Calls[0].Id = 1; St.Calls[0].State = 2; St.Calls[0].Incoming = 1; strcpy(St.Calls[0].Number, B); }
    if (Take(L"answer", B, 80) && St.Calls[0].State == 2) St.Calls[0].State = 3;
    if (Take(L"hang", B, 80)) ZeroMemory(&St.Calls[0], sizeof(St.Calls[0]));
    if (St.Calls[0].State == 10 && t - CallAt > 1000) St.Calls[0].State = 5;
    if (St.Calls[0].State == 5 && t - CallAt > 5000) St.Calls[0].State = 3;
    if (SendAt && t - SendAt > 1500) { SendAt = 0; ReplyAt = t; St.RequestDone[1] = Next; ++State; }
    if (ReplyAt && t - ReplyAt > 3000) { ReplyAt = 0; Deliver(LastPeer, "Got it, thanks! See you at seven.", 1, 1); }
    if (!St.Calls[0].State) St.Muted = 0;
    if (St.Calls[0].State != Before) ++State;
}
static void Tick(void) { static int First; Tick2(); if (!First++) ++State; }
HANDLE RadioOpen(VOID) { CreateDirectoryW(L"\\phonetest", NULL); return CreateEventW(NULL, TRUE, FALSE, NULL); }
BOOL RadioGetStatus(HANDLE R, PCELLRADIO_STATUS S) { *S = St; return TRUE; }
BOOL RadioReadMessage(HANDLE R, PCELLRADIO_MESSAGE M) { if (!Count) return FALSE; *M = Queue[0]; MoveMemory(Queue, Queue + 1, --Count * sizeof(*M)); return TRUE; }
BOOL RadioWait(HANDLE R, HANDLE Wake, DWORD Ms, PDWORD Seen)
{
    DWORD s = GetTickCount();
    while (State == *Seen && GetTickCount() - s < Ms) { if (WaitForSingleObject(Wake, 100) == WAIT_OBJECT_0) break; Tick(); }
    *Seen = State; return TRUE;
}
DWORD RadioRequest(HANDLE R, const CELLRADIO_REQUEST *Q, PDWORD N)
{
    char B[200]; int i, n;
    *N = ++Next; sprintf(B, "request %lu call %lu number %s length %u\r\n", Q->Kind, Q->Call, Q->Number, Q->Length); Note(B);
    switch (Q->Kind)
    {
        case CellRadioDial: strcpy(St.Calls[0].Number, Q->Number); St.Calls[0].Id = 1; St.Calls[0].Incoming = 0; St.Calls[0].State = 10; CallAt = GetTickCount(); break;
        case CellRadioAnswer: St.Calls[0].State = 3; break;
        case CellRadioEnd: ZeroMemory(&St.Calls[0], sizeof(St.Calls[0])); break;
        case CellRadioSendMessage: /* service center, flags, reference, length, type, digits */
            n = Q->Pdu[Q->Pdu[0] + 3]; LastPeer[0] = '+'; for (i = 0; i < n; ++i) LastPeer[1 + i] = (CHAR)('0' + ((Q->Pdu[Q->Pdu[0] + 5 + i / 2] >> (i % 2 * 4)) & 15)); LastPeer[1 + n] = 0;
            SendAt = GetTickCount(); return 0;
        case CellRadioSendTones: St.RequestDone[2] = Next; ++State; return 0;
        case CellRadioMute: St.Muted = Q->Call != 0; St.RequestDone[3] = Next; ++State; return 0;
    }
    St.RequestDone[0] = Next; ++State; return 0;
}
