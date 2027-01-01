/* The driver of a cellular radio that does not exist, for the PCI device "edu" of the emulator. It has nothing but the interface of cellradio.h,
 * so the real Phone Service, its start by the device and the Phone app are tested against a radio that is not the phone's. Built by cell-build-fake.sh.
 * A dialled number rings after 1 s and answers after 3 s. 6 s after its end the same number calls back. A sent message gets a reply. */
#include <ntddk.h>
#include <wdf.h>
#include <initguid.h>
#include <libernt/drivers/cellradio.h>

typedef struct _RADIO
{
    WDFQUEUE Waiting;
    CELLRADIO_STATUS Status;
    CELLRADIO_MESSAGE Reply;
    CHAR Peer[CELLRADIO_NUMBER_LENGTH + 1];
    UCHAR Address[16];
    ULONG State, Requests, Sent, Ticks, CallAt, BackAt, SentAt, ReplyAt;
} RADIO, *PRADIO;
WDF_DECLARE_CONTEXT_TYPE_WITH_NAME(RADIO, GetRadio)

#define SECONDS(n) ((n) * 5)

static UCHAR Bcd(int Value) { return (UCHAR)((Value % 10) << 4 | Value / 10); }

static VOID Change(PRADIO Radio)
{
    WDFREQUEST Request;
    PULONG Number;

    ++Radio->State;
    while (NT_SUCCESS(WdfIoQueueRetrieveNextRequest(Radio->Waiting, &Request)))
    {
        if (NT_SUCCESS(WdfRequestRetrieveOutputBuffer(Request, sizeof(*Number), (PVOID *)&Number, NULL))) *Number = Radio->State;
        WdfRequestCompleteWithInformation(Request, STATUS_SUCCESS, sizeof(*Number));
    }
}

/* SMS-DELIVER of 3GPP TS 23.040 with UCS-2 text */
static VOID MakeReply(PRADIO Radio)
{
    static const CHAR Text[] = "Hello from the other radio";
    LARGE_INTEGER Time;
    TIME_FIELDS Now;
    PUCHAR To = Radio->Reply.Pdu;
    ULONG Index, Size = 2 + (Radio->Address[0] + 1) / 2;

    KeQuerySystemTime(&Time);
    RtlTimeToTimeFields(&Time, &Now);
    *To++ = 4;
    RtlCopyMemory(To, Radio->Address, Size);
    To += Size;
    *To++ = 0; *To++ = 8;
    *To++ = Bcd(Now.Year % 100); *To++ = Bcd(Now.Month); *To++ = Bcd(Now.Day); *To++ = Bcd(Now.Hour); *To++ = Bcd(Now.Minute); *To++ = Bcd(Now.Second); *To++ = 0;
    *To++ = (sizeof(Text) - 1) * 2;
    for (Index = 0; Index < sizeof(Text) - 1; ++Index) { *To++ = 0; *To++ = Text[Index]; }
    Radio->Reply.Length = (UCHAR)(To - Radio->Reply.Pdu);
    Radio->Status.MessageCount = 1;
}

static VOID Tick(WDFTIMER Timer)
{
    PRADIO Radio = GetRadio(WdfTimerGetParentObject(Timer));
    PCELLRADIO_CALL Call = &Radio->Status.Calls[0];
    UCHAR Before = Call->State;
    BOOLEAN Changed = FALSE;

    ++Radio->Ticks;
    if (Call->State == CELLRADIO_CALL_SETUP && Radio->Ticks - Radio->CallAt > SECONDS(1)) Call->State = CELLRADIO_CALL_ALERTING;
    if (Call->State == CELLRADIO_CALL_ALERTING && Radio->Ticks - Radio->CallAt > SECONDS(3)) Call->State = CELLRADIO_CALL_ACTIVE;
    if (Radio->BackAt && !Call->State && Radio->Ticks - Radio->BackAt > SECONDS(6))
    {
        Radio->BackAt = 0;
        Call->Id = 2; Call->Incoming = 1; Call->State = CELLRADIO_CALL_INCOMING;
        RtlCopyMemory(Call->Number, Radio->Peer, sizeof(Call->Number));
    }
    if (Radio->SentAt && Radio->Ticks - Radio->SentAt > SECONDS(1)) { Radio->SentAt = 0; Radio->ReplyAt = Radio->Ticks; Radio->Status.RequestDone[CELLRADIO_CLASS_MESSAGES] = Radio->Sent; Changed = TRUE; }
    if (Radio->ReplyAt && Radio->Ticks - Radio->ReplyAt > SECONDS(3)) { Radio->ReplyAt = 0; MakeReply(Radio); Changed = TRUE; }
    if (Changed || Call->State != Before) Change(Radio);
}

static NTSTATUS Take(PRADIO Radio, const CELLRADIO_REQUEST *Request)
{
    PCELLRADIO_CALL Call = &Radio->Status.Calls[0];
    ULONG Center = Request->Pdu[0], Class = CELLRADIO_CLASS_CALLS;

    ++Radio->Requests;
    DbgPrint("cellfake: request %lu, call %lu, %u bytes\n", Request->Kind, Request->Call, Request->Length);
    switch (Request->Kind)
    {
        case CellRadioDial:
            if (Call->State) return STATUS_DEVICE_BUSY;
            Call->Id = 1; Call->Incoming = 0; Call->State = CELLRADIO_CALL_SETUP;
            RtlCopyMemory(Call->Number, Request->Number, sizeof(Call->Number));
            RtlCopyMemory(Radio->Peer, Request->Number, sizeof(Radio->Peer));
            Radio->CallAt = Radio->Ticks;
            break;
        case CellRadioAnswer: Call->State = CELLRADIO_CALL_ACTIVE; break;
        case CellRadioEnd: if (!Call->Incoming) Radio->BackAt = Radio->Ticks; RtlZeroMemory(Call, sizeof(*Call)); Radio->Status.Muted = 0; break;
        case CellRadioSendTones: Class = CELLRADIO_CLASS_TONES; break;
        case CellRadioMute: if (!Call->State) return STATUS_DEVICE_NOT_READY; Radio->Status.Muted = Request->Call != 0; Class = CELLRADIO_CLASS_SOUND; break;
        case CellRadioSendMessage: /* service center, flags, reference, then the address */
            if (Center > 20 || Request->Pdu[Center + 3] > 28) return STATUS_INVALID_PARAMETER;
            RtlCopyMemory(Radio->Address, Request->Pdu + Center + 3, sizeof(Radio->Address));
            Radio->Sent = Radio->Requests; Radio->SentAt = Radio->Ticks;
            return STATUS_SUCCESS;
        default: return STATUS_INVALID_PARAMETER;
    }
    Radio->Status.RequestDone[Class] = Radio->Requests;
    return STATUS_SUCCESS;
}

static VOID DeviceControl(WDFQUEUE Queue, WDFREQUEST Request, size_t OutputLength, size_t InputLength, ULONG Code)
{
    PRADIO Radio = GetRadio(WdfIoQueueGetDevice(Queue));
    PVOID Buffer = WdfRequestWdmGetIrp(Request)->AssociatedIrp.SystemBuffer;
    NTSTATUS Status = STATUS_BUFFER_TOO_SMALL;
    ULONG Size = 0;

    switch (Code)
    {
        case IOCTL_CELLRADIO_GET_STATUS:
            if (OutputLength < sizeof(Radio->Status)) break;
            RtlCopyMemory(Buffer, &Radio->Status, Size = sizeof(Radio->Status)); Status = STATUS_SUCCESS; break;
        case IOCTL_CELLRADIO_REQUEST:
            if (InputLength < sizeof(CELLRADIO_REQUEST) || OutputLength < sizeof(ULONG)) break;
            Status = Take(Radio, Buffer);
            if (NT_SUCCESS(Status)) { *(PULONG)Buffer = Radio->Requests; Size = sizeof(ULONG); Change(Radio); }
            break;
        case IOCTL_CELLRADIO_READ_MESSAGE:
            if (OutputLength < sizeof(Radio->Reply)) break;
            Status = STATUS_NO_MORE_ENTRIES;
            if (!Radio->Status.MessageCount) break;
            RtlCopyMemory(Buffer, &Radio->Reply, Size = sizeof(Radio->Reply)); Radio->Status.MessageCount = 0; Status = STATUS_SUCCESS; break;
        case IOCTL_CELLRADIO_WAIT:
            if (InputLength < sizeof(ULONG) || OutputLength < sizeof(ULONG)) break;
            if (*(PULONG)Buffer != Radio->State) { *(PULONG)Buffer = Radio->State; Size = sizeof(ULONG); Status = STATUS_SUCCESS; break; }
            Status = WdfRequestForwardToIoQueue(Request, Radio->Waiting);
            if (NT_SUCCESS(Status)) return;
            break;
        default: Status = STATUS_INVALID_DEVICE_REQUEST;
    }
    WdfRequestCompleteWithInformation(Request, Status, Size);
}

static NTSTATUS DeviceAdd(WDFDRIVER Driver, PWDFDEVICE_INIT Init)
{
    WDF_OBJECT_ATTRIBUTES Attributes;
    WDF_IO_QUEUE_CONFIG Queue;
    WDF_TIMER_CONFIG Config;
    WDFDEVICE Device;
    WDFTIMER Timer;
    PRADIO Radio;
    NTSTATUS Status;

    WDF_OBJECT_ATTRIBUTES_INIT_CONTEXT_TYPE(&Attributes, RADIO);
    Attributes.SynchronizationScope = WdfSynchronizationScopeDevice;
    Status = WdfDeviceCreate(&Init, &Attributes, &Device);
    if (!NT_SUCCESS(Status)) return Status;
    Radio = GetRadio(Device);
    Radio->State = 1;
    Radio->Status.Registration = CELLRADIO_REGISTERED; Radio->Status.Radio = CELLRADIO_RADIO_LTE; Radio->Status.Sim = CELLRADIO_SIM_READY; Radio->Status.SignalPower = -90;
    Radio->Status.Online = Radio->Status.PacketAttached = Radio->Status.VoiceReady = Radio->Status.MessagesReady = 1;
    RtlCopyMemory(Radio->Status.Operator, "Other Radio", sizeof("Other Radio"));
    WDF_IO_QUEUE_CONFIG_INIT_DEFAULT_QUEUE(&Queue, WdfIoQueueDispatchParallel);
    Queue.EvtIoDeviceControl = DeviceControl;
    Status = WdfIoQueueCreate(Device, &Queue, WDF_NO_OBJECT_ATTRIBUTES, NULL);
    WDF_IO_QUEUE_CONFIG_INIT(&Queue, WdfIoQueueDispatchManual);
    if (NT_SUCCESS(Status)) Status = WdfIoQueueCreate(Device, &Queue, WDF_NO_OBJECT_ATTRIBUTES, &Radio->Waiting);
    WDF_TIMER_CONFIG_INIT_PERIODIC(&Config, Tick, 200);
    WDF_OBJECT_ATTRIBUTES_INIT(&Attributes);
    Attributes.ParentObject = Device;
    if (NT_SUCCESS(Status)) Status = WdfTimerCreate(&Config, &Attributes, &Timer);
    if (NT_SUCCESS(Status)) Status = WdfDeviceCreateDeviceInterface(Device, &GUID_DEVINTERFACE_CELLRADIO, NULL);
    if (NT_SUCCESS(Status)) WdfTimerStart(Timer, WDF_REL_TIMEOUT_IN_MS(200));
    return Status;
}

NTSTATUS NTAPI DriverEntry(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath)
{
    WDF_DRIVER_CONFIG Config;

    WDF_DRIVER_CONFIG_INIT(&Config, DeviceAdd);
    return WdfDriverCreate(DriverObject, RegistryPath, WDF_NO_OBJECT_ATTRIBUTES, &Config, WDF_NO_HANDLE);
}
