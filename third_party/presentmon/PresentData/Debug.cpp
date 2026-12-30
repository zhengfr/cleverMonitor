// Copyright (C) 2019-2022 Intel Corporation
// SPDX-License-Identifier: MIT
//
// 本项目裁剪版：PresentMon 的 verbose trace 仅用于调试，这里保留空实现，
// 以满足 PresentData 其余源码的链接需求。

#include "Debug.hpp"

#include <windows.h>

int PrintTime(uint64_t)
{
    return 0;
}

int PrintTimeDelta(uint64_t)
{
    return 0;
}

void InitializeVerboseTrace(_LARGE_INTEGER *, _LARGE_INTEGER const &)
{
}

void VerboseTraceEvent(PMTraceConsumer *, _EVENT_RECORD *, EventMetadata *)
{
}

void FlushVerboseTrace()
{
}

void VerboseTraceBeforeModifyingPresentImpl(PresentEvent const *)
{
}

#ifndef NDEBUG
void EnableVerboseTrace(bool)
{
}

bool IsVerboseTraceEnabled()
{
    return false;
}

void DebugAssertImpl(wchar_t const *, wchar_t const *, int)
{
}
#endif
