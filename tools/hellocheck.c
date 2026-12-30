/* Uses the fingerprint sensor the way other programs do. usage: hellocheck [enroll] [delete] [cancel] [list] [identify] [verify] [consent] [keys] ... (runs them in this order of words)
 * the first ones go through winbio.dll, consent and keys through the Windows Hello classes; keys also checks the signature with bcrypt. */
#define COBJMACROS
#include <initguid.h>
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <winstring.h>
#include <activation.h>
#include <bcrypt.h>
#include <wincrypt.h>
#include <winbio.h>
#include <winbio_err.h>
#define WIDL_using_Windows_Foundation
#include <windows.foundation.h>
#define WIDL_using_Windows_Storage_Streams
#include <windows.storage.streams.h>
#define WIDL_using_Windows_Security_Cryptography
#include <windows.security.cryptography.h>
#define WIDL_using_Windows_Security_Cryptography_Core
#include <windows.security.cryptography.core.h>
#define WIDL_using_Windows_Security_Credentials
#include <windows.security.credentials.h>
#define WIDL_using_Windows_Security_Credentials_UI
#include <windows.security.credentials.ui.h>
#include <userconsentverifierinterop.h>

#undef Size
#define F(m, n) ((void *)GetProcAddress(LoadLibraryA(m), n))
static HRESULT (WINAPI *Activate)(HSTRING, REFIID, void **);
static HRESULT (WINAPI *MakeString)(const WCHAR *, UINT32, HSTRING *);
static int Failures;

static void Line(const char *What, HRESULT Status, const char *More) { printf("%-28s %08lx %s\n", What, Status, More); if (FAILED(Status)) ++Failures; fflush(NULL); }
static HSTRING Str(const WCHAR *Text) { HSTRING s = NULL; MakeString(Text, wcslen(Text), &s); return s; }
static HRESULT Factory(const WCHAR *Class, REFIID Id, void **Out) { return Activate(Str(Class), Id, Out); }

static HRESULT Finish(void *Operation)
{
    IAsyncInfo *Info; AsyncStatus State = Started; HRESULT Status; MSG m;

    Status = IUnknown_QueryInterface((IUnknown *)Operation, &IID_IAsyncInfo, (void **)&Info);
    if (FAILED(Status)) return Status;
    while (SUCCEEDED(Status = IAsyncInfo_get_Status(Info, &State)) && State == Started) { while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&m); Sleep(30); }
    if (SUCCEEDED(Status) && State != Completed) { Status = E_FAIL; IAsyncInfo_get_ErrorCode(Info, &Status); }
    IAsyncInfo_Release(Info);
    return Status;
}

static void Self(PWINBIO_IDENTITY Id)
{
    BYTE Buffer[200]; TOKEN_USER *User = (TOKEN_USER *)Buffer; DWORD Size; HANDLE Token;

    ZeroMemory(Id, sizeof(*Id)); OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &Token); GetTokenInformation(Token, TokenUser, User, sizeof(Buffer), &Size); CloseHandle(Token);
    Id->Type = WINBIO_ID_TYPE_SID; Id->Value.AccountSid.Size = GetLengthSid(User->User.Sid); CopySid(68, Id->Value.AccountSid.Data, User->User.Sid);
}

static void WinBio(const char *What)
{
    HRESULT (WINAPI *Open)(WINBIO_BIOMETRIC_TYPE, WINBIO_POOL_TYPE, WINBIO_SESSION_FLAGS, WINBIO_UNIT_ID *, SIZE_T, GUID *, WINBIO_SESSION_HANDLE *) = F("winbio.dll", "WinBioOpenSession");
    HRESULT (WINAPI *Close)(WINBIO_SESSION_HANDLE) = F("winbio.dll", "WinBioCloseSession");
    HRESULT (WINAPI *Identify)(WINBIO_SESSION_HANDLE, WINBIO_UNIT_ID *, WINBIO_IDENTITY *, WINBIO_BIOMETRIC_SUBTYPE *, WINBIO_REJECT_DETAIL *) = F("winbio.dll", "WinBioIdentify");
    HRESULT (WINAPI *Verify)(WINBIO_SESSION_HANDLE, WINBIO_IDENTITY *, WINBIO_BIOMETRIC_SUBTYPE, WINBIO_UNIT_ID *, BOOLEAN *, WINBIO_REJECT_DETAIL *) = F("winbio.dll", "WinBioVerify");
    HRESULT (WINAPI *List)(WINBIO_SESSION_HANDLE, WINBIO_UNIT_ID, WINBIO_IDENTITY *, WINBIO_BIOMETRIC_SUBTYPE **, SIZE_T *) = F("winbio.dll", "WinBioEnumEnrollments");
    WINBIO_IDENTITY Me, Who; WINBIO_SESSION_HANDLE s = 0; HRESULT Status; char t[200] = ""; BYTE *Fingers = NULL; SIZE_T Count = 0, i; WINBIO_UNIT_ID Unit = 0; BYTE Finger = 0; WINBIO_REJECT_DETAIL Reject = 0; BOOLEAN Match = 0;

    Self(&Me);
    Status = Open(WINBIO_TYPE_FINGERPRINT, WINBIO_POOL_SYSTEM, WINBIO_FLAG_DEFAULT, NULL, 0, WINBIO_DB_DEFAULT, &s);
    if (FAILED(Status)) { Line("WinBioOpenSession", Status, ""); return; }
    if (!strcmp(What, "list")) { Status = List(s, 1, &Me, &Fingers, &Count); for (i = 0; i < Count; i++) sprintf(t + strlen(t), "%02x ", Fingers[i]); Line("WinBioEnumEnrollments", Status, t); }
    else if (!strcmp(What, "identify")) {
        printf("touch the sensor (identify)\n"); fflush(NULL);
        Status = Identify(s, &Unit, &Who, &Finger, &Reject); sprintf(t, "unit %lu finger %02x reject %lu %s", Unit, Finger, Reject, SUCCEEDED(Status) && EqualSid(Who.Value.AccountSid.Data, Me.Value.AccountSid.Data) ? "it is me" : "not me"); Line("WinBioIdentify", Status, t); }
    else {
        printf("touch the sensor (verify)\n"); fflush(NULL);
        Status = Verify(s, &Me, WINBIO_SUBTYPE_ANY, &Unit, &Match, &Reject); sprintf(t, "unit %lu match %u reject %lu", Unit, Match, Reject); Line("WinBioVerify", Status, t); }
    Close(s);
}

/* enroll: the unspecified finger 1; cancel: 60 identify calls that nobody answers */
static WINBIO_SESSION_HANDLE Running;

static DWORD WINAPI CancelThread(void *Unused)
{
    HRESULT (WINAPI *Cancel)(WINBIO_SESSION_HANDLE) = F("winbio.dll", "WinBioCancel");
    Sleep(300); Cancel(Running); return 0;
}

static void Finger(const char *What)
{
    HRESULT (WINAPI *Open)(WINBIO_BIOMETRIC_TYPE, WINBIO_POOL_TYPE, WINBIO_SESSION_FLAGS, WINBIO_UNIT_ID *, SIZE_T, GUID *, WINBIO_SESSION_HANDLE *) = F("winbio.dll", "WinBioOpenSession");
    HRESULT (WINAPI *Close)(WINBIO_SESSION_HANDLE) = F("winbio.dll", "WinBioCloseSession");
    HRESULT (WINAPI *Begin)(WINBIO_SESSION_HANDLE, WINBIO_BIOMETRIC_SUBTYPE, WINBIO_UNIT_ID) = F("winbio.dll", "WinBioEnrollBegin");
    HRESULT (WINAPI *Capture)(WINBIO_SESSION_HANDLE, WINBIO_REJECT_DETAIL *) = F("winbio.dll", "WinBioEnrollCapture");
    HRESULT (WINAPI *Commit)(WINBIO_SESSION_HANDLE, WINBIO_IDENTITY *, BOOLEAN *) = F("winbio.dll", "WinBioEnrollCommit");
    HRESULT (WINAPI *Delete)(WINBIO_SESSION_HANDLE, WINBIO_UNIT_ID, WINBIO_IDENTITY *, WINBIO_BIOMETRIC_SUBTYPE) = F("winbio.dll", "WinBioDeleteTemplate");
    HRESULT (WINAPI *Identify)(WINBIO_SESSION_HANDLE, WINBIO_UNIT_ID *, WINBIO_IDENTITY *, WINBIO_BIOMETRIC_SUBTYPE *, WINBIO_REJECT_DETAIL *) = F("winbio.dll", "WinBioIdentify");
    WINBIO_IDENTITY Me; WINBIO_REJECT_DETAIL Reject = 0; BOOLEAN New = 0; HRESULT Status; int i; char t[80]; DWORD Start; HANDLE h;

    Self(&Me); Status = Open(WINBIO_TYPE_FINGERPRINT, WINBIO_POOL_SYSTEM, WINBIO_FLAG_DEFAULT, NULL, 0, WINBIO_DB_DEFAULT, &Running);
    if (FAILED(Status)) { Line("WinBioOpenSession", Status, ""); return; }
    if (!strcmp(What, "delete")) Line("WinBioDeleteTemplate", Delete(Running, 1, &Me, WINBIO_SUBTYPE_ANY), "");
    else if (!strcmp(What, "cancel")) {
        for (Start = GetTickCount(), i = 0; i < 60; i++) { h = CreateThread(NULL, 0, CancelThread, NULL, 0, NULL); Status = Identify(Running, NULL, NULL, NULL, NULL); WaitForSingleObject(h, INFINITE); CloseHandle(h); if (Status != WINBIO_E_CANCELED) break; }
        sprintf(t, "%d of 60 canceled in %lu ms", i, GetTickCount() - Start); Line("WinBioCancel", i == 60 ? S_OK : Status == S_OK ? E_FAIL : Status, t); }
    else {
        Line("WinBioEnrollBegin", Status = Begin(Running, WINBIO_FINGER_UNSPECIFIED_POS_01, 1), ""); if (FAILED(Status)) { Close(Running); return; }
        do { printf("touch the sensor and lift\n"); fflush(NULL); Status = Capture(Running, &Reject); printf("  %08lx reject %lu\n", Status, Reject); } while (Status == WINBIO_I_MORE_DATA || Status == WINBIO_E_BAD_CAPTURE);
        if (SUCCEEDED(Status)) Status = Commit(Running, NULL, &New);
        Line("WinBioEnrollCommit", Status, New ? "new" : ""); }
    Close(Running);
}

static void Consent(void)
{
    static const char *Names[] = { "Verified", "DeviceNotPresent", "NotConfiguredForUser", "DisabledByPolicy", "DeviceBusy", "RetriesExhausted", "Canceled" };
    IUserConsentVerifierStatics *Statics = NULL; IUserConsentVerifierInterop *Interop = NULL; IAsyncOperation_UserConsentVerifierAvailability *Ask = NULL; IAsyncOperation_UserConsentVerificationResult *Do = NULL;
    UserConsentVerifierAvailability Available = 0; UserConsentVerificationResult Result = 0; HRESULT Status; HWND Window;

    Status = Factory(L"Windows.Security.Credentials.UI.UserConsentVerifier", &IID_IUserConsentVerifierStatics, (void **)&Statics);
    if (SUCCEEDED(Status)) Status = IUserConsentVerifierStatics_CheckAvailabilityAsync(Statics, &Ask);
    if (SUCCEEDED(Status)) Status = Finish(Ask);
    if (SUCCEEDED(Status)) Status = IAsyncOperation_UserConsentVerifierAvailability_GetResults(Ask, &Available);
    Line("CheckAvailabilityAsync", Status, Names[Available % 7]);
    if (FAILED(Status)) return;
    Window = CreateWindowExW(0, L"static", L"A program", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 60, 60, 640, 400, NULL, NULL, NULL, NULL); SetForegroundWindow(Window);
    Status = IUserConsentVerifierStatics_QueryInterface(Statics, &IID_IUserConsentVerifierInterop, (void **)&Interop);
    if (SUCCEEDED(Status)) Status = IUserConsentVerifierInterop_RequestVerificationForWindowAsync(Interop, Window, Str(L"hellocheck wants to show your secret notes."), &IID_IAsyncOperation_UserConsentVerificationResult, (void **)&Do);
    if (SUCCEEDED(Status)) Status = Finish(Do);
    if (SUCCEEDED(Status)) Status = IAsyncOperation_UserConsentVerificationResult_GetResults(Do, &Result);
    Line("RequestVerificationForWindow", Status, Names[Result % 7]);
    DestroyWindow(Window);
}

static HRESULT Bytes(IBuffer *Buffer, ICryptographicBufferStatics *Tools, BYTE **Data, UINT32 *Size) { return Buffer ? ICryptographicBufferStatics_CopyToByteArray(Tools, Buffer, Size, Data) : E_POINTER; }

static const char *KeyStatus(KeyCredentialStatus s) { static const char *n[] = { "Success", "UnknownError", "NotFound", "UserCanceled", "UserPrefersPassword", "CredentialAlreadyExists", "SecurityDeviceLocked" }; return n[(unsigned)s % 7]; }

static IKeyCredential *Retrieve(const char *What, HRESULT Status, IAsyncOperation_KeyCredentialRetrievalResult *Operation)
{
    IKeyCredentialRetrievalResult *Result = NULL; KeyCredentialStatus State = 1; IKeyCredential *Key = NULL;

    if (SUCCEEDED(Status)) Status = Finish(Operation);
    if (SUCCEEDED(Status)) Status = IAsyncOperation_KeyCredentialRetrievalResult_GetResults(Operation, &Result);
    if (SUCCEEDED(Status)) IKeyCredentialRetrievalResult_get_Status(Result, &State);
    if (SUCCEEDED(Status)) IKeyCredentialRetrievalResult_get_Credential(Result, &Key);
    Line(What, Status, KeyStatus(State));
    return Key;
}

static void Keys(void)
{
    static BYTE Challenge[] = "the challenge of a server"; BCRYPT_PKCS1_PADDING_INFO Padding = { BCRYPT_SHA256_ALGORITHM };
    NTSTATUS (WINAPI *Hash)(BCRYPT_ALG_HANDLE, PUCHAR, ULONG, PUCHAR, ULONG, PUCHAR, ULONG) = F("bcrypt.dll", "BCryptHash");
    NTSTATUS (WINAPI *Verify)(BCRYPT_KEY_HANDLE, void *, PUCHAR, ULONG, PUCHAR, ULONG, ULONG) = F("bcrypt.dll", "BCryptVerifySignature");
    BOOL (WINAPI *Decode)(DWORD, LPCSTR, const BYTE *, DWORD, DWORD, PCRYPT_DECODE_PARA, void *, DWORD *) = F("crypt32.dll", "CryptDecodeObjectEx");
    BOOL (WINAPI *Import)(DWORD, PCERT_PUBLIC_KEY_INFO, DWORD, void *, BCRYPT_KEY_HANDLE *) = F("crypt32.dll", "CryptImportPublicKeyInfoEx2");
    IKeyCredentialManagerStatics *Manager = NULL; ICryptographicBufferStatics *Tools = NULL; IAsyncOperation_KeyCredentialRetrievalResult *Get = NULL; IAsyncOperation_KeyCredentialOperationResult *Sign = NULL;
    IAsyncOperation_boolean *Supported = NULL; IKeyCredentialOperationResult *Signed = NULL; IAsyncAction *Delete = NULL; IKeyCredential *Key; IBuffer *Buffer = NULL, *Public = NULL; CERT_PUBLIC_KEY_INFO *Info = NULL;
    BCRYPT_KEY_HANDLE Handle = NULL; KeyCredentialStatus State = 1; BYTE Digest[32], *Data = NULL, *Signature = NULL; UINT32 Size = 0, SignatureSize = 0; HSTRING Name = Str(L"hellocheck"); boolean Yes = 0; HRESULT Status; DWORD Length = 0; char t[100];

    Status = Factory(L"Windows.Security.Credentials.KeyCredentialManager", &IID_IKeyCredentialManagerStatics, (void **)&Manager);
    if (SUCCEEDED(Status)) Status = Factory(L"Windows.Security.Cryptography.CryptographicBuffer", &IID_ICryptographicBufferStatics, (void **)&Tools);
    if (SUCCEEDED(Status)) Status = IKeyCredentialManagerStatics_IsSupportedAsync(Manager, &Supported);
    if (SUCCEEDED(Status)) Status = Finish(Supported);
    if (SUCCEEDED(Status)) Status = IAsyncOperation_boolean_GetResults(Supported, &Yes);
    Line("IsSupportedAsync", Status, Yes ? "yes" : "no");
    if (FAILED(Status)) return;
    printf("touch the sensor (create a key)\n"); fflush(NULL);
    Status = IKeyCredentialManagerStatics_RequestCreateAsync(Manager, Name, KeyCredentialCreationOption_ReplaceExisting, &Get);
    if (!(Key = Retrieve("RequestCreateAsync", Status, Get))) return;
    Status = IKeyCredentialManagerStatics_RequestCreateAsync(Manager, Name, KeyCredentialCreationOption_FailIfExists, &Get); Retrieve("RequestCreateAsync again", Status, Get);
    Status = IKeyCredentialManagerStatics_OpenAsync(Manager, Name, &Get);
    if (!(Key = Retrieve("OpenAsync", Status, Get))) return;
    Status = IKeyCredential_RetrievePublicKeyWithDefaultBlobType(Key, &Public);
    if (SUCCEEDED(Status)) Status = Bytes(Public, Tools, &Data, &Size);
    sprintf(t, "%u bytes", Size); Line("RetrievePublicKey", Status, t);
    ICryptographicBufferStatics_CreateFromByteArray(Tools, sizeof(Challenge), Challenge, &Buffer);
    printf("touch the sensor (sign)\n"); fflush(NULL);
    Status = IKeyCredential_RequestSignAsync(Key, Buffer, &Sign); Buffer = NULL;
    if (SUCCEEDED(Status)) Status = Finish(Sign);
    if (SUCCEEDED(Status)) Status = IAsyncOperation_KeyCredentialOperationResult_GetResults(Sign, &Signed);
    if (SUCCEEDED(Status)) { IKeyCredentialOperationResult_get_Status(Signed, &State); IKeyCredentialOperationResult_get_Result(Signed, &Buffer); }
    Line("RequestSignAsync", Status, KeyStatus(State));
    if (SUCCEEDED(Bytes(Buffer, Tools, &Signature, &SignatureSize)))
    {
        Status = E_FAIL; Hash(BCRYPT_SHA256_ALG_HANDLE, NULL, 0, Challenge, sizeof(Challenge), Digest, sizeof(Digest));
        if (!Decode(X509_ASN_ENCODING, X509_PUBLIC_KEY_INFO, Data, Size, CRYPT_DECODE_ALLOC_FLAG, NULL, &Info, &Length) || !Import(X509_ASN_ENCODING, Info, 0, NULL, &Handle)) Status = HRESULT_FROM_WIN32(GetLastError());
        else Status = Verify(Handle, &Padding, Digest, sizeof(Digest), Signature, SignatureSize, BCRYPT_PAD_PKCS1);
        Line("signature with the key", Status, Status ? "WRONG" : "right"); Digest[0] ^= 1;
        if (Handle) Line("signature of other data", Verify(Handle, &Padding, Digest, sizeof(Digest), Signature, SignatureSize, BCRYPT_PAD_PKCS1) ? S_OK : E_FAIL, "must be refused");
    }
    Status = IKeyCredentialManagerStatics_DeleteAsync(Manager, Name, &Delete);
    if (SUCCEEDED(Status)) Status = Finish(Delete);
    Line("DeleteAsync", Status, "");
    Status = IKeyCredentialManagerStatics_OpenAsync(Manager, Name, &Get); Retrieve("OpenAsync after delete", Status, Get);
}

int main(int argc, char **argv)
{
    HRESULT (WINAPI *Init)(int) = F("combase.dll", "RoInitialize"); int i;

    Activate = F("combase.dll", "RoGetActivationFactory"); MakeString = F("combase.dll", "WindowsCreateString"); Init(1);
    for (i = 1; i < argc; i++) { if (!strcmp(argv[i], "consent")) Consent(); else if (!strcmp(argv[i], "keys")) Keys(); else if (!strcmp(argv[i], "enroll") || !strcmp(argv[i], "delete") || !strcmp(argv[i], "cancel")) Finger(argv[i]); else WinBio(argv[i]); }
    printf("hellocheck: %d failures\n", Failures);
    return Failures;
}
