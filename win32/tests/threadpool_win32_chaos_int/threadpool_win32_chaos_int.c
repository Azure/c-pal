// Copyright (c) Microsoft. All rights reserved.
// Licensed under the MIT license. See LICENSE file in the project root for full license information.

#include <stdlib.h>
#include <stdint.h>
#include <inttypes.h>

#include "windows.h"

#include "testrunnerswitcher.h"

#include "macro_utils/macro_utils.h"

#include "c_logging/logger.h"

#include "c_pal/gballoc_hl.h"
#include "c_pal/gballoc_hl_redirect.h"
#include "c_pal/execution_engine.h"
#include "c_pal/interlocked.h"
#include "c_pal/sync.h"
#include "c_pal/thandle.h" // IWYU pragma: keep
#include "c_pal/thandle_ll.h"
#include "c_pal/threadpool.h"
#include "c_pal/timer.h"

/* Chaos test for timers whose only reference is released by their own callback while threadpool_timer_restart arms
them. The test thread keeps starting such timers and restarting them to fire at once. The process runs on one processor
and the test thread at idle priority, so each clock tick that fires the armed timers preempts the test thread wherever
it is, sometimes in threadpool_timer_restart after it armed a timer and before it is done with it, and the callbacks
run before the test thread does. The test checks that every callback runs and nothing crashes or hangs. Using a freed
timer does not always crash: it does when freed memory is not accessible, for example under Application Verifier with
full page heap. */

#define CHAOS_TEST_DURATION_MS 20000
#define CHAOS_TIMERS_PER_BATCH 50000
#define CHAOS_WAIT_TIMEOUT_MS 60000

TEST_DEFINE_ENUM_TYPE(WAIT_ON_ADDRESS_RESULT, WAIT_ON_ADDRESS_RESULT_VALUES);

static DWORD_PTR g_process_affinity_mask;
static int g_thread_priority;

// THANDLE(T) is a const pointer, so it is kept in a struct to be writable
typedef struct CHAOS_TIMER_CONTEXT_TAG
{
    THANDLE(THREADPOOL_TIMER) timer;
    volatile_atomic int64_t* released_count;
} CHAOS_TIMER_CONTEXT;

static void chaos_timer_callback(void* context)
{
    CHAOS_TIMER_CONTEXT* timer_context = context;
    volatile_atomic int64_t* released_count = timer_context->released_count;

    // the context holds the only reference: this frees the timer unless threadpool_timer_restart still holds one
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer_context->timer, NULL);

    (void)interlocked_increment_64(released_count);
    wake_by_address_single_64(released_count);
}

static void wait_for_released_count(volatile_atomic int64_t* released_count, int64_t expected_released_count)
{
    int64_t current_released_count;
    while ((current_released_count = interlocked_add_64(released_count, 0)) < expected_released_count)
    {
        ASSERT_ARE_EQUAL(WAIT_ON_ADDRESS_RESULT, WAIT_ON_ADDRESS_OK, wait_on_address_64(released_count, current_released_count, CHAOS_WAIT_TIMEOUT_MS),
            "timed out waiting for the timer callbacks, %" PRId64 " of %" PRId64 " ran", current_released_count, expected_released_count);
    }
}

BEGIN_TEST_SUITE(TEST_SUITE_NAME_FROM_CMAKE)

TEST_SUITE_INITIALIZE(suite_init)
{
    ASSERT_ARE_EQUAL(int, 0, gballoc_hl_init(NULL, NULL));
}

TEST_SUITE_CLEANUP(suite_cleanup)
{
    gballoc_hl_deinit();
}

TEST_FUNCTION_INITIALIZE(method_init)
{
    DWORD_PTR system_affinity_mask;
    ASSERT_IS_TRUE(GetProcessAffinityMask(GetCurrentProcess(), &g_process_affinity_mask, &system_affinity_mask));
    g_thread_priority = GetThreadPriority(GetCurrentThread());
    ASSERT_ARE_NOT_EQUAL(int, THREAD_PRIORITY_ERROR_RETURN, g_thread_priority);
}

TEST_FUNCTION_CLEANUP(method_cleanup)
{
    ASSERT_IS_TRUE(SetThreadPriority(GetCurrentThread(), g_thread_priority));
    ASSERT_IS_TRUE(SetProcessAffinityMask(GetCurrentProcess(), g_process_affinity_mask));
}

TEST_FUNCTION(timer_callbacks_releasing_their_timers_while_threadpool_timer_restart_arms_them_chaos)
{
    // arrange
    // the lowest processor the process can run on
    ASSERT_IS_TRUE(SetProcessAffinityMask(GetCurrentProcess(), g_process_affinity_mask & (~g_process_affinity_mask + 1)));
    ASSERT_IS_TRUE(SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_IDLE));

    EXECUTION_ENGINE_PARAMETERS execution_engine_parameters = { 1, 0 };
    EXECUTION_ENGINE_HANDLE execution_engine = execution_engine_create(&execution_engine_parameters);
    ASSERT_IS_NOT_NULL(execution_engine);

    THANDLE(THREADPOOL) threadpool = threadpool_create(execution_engine);
    ASSERT_IS_NOT_NULL(threadpool);

    CHAOS_TIMER_CONTEXT* timer_contexts = malloc(CHAOS_TIMERS_PER_BATCH * sizeof(CHAOS_TIMER_CONTEXT));
    ASSERT_IS_NOT_NULL(timer_contexts);

    volatile_atomic int64_t released_count;
    (void)interlocked_exchange_64(&released_count, 0);
    int64_t restart_count = 0;
    double end_time_ms = timer_global_get_elapsed_ms() + CHAOS_TEST_DURATION_MS;

    // act
    while (timer_global_get_elapsed_ms() < end_time_ms)
    {
        for (uint32_t i = 0; i < CHAOS_TIMERS_PER_BATCH; i++)
        {
            timer_contexts[i].released_count = &released_count;

            // started with the longest delay, so that it only fires once threadpool_timer_restart arms it again
            THANDLE(THREADPOOL_TIMER) timer = threadpool_timer_start(threadpool, UINT32_MAX, 0, chaos_timer_callback, &timer_contexts[i]);
            ASSERT_IS_NOT_NULL(timer);
            THANDLE_INITIALIZE_MOVE(THREADPOOL_TIMER)(&timer_contexts[i].timer, &timer);
        }

        // back to back, so that the clock ticks that fire the timers find this thread in threadpool_timer_restart
        for (uint32_t i = 0; i < CHAOS_TIMERS_PER_BATCH; i++)
        {
            (void)threadpool_timer_restart(timer_contexts[i].timer, 0, 0);
        }
        restart_count += CHAOS_TIMERS_PER_BATCH;

        wait_for_released_count(&released_count, restart_count);
    }

    // assert
    LogInfo("restarted %" PRId64 " timers, whose callbacks released %" PRId64 " of them", restart_count, interlocked_add_64(&released_count, 0));
    ASSERT_ARE_EQUAL(int64_t, restart_count, interlocked_add_64(&released_count, 0));

    // cleanup
    free(timer_contexts);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
    execution_engine_dec_ref(execution_engine);
}

END_TEST_SUITE(TEST_SUITE_NAME_FROM_CMAKE)
