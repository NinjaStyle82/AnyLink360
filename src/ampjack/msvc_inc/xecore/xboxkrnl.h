/* Compatibility shim for <xecore/xboxkrnl.h> linking directly to xboxkrnl.lib */
#ifndef AJ_SHIM_XBOXKRNL_H
#define AJ_SHIM_XBOXKRNL_H

#include "aj_msvc_compat.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef LONG NTSTATUS;
typedef BYTE KIRQL, *PKIRQL;

#ifndef KEVENT
typedef struct _AJ_KEVENT {
    ULONG Data[4];
} KEVENT;
#endif

typedef struct _STRING {
    USHORT Length;
    USHORT MaximumLength;
    PCHAR  Buffer;
} STRING, *PSTRING, ANSI_STRING, *PANSI_STRING;

typedef struct _OBJECT_ATTRIBUTES {
    HANDLE  RootDirectory;
    PSTRING ObjectName;
    ULONG   Attributes;
} OBJECT_ATTRIBUTES, *POBJECT_ATTRIBUTES;

typedef struct _IO_STATUS_BLOCK {
    union {
        NTSTATUS Status;
        PVOID    Pointer;
    };
    ULONG_PTR Information;
} IO_STATUS_BLOCK, *PIO_STATUS_BLOCK;

#ifndef OBJ_CASE_INSENSITIVE
#define OBJ_CASE_INSENSITIVE 0x00000040L
#endif
#ifndef FILE_SHARE_READ
#define FILE_SHARE_READ 0x00000001L
#endif
#ifndef FILE_OPEN
#define FILE_OPEN 0x00000001L
#endif
#ifndef FILE_OVERWRITE_IF
#define FILE_OVERWRITE_IF 0x00000005L
#endif
#ifndef FILE_SYNCHRONOUS_IO_NONALERT
#define FILE_SYNCHRONOUS_IO_NONALERT 0x00000020L
#endif
#ifndef FILE_NON_DIRECTORY_FILE
#define FILE_NON_DIRECTORY_FILE 0x00000040L
#endif
#ifndef FILE_DELETE_ON_CLOSE
#define FILE_DELETE_ON_CLOSE 0x00001000L
#endif
#ifndef FILE_ATTRIBUTE_NORMAL
#define FILE_ATTRIBUTE_NORMAL 0x00000080L
#endif
#ifndef STATUS_TIMEOUT
#define STATUS_TIMEOUT ((NTSTATUS)0x00000102L)
#endif
#ifndef STATUS_CANCELLED
#define STATUS_CANCELLED ((NTSTATUS)0xC0000120L)
#endif

PVOID    __stdcall ExAllocatePool(ULONG NumberOfBytes);
PVOID    __stdcall ExAllocatePoolTypeWithTag(ULONG NumberOfBytes, ULONG Tag, ULONG PoolType);
VOID     __stdcall ExFreePool(PVOID P);
DWORD    __stdcall ExCreateThread(PHANDLE pHandle, DWORD dwStackSize, LPDWORD lpThreadId,
                                  PVOID apiThreadStartup, PVOID lpStartAddress,
                                  PVOID lpParameter, DWORD dwCreationFlagsMod);
PVOID    __stdcall MmAllocatePhysicalMemoryEx(ULONG Flags, ULONG NumberOfBytes, ULONG Protect,
                                              ULONG LowestAcceptableAddress, ULONG HighestAcceptableAddress,
                                              ULONG Alignment);
VOID     __stdcall MmFreePhysicalMemory(ULONG Type, PVOID BaseAddress);
ULONG    __stdcall MmGetPhysicalAddress(PVOID BaseAddress);
BOOLEAN  __stdcall MmIsAddressValid(PVOID VirtualAddress);

VOID     __stdcall KeInitializeDpc(PVOID Dpc, PVOID DeferredRoutine, PVOID DeferredContext);
BOOLEAN  __stdcall KeInsertQueueDpc(PVOID Dpc, PVOID SystemArgument1, PVOID SystemArgument2);
VOID     __stdcall KeInitializeEvent(PVOID Event, ULONG Type, BOOLEAN State);
LONG     __stdcall KeSetEvent(PVOID Event, LONG Increment, BOOLEAN Wait);
NTSTATUS __stdcall KeWaitForSingleObject(PVOID Object, ULONG WaitReason, ULONG WaitMode,
                                         BOOLEAN Alertable, LONGLONG* Timeout);
NTSTATUS __stdcall KeDelayExecutionThread(ULONG WaitMode, BOOLEAN Alertable, LONGLONG* Interval);
VOID     __stdcall KeQuerySystemTime(LONGLONG* CurrentTime);
ULONG    __stdcall KeGetCurrentProcessType(VOID);
LONG     __stdcall KeSetBasePriorityThread(PVOID Thread, LONG Increment);
NTSTATUS __stdcall KeSetAffinityThread(PVOID Thread, ULONG Affinity, ULONG* PreviousAffinity);
KIRQL    __stdcall KfAcquireSpinLock(PKSPIN_LOCK SpinLock);
VOID     __stdcall KfReleaseSpinLock(PKSPIN_LOCK SpinLock, KIRQL NewIrql);

NTSTATUS __stdcall NtCreateFile(PHANDLE FileHandle, ULONG DesiredAccess, POBJECT_ATTRIBUTES ObjectAttributes,
                                PIO_STATUS_BLOCK IoStatusBlock, PLARGE_INTEGER AllocationSize,
                                ULONG FileAttributes, ULONG ShareAccess, ULONG CreateDisposition,
                                ULONG CreateOptions);
NTSTATUS __stdcall NtReadFile(HANDLE FileHandle, HANDLE Event, PVOID ApcRoutine, PVOID ApcContext,
                              PIO_STATUS_BLOCK IoStatusBlock, PVOID Buffer, ULONG Length,
                              LONGLONG* ByteOffset);
NTSTATUS __stdcall NtWriteFile(HANDLE FileHandle, HANDLE Event, PVOID ApcRoutine, PVOID ApcContext,
                               PIO_STATUS_BLOCK IoStatusBlock, PVOID Buffer, ULONG Length,
                               LONGLONG* ByteOffset);
NTSTATUS __stdcall NtFlushBuffersFile(HANDLE FileHandle, PIO_STATUS_BLOCK IoStatusBlock);
NTSTATUS __stdcall NtSetInformationFile(HANDLE FileHandle, PIO_STATUS_BLOCK IoStatusBlock,
                                        PVOID FileInformation, ULONG Length, ULONG FileInformationClass);
NTSTATUS __stdcall NtClose(HANDLE Handle);

NTSTATUS __stdcall XexGetModuleHandle(const char* ModuleName, PHANDLE ModuleHandle);
NTSTATUS __stdcall XexGetProcedureAddress(HANDLE ModuleHandle, ULONG Ordinal, PVOID* Address);
VOID     __stdcall XeCryptRandom(PVOID Buffer, ULONG Length);

#ifdef __cplusplus
}
#endif

static __forceinline long xa_kcall9(const u32 args[9], void *fn) {
    typedef long (__stdcall *Fn9_t)(u32, u32, u32, u32, u32, u32, u32, u32, u32);
    return ((Fn9_t)fn)(args[0], args[1], args[2], args[3], args[4], args[5], args[6], args[7], args[8]);
}

u8* aj_current_kthread(void);

#endif /* AJ_SHIM_XBOXKRNL_H */
