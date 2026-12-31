#!/bin/bash
# probe/sensorfake/hidusb.sys: the USB HID driver, with the emulator's USB tablet as the phone's sensors: the left button covers the proximity sensor.
# usage: [TREE=release] sensor-build-fake.sh (after touch-build-fake.sh, whose changed source it takes)
set -e
P=$(cd "$(dirname "$0")/../.." && pwd); D=$P/probe/sensorfake; mkdir -p "$D"; cd "$P/libernt/output-Clang-arm64-${TREE:-release}"
export PATH=$P/toolchain/cmake/bin:$P/toolchain/ninja:/usr/bin:/bin
python3 -I - "$P/probe/touchfake/fake.c" "$D/fake.c" <<'PY'
import sys,re
s=open(sys.argv[1]).read()
def put(a,b):
    global s
    assert s.count(a)>=1,a; s=s.replace(a,b)
put('#include "drivers/hid/qcomtouch/report.h"','#include <hidusage.h>\n#include <libernt/drivers/qcsensor.h>\n#include "drivers/hid/qcomsensor/report.h"')
put('static TOUCH_CONTACTS FakeContacts;\n','')
s,n=re.subn(r'    UCHAR Object\[.*?Information = sizeof\(Report\);\n','''    SENSOR_INPUT_REPORT Report = { SENSOR_REPORT_ID(QcSensorProximity), SENSOR_STATE_READY, SENSOR_EVENT_DATA_UPDATED };

    Report.OutOfRange = !(Tablet[0] & 1);
    RtlCopyMemory(Irp->UserBuffer, &Report, SensorInputLength(QcSensorProximity));
    Irp->IoStatus.Information = SensorInputLength(QcSensorProximity);
''',s,flags=re.S); assert n==1
put('TouchBuildDescriptor(MAXSHORT, MAXSHORT, Report)','RtlCopyMemory(Report, SensorDescriptor, sizeof(SensorDescriptor))')
put('TOUCH_DESCRIPTOR_SIZE','sizeof(SensorDescriptor)')
open(sys.argv[2],'w').write(s)
PY
A=$(ninja -t commands hidusb)
C=$(grep -- '-c [^ ]*/hidusb/hidusb.c' <<< "$A" | tail -1); L=$(grep 'hidusb.dir/hidusb.c.obj' <<< "$A" | grep -v -- ' -c ' | tail -1)
[ -n "$C" ] && [ -n "$L" ]
C=${C//drivers\/hid\/hidusb\/CMakeFiles\/hidusb.dir\/hidusb.c.obj/$D/fake.obj}; C=${C//$P\/libernt\/drivers\/hid\/hidusb\/hidusb.c/$D/fake.c -I$P/libernt -I$P/libernt/drivers/hid/hidusb}
bash -c "$C"
L=${L//drivers\/hid\/hidusb\/CMakeFiles\/hidusb.dir\/hidusb.c.obj/$D/fake.obj}; L=${L//drivers\/hid\/hidusb\/hidusb.sys/../../probe/sensorfake/hidusb.sys}
bash -c "$L"; ls -la "$D/hidusb.sys"
