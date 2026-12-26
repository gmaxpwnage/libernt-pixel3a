/* Requests of the test driver ramlog.sys */
#pragma once

#define RAMLOG_DEVICE_NAME      L"\\Device\\RamLog"
#define RAMLOG_DOS_DEVICE_NAME  L"\\DosDevices\\RamLog"

#define IOCTL_RAMLOG_WRITE      CTL_CODE(FILE_DEVICE_UNKNOWN, 0x900, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_RAMLOG_RESTART    CTL_CODE(FILE_DEVICE_UNKNOWN, 0x901, METHOD_BUFFERED, FILE_ANY_ACCESS)
/* Output: what the panel shows, every Step-th pixel of every Step-th row as 32-bit BGRX */
#define IOCTL_RAMLOG_SCREEN     CTL_CODE(FILE_DEVICE_UNKNOWN, 0x902, METHOD_OUT_DIRECT, FILE_ANY_ACCESS)

/* Output: the whole zone as it is in memory */
#define IOCTL_RAMLOG_READ       CTL_CODE(FILE_DEVICE_UNKNOWN, 0x903, METHOD_OUT_DIRECT, FILE_ANY_ACCESS)

/* A deliberate crash, to test what is left of the log afterwards */
#define IOCTL_RAMLOG_CRASH      CTL_CODE(FILE_DEVICE_UNKNOWN, 0x904, METHOD_BUFFERED, FILE_ANY_ACCESS)

typedef struct _RAMLOG_SCREEN
{
    ULONG Step;
    ULONG Width;
    ULONG Height;
} RAMLOG_SCREEN;
