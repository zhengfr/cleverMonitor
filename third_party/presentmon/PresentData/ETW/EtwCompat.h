// MinGW compatibility layer: supplements newer ETW/TDH definitions missing
// from older mingw-w64 headers. Values match the Windows 10 SDK
// (evntrace.h, tdh.h, d3d9.h).
#pragma once

#include <windows.h>
#include <evntrace.h>
#include <tdh.h>

#ifndef MAX_EVENT_FILTER_EVENT_ID_COUNT
#define MAX_EVENT_FILTER_EVENT_ID_COUNT 64
#endif

#ifndef EVENT_FILTER_TYPE_EVENT_ID
#define EVENT_FILTER_TYPE_EVENT_ID 0x80000200
#endif

#ifndef ENABLE_TRACE_PARAMETERS_VERSION_2
#define ENABLE_TRACE_PARAMETERS_VERSION_2 2
#endif

#ifndef EVENT_ENABLE_PROPERTY_IGNORE_KEYWORD_0
#define EVENT_ENABLE_PROPERTY_IGNORE_KEYWORD_0 0x10
#endif

#ifndef D3DPRESENT_DONOTWAIT
#define D3DPRESENT_DONOTWAIT 0x00000001L
#endif
#ifndef D3DPRESENT_LINEAR_CONTENT
#define D3DPRESENT_LINEAR_CONTENT 0x00000002L
#endif
#ifndef D3DPRESENT_DONOTFLIP
#define D3DPRESENT_DONOTFLIP 0x00000004L
#endif
#ifndef D3DPRESENT_FLIPRESTART
#define D3DPRESENT_FLIPRESTART 0x00000008L
#endif
#ifndef D3DPRESENT_VIDEO_RESTRICT_TO_MONITOR
#define D3DPRESENT_VIDEO_RESTRICT_TO_MONITOR 0x00000010L
#endif
#ifndef D3DPRESENT_FORCEIMMEDIATE
#define D3DPRESENT_FORCEIMMEDIATE 0x00000100L
#endif

#if defined(__MINGW32__)

// MinGW's ENABLE_TRACE_PARAMETERS lacks FilterDescCount from version 2.
struct EtwEnableTraceParameters {
    ULONG Version;
    ULONG EnableProperty;
    ULONG ControlFlags;
    GUID SourceId;
    PEVENT_FILTER_DESCRIPTOR EnableFilterDesc;
    ULONG FilterDescCount;
};

#define ENABLE_TRACE_PARAMETERS EtwEnableTraceParameters

typedef struct _ETW_EVENT_FILTER_EVENT_ID {
    BOOLEAN FilterIn;
    UCHAR Reserved;
    USHORT Count;
    USHORT Events[ANYSIZE_ARRAY];
} EtwEventFilterEventId;

#define EVENT_FILTER_EVENT_ID EtwEventFilterEventId

// MinGW's tdh.h has no TDH_INTYPE_* values and lacks newer PROPERTY_FLAGS.
typedef enum _ETW_TDH_INTYPE {
    TDH_INTYPE_NULL = 0,
    TDH_INTYPE_UNICODESTRING = 1,
    TDH_INTYPE_ANSISTRING = 2,
    TDH_INTYPE_INT8 = 3,
    TDH_INTYPE_UINT8 = 4,
    TDH_INTYPE_INT16 = 5,
    TDH_INTYPE_UINT16 = 6,
    TDH_INTYPE_INT32 = 7,
    TDH_INTYPE_UINT32 = 8,
    TDH_INTYPE_INT64 = 9,
    TDH_INTYPE_UINT64 = 10,
    TDH_INTYPE_FLOAT = 11,
    TDH_INTYPE_DOUBLE = 12,
    TDH_INTYPE_BOOLEAN = 13,
    TDH_INTYPE_BINARY = 14,
    TDH_INTYPE_GUID = 15,
    TDH_INTYPE_POINTER = 16,
    TDH_INTYPE_FILETIME = 17,
    TDH_INTYPE_SYSTEMTIME = 18,
    TDH_INTYPE_SID = 19,
    TDH_INTYPE_HEXINT32 = 20,
    TDH_INTYPE_HEXINT64 = 21,
    TDH_INTYPE_MANIFEST_COUNT = 22,
    TDH_INTYPE_COUNTEDSTRING = 23,
    TDH_INTYPE_COUNTEDANSISTRING = 24,
    TDH_INTYPE_REVERSEDCOUNTEDSTRING = 25,
    TDH_INTYPE_REVERSEDCOUNTEDANSISTRING = 26,
    TDH_INTYPE_NONNULLTERMINATEDSTRING = 27,
    TDH_INTYPE_NONNULLTERMINATEDANSISTRING = 28,
    TDH_INTYPE_UNICODECHAR = 29,
    TDH_INTYPE_ANSICHAR = 30,
    TDH_INTYPE_SIZET = 31,
    TDH_INTYPE_HEXDUMP = 32,
    TDH_INTYPE_WBEMSID = 33
} ETW_TDH_INTYPE;

#define PropertyStruct 0x1
#define PropertyParamFixedCount 0x20

// MinGW's DECODING_SOURCE lacks DecodingSourceTlg.
#define DecodingSourceTlg ((DECODING_SOURCE) 3)

#ifndef TEI_PROPERTY_NAME
#define TEI_PROPERTY_NAME(tei, pProperty) \
    (((pProperty)->Flags & PropertyStruct) ? nullptr \
        : (PWCHAR) ((PBYTE) (tei) + (pProperty)->NameOffset))
#endif

#endif
