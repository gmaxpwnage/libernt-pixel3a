#!/bin/bash
# probe/touchfake/hidusb.sys: the USB HID driver, with the emulator's USB tablet as the phone's touch screen (one finger, the reports of qcomtouch's report.h).
# usage: [TREE=release] touch-build-fake.sh (after build-target.sh hidusb), then REPLACE="...hidusb.sys=/abs/probe/touchfake/hidusb.sys" gpu-iso.sh
set -e
P=$(cd "$(dirname "$0")/../.." && pwd); D=$P/probe/touchfake; mkdir -p "$D"; cd "$P/libernt/output-Clang-arm64-${TREE:-release}"
export PATH=$P/toolchain/cmake/bin:$P/toolchain/ninja:/usr/bin:/bin
python3 -I - "$P/libernt/drivers/hid/hidusb/hidusb.c" "$D/fake.c" <<'PY'
import sys
s=open(sys.argv[1]).read()
def put(a,b,before=False):
    global s
    assert s.count(a)==1,(a,s.count(a)); s=s.replace(a,b+a if before else a+b)
put('#include "hidusb.h"\n','''#include "drivers/hid/qcomtouch/report.h"

static PDEVICE_OBJECT FakeTouch;
static TOUCH_CONTACTS FakeContacts;

static VOID FakeReport(PIRP Irp)
{
    const UCHAR *Tablet = Irp->UserBuffer;
    UCHAR Object[RMI_F12_OBJECT_SIZE] = { Tablet[0] & 1, Tablet[1], Tablet[2], Tablet[3], Tablet[4] };
    TOUCH_REPORT Report;

    (VOID)TouchBuildReport(&FakeContacts, Object, 1, MAXSHORT, MAXSHORT, KeQueryInterruptTime(), &Report);
    RtlCopyMemory(Irp->UserBuffer, &Report, sizeof(Report));
    Irp->IoStatus.Information = sizeof(Report);
}
''')
put('    HidDeviceExtension->HidDescriptor = HidDescriptor;\n','''    if (HidDeviceExtension->DeviceDescriptor->idVendor == 0x0627 && HidDescriptor->DescriptorList[0].wReportLength == 74)
    {
        FakeTouch = DeviceObject;
        HidDescriptor->DescriptorList[0].wReportLength = TOUCH_DESCRIPTOR_SIZE;
        DbgPrint("The tablet is a touch screen now\\n");
    }
''')
a='''    HidDeviceExtension->BootReports =
'''
put(a,'''    if (DeviceObject == FakeTouch)
    {
        ExFreePoolWithTag(Report, HIDUSB_TAG);
        Report = ExAllocatePoolWithTag(NonPagedPool, TOUCH_DESCRIPTOR_SIZE, HIDUSB_TAG);
        BufferLength = TOUCH_DESCRIPTOR_SIZE;
        TouchBuildDescriptor(MAXSHORT, MAXSHORT, Report);
    }
''',True)
put('''                                    Urb->UrbBulkOrInterruptTransfer.TransferBufferLength);
''','''            if (DeviceObject == FakeTouch)
                FakeReport(Irp);
''')
open(sys.argv[2],'w').write(s)
PY
A=$(ninja -t commands hidusb)
C=$(grep -- '-c [^ ]*/hidusb/hidusb.c' <<< "$A" | tail -1); L=$(grep 'hidusb.dir/hidusb.c.obj' <<< "$A" | grep -v -- ' -c ' | tail -1)
[ -n "$C" ] && [ -n "$L" ]
C=${C//drivers\/hid\/hidusb\/CMakeFiles\/hidusb.dir\/hidusb.c.obj/$D/fake.obj}; C=${C//$P\/libernt\/drivers\/hid\/hidusb\/hidusb.c/$D/fake.c -I$P/libernt -I$P/libernt/drivers/hid/hidusb}
bash -c "$C"
L=${L//drivers\/hid\/hidusb\/CMakeFiles\/hidusb.dir\/hidusb.c.obj/$D/fake.obj}; L=${L//drivers\/hid\/hidusb\/hidusb.sys/../../probe/touchfake/hidusb.sys}
bash -c "$L"; ls -la "$D/hidusb.sys"
