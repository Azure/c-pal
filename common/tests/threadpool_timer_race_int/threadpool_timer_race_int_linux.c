// Copyright (c) Microsoft. All rights reserved.
// Licensed under the MIT license. See LICENSE file in the project root for full license information.

// threadpool_linux.c, with the timer functions it calls wrapped to call the test hooks

#include <stdbool.h>
#include <stdint.h>

#include "macro_utils/macro_utils.h" // IWYU pragma: keep

#include "c_pal/execution_engine_linux.h"

#include "threadpool_timer_race_int_hooks.h"

static void hooked_execution_engine_linux_set_timer(EXECUTION_ENGINE_LINUX_TIMER_HANDLE timer, uint32_t start_delay_ms, uint32_t timer_period_ms);
static void hooked_execution_engine_linux_wait_for_timer(EXECUTION_ENGINE_LINUX_TIMER_HANDLE timer, bool cancel_pending);
static void hooked_execution_engine_linux_close_timer(EXECUTION_ENGINE_LINUX_TIMER_HANDLE timer);

#define execution_engine_linux_set_timer hooked_execution_engine_linux_set_timer
#define execution_engine_linux_wait_for_timer hooked_execution_engine_linux_wait_for_timer
#define execution_engine_linux_close_timer hooked_execution_engine_linux_close_timer

#include "../../../linux/src/threadpool_linux.c"

#undef execution_engine_linux_set_timer
#undef execution_engine_linux_wait_for_timer
#undef execution_engine_linux_close_timer

static void hooked_execution_engine_linux_set_timer(EXECUTION_ENGINE_LINUX_TIMER_HANDLE timer, uint32_t start_delay_ms, uint32_t timer_period_ms)
{
    threadpool_timer_race_int_before_arming_timer(timer);
    execution_engine_linux_set_timer(timer, start_delay_ms, timer_period_ms);
    threadpool_timer_race_int_after_arming_timer(timer);
}

static void hooked_execution_engine_linux_wait_for_timer(EXECUTION_ENGINE_LINUX_TIMER_HANDLE timer, bool cancel_pending)
{
    threadpool_timer_race_int_before_waiting_for_timer_callbacks(timer);
    execution_engine_linux_wait_for_timer(timer, cancel_pending);
}

static void hooked_execution_engine_linux_close_timer(EXECUTION_ENGINE_LINUX_TIMER_HANDLE timer)
{
    threadpool_timer_race_int_before_closing_timer(timer);
    execution_engine_linux_close_timer(timer);
}
