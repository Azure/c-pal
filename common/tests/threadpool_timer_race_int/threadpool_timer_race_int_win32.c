// Copyright (c) Microsoft. All rights reserved.
// Licensed under the MIT license. See LICENSE file in the project root for full license information.

// threadpool_win32.c, with the timer functions it calls wrapped to call the test hooks

#include "windows.h"

#include "threadpool_timer_race_int_hooks.h"

static void hooked_SetThreadpoolTimer(PTP_TIMER pti, PFILETIME pftDueTime, DWORD msPeriod, DWORD msWindowLength);
static void hooked_WaitForThreadpoolTimerCallbacks(PTP_TIMER pti, BOOL fCancelPendingCallbacks);
static void hooked_CloseThreadpoolTimer(PTP_TIMER pti);

#define SetThreadpoolTimer hooked_SetThreadpoolTimer
#define WaitForThreadpoolTimerCallbacks hooked_WaitForThreadpoolTimerCallbacks
#define CloseThreadpoolTimer hooked_CloseThreadpoolTimer

#include "../../../win32/src/threadpool_win32.c"

#undef SetThreadpoolTimer
#undef WaitForThreadpoolTimerCallbacks
#undef CloseThreadpoolTimer

static void hooked_SetThreadpoolTimer(PTP_TIMER pti, PFILETIME pftDueTime, DWORD msPeriod, DWORD msWindowLength)
{
    if (pftDueTime == NULL)
    {
        // disarms the timer
        SetThreadpoolTimer(pti, pftDueTime, msPeriod, msWindowLength);
    }
    else
    {
        threadpool_timer_race_int_before_arming_timer(pti);
        SetThreadpoolTimer(pti, pftDueTime, msPeriod, msWindowLength);
        threadpool_timer_race_int_after_arming_timer(pti);
    }
}

static void hooked_WaitForThreadpoolTimerCallbacks(PTP_TIMER pti, BOOL fCancelPendingCallbacks)
{
    threadpool_timer_race_int_before_waiting_for_timer_callbacks(pti);
    WaitForThreadpoolTimerCallbacks(pti, fCancelPendingCallbacks);
}

static void hooked_CloseThreadpoolTimer(PTP_TIMER pti)
{
    threadpool_timer_race_int_before_closing_timer(pti);
    CloseThreadpoolTimer(pti);
}
