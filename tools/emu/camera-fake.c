/* The Camera app with a pretended camera, for computers without one: the real capture.c, whose thread makes the pictures itself.
 * Two cameras; the first one has a flash and a lens that moves. Built by camera-build-fake.sh. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#define CreateThread(Security, Stack, Start, Parameter, Flags, Id) StartFake()
static void *StartFake(void);
#include "capture.c"
#undef CreateThread

static DWORD WINAPI FakeThread(PVOID Parameter)
{
    static const CAMERA_FORMAT List[] = { { { 0 }, 640, 480, 30, 1 }, { { 0 }, 1280, 720, 30, 1 }, { { 0 }, 1280, 960, 15, 1 } };
    IWICImagingFactory *Factory = NULL;
    BYTE *Work = NULL, *Source = malloc(1280 * 960 * 2);
    UINT32 Tick = 0, X, Y;

    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&Factory);
    Sleep(4000);
    if (GetEnvironmentVariableW(L"NO_CAMERA", NULL, 0)) { SetStatus(IDS_NO_CAMERA); return 0; }
    wcscpy(CameraNames[0], L"Rear camera"); wcscpy(CameraNames[1], L"Front camera"); CameraCount = 2;
    while (!StopRequested)
    {
        LONG Wanted = InterlockedExchange(&RequestedCamera, -1);
        SHOT Shot;

        if (Wanted >= 0) CurrentCamera = Wanted;
        /* The first one is on the back, the second one beside the screen */
        memset(CameraLocation, 0, sizeof(CameraLocation)); CameraLocation[8] = (CurrentCamera ? 4 : 5) << 3; LocationSize = sizeof(CameraLocation);
        for (FormatCount = 0; FormatCount < 3; FormatCount++) { Formats[FormatCount] = List[FormatCount]; Formats[FormatCount].Subtype = MFVideoFormat_YUY2; }
        HasFocus = HasPoints = !CurrentCamera; FocusMode = FocusAuto; FocusMinimum = 0; FocusMaximum = 1150; FocusValue = 400; NewFocus = FALSE;
        CurrentFormat = 1; PostMessageW(MainWindow, WM_APP_FORMATS, 0, 0);
        while (!StopRequested && RequestedCamera < 0)
        {
            const CAMERA_FORMAT *f;

            Wanted = InterlockedExchange(&RequestedFormat, -1);
            if (Wanted >= 0) CurrentFormat = Wanted;
            f = &Formats[CurrentFormat]; PrepareFrameBuffers(f, &Work); ShotReset(&Shot);
            while (!StopRequested && RequestedCamera < 0 && RequestedFormat < 0)
            {
                for (Y = 0; Y < f->Height; Y++) for (X = 0; X < f->Width; X += 2) {
                    BYTE *p = Source + (Y * f->Width + X) * 2; int d = abs((int)X - (int)(Tick * 8 % f->Width)) + abs((int)Y - (int)f->Height / 2);
                    p[0] = p[2] = d < 90 ? 230 : 40 + 150 * Y / f->Height; p[1] = CurrentCamera ? 100 : 90 + 90 * X / f->Width; p[3] = CurrentCamera ? 160 : 170 - 80 * X / f->Width; }
                if (PublishFrame(f, Source, f->Width * f->Height * 2, Factory, Work))
                {
                    if (!Shot.Busy && InterlockedExchange(&PhotoRequested, FALSE)) ShotBegin(&Shot, (FLASH_MODE)FlashMode);
                    switch (ShotFrame(&Shot, 128, FocusValue)) {
                        case ShotLight: SendMessageW(MainWindow, WM_APP_LIGHT, CurrentCamera, 0); break;
                        case ShotSave: SendMessageW(MainWindow, WM_APP_LIGHT, FALSE, 0); PostMessageW(MainWindow, WM_APP_PHOTO, SavePhoto(Factory, f, Work, FrameTurns), 0); break;
                        default: break; }
                    EnterCriticalSection(&FrameLock);
                    if (NewFocus && FocusMode == FocusPoint) PointTime = GetTickCount();
                    NewFocus = FALSE;
                    if (FocusMode == FocusPoint && PointState == PointSearches && GetTickCount() - PointTime > 1500) { PointState = PointFocused; PointTime = GetTickCount(); }
                    LeaveCriticalSection(&FrameLock);
                }
                Tick++; Sleep(100);
            }
        }
    }
    return 0;
}
static void *StartFake(void) { (void)CaptureThread; return CreateThread(NULL, 0, FakeThread, NULL, 0, NULL); }
