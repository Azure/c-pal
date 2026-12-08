// Copyright (c) Microsoft. All rights reserved.
// Licensed under the MIT license. See LICENSE file in the project root for full license information.

#include <stdbool.h>
#include <stdint.h>

#include "testrunnerswitcher.h"

#include "macro_utils/macro_utils.h"

#include "c_pal/gballoc_hl.h"
#include "c_pal/execution_engine.h"
#include "c_pal/interlocked.h"
#include "c_pal/interlocked_hl.h"
#include "c_pal/thandle.h" // IWYU pragma: keep
#include "c_pal/thandle_ll.h"
#include "c_pal/threadpool.h"

#include "threadpool_timer_race_int_hooks.h"

/* These tests run the threadpool of the platform with real timers, but with the timer functions it calls wrapped (see
threadpool_timer_race_int_win32.c and threadpool_timer_race_int_linux.c). The hooks below make a timer callback run
at the point of a race:
- after threadpool_timer_restart armed the timer and before it releases the timer lock,
- while threadpool_timer_cancel waits for the running callback.
The callback releases the only reference the test holds. The timer must not be disposed (closed and freed) until the
function that uses it is done with it.
A last test makes a callback restart its own timer while the release of the last reference waits for that callback.
The timer must then be disposed once. */

#define TIMER_WAIT_TIMEOUT_MS 10000

TEST_DEFINE_ENUM_TYPE(INTERLOCKED_HL_RESULT, INTERLOCKED_HL_RESULT_VALUES);

static struct
{
    // the next time a timer is armed, the hooks hold it until its callback released it
    volatile_atomic int32_t hold_next_arm;
    // the next time the callbacks of a timer are waited for, the hooks hold it until its callback released it
    volatile_atomic int32_t hold_next_wait;
    // the next time the callbacks of a timer are waited for, the hooks only tell the callback
    volatile_atomic int32_t notify_next_wait;
    // the timer being armed by the call the hooks hold
    void* volatile_atomic arming_held_timer;
    void* volatile_atomic held_timer;
    volatile_atomic int32_t held_timer_waiting_for_callbacks;
    volatile_atomic int32_t held_timer_released_by_callback;
    volatile_atomic int32_t held_timer_close_count;
} g_hooks;

// THANDLE(T) is a const pointer, so it is kept in a struct to be writable
typedef struct TIMER_CONTEXT_TAG
{
    THANDLE(THREADPOOL_TIMER) timer;
    volatile_atomic int32_t callback_started;
    int restart_result;
} TIMER_CONTEXT;

static bool is_held_timer(void* timer)
{
    return (interlocked_compare_exchange_pointer(&g_hooks.held_timer, NULL, NULL) == timer);
}

static void wait_for_the_callback_to_release_the_held_timer(void)
{
    ASSERT_ARE_EQUAL(INTERLOCKED_HL_RESULT, INTERLOCKED_HL_OK, InterlockedHL_WaitForValue(&g_hooks.held_timer_released_by_callback, 1, TIMER_WAIT_TIMEOUT_MS));
    ASSERT_ARE_EQUAL(int32_t, 0, interlocked_add(&g_hooks.held_timer_close_count, 0), "the timer was disposed while it was still in use");
}

void threadpool_timer_race_int_before_arming_timer(void* timer)
{
    if (interlocked_compare_exchange(&g_hooks.hold_next_arm, 0, 1) == 1)
    {
        (void)interlocked_exchange_pointer(&g_hooks.held_timer, timer);
        (void)interlocked_exchange_pointer(&g_hooks.arming_held_timer, timer);
    }
    else
    {
        // nothing to do, not the call under test
    }
}

void threadpool_timer_race_int_after_arming_timer(void* timer)
{
    if (interlocked_compare_exchange_pointer(&g_hooks.arming_held_timer, NULL, timer) == timer)
    {
        // armed and still in use by the caller: let the callback run now
        wait_for_the_callback_to_release_the_held_timer();
    }
    else
    {
        // nothing to do, not the call under test
    }
}

void threadpool_timer_race_int_before_waiting_for_timer_callbacks(void* timer)
{
    if (interlocked_compare_exchange(&g_hooks.hold_next_wait, 0, 1) == 1)
    {
        (void)interlocked_exchange_pointer(&g_hooks.held_timer, timer);

        // waiting for the running callback: let it release the timer now
        ASSERT_ARE_EQUAL(INTERLOCKED_HL_RESULT, INTERLOCKED_HL_OK, InterlockedHL_SetAndWake(&g_hooks.held_timer_waiting_for_callbacks, 1));
        wait_for_the_callback_to_release_the_held_timer();
    }
    else if (interlocked_compare_exchange(&g_hooks.notify_next_wait, 0, 1) == 1)
    {
        (void)interlocked_exchange_pointer(&g_hooks.held_timer, timer);

        // waiting for the running callback: let it use the timer now
        ASSERT_ARE_EQUAL(INTERLOCKED_HL_RESULT, INTERLOCKED_HL_OK, InterlockedHL_SetAndWake(&g_hooks.held_timer_waiting_for_callbacks, 1));
    }
    else
    {
        // nothing to do, not the call under test
    }
}

void threadpool_timer_race_int_before_closing_timer(void* timer)
{
    if (is_held_timer(timer))
    {
        (void)interlocked_increment(&g_hooks.held_timer_close_count);
    }
    else
    {
        // nothing to do, not the timer under test
    }
}

static void release_the_timer(TIMER_CONTEXT* timer_context)
{
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer_context->timer, NULL);
    ASSERT_ARE_EQUAL(INTERLOCKED_HL_RESULT, INTERLOCKED_HL_OK, InterlockedHL_SetAndWake(&g_hooks.held_timer_released_by_callback, 1));
}

static void timer_work_function_that_releases_its_timer(void* context)
{
    release_the_timer(context);
}

static void timer_work_function_that_releases_its_timer_while_it_is_cancelled(void* context)
{
    TIMER_CONTEXT* timer_context = context;

    ASSERT_ARE_EQUAL(INTERLOCKED_HL_RESULT, INTERLOCKED_HL_OK, InterlockedHL_SetAndWake(&timer_context->callback_started, 1));
    ASSERT_ARE_EQUAL(INTERLOCKED_HL_RESULT, INTERLOCKED_HL_OK, InterlockedHL_WaitForValue(&g_hooks.held_timer_waiting_for_callbacks, 1, TIMER_WAIT_TIMEOUT_MS));

    release_the_timer(timer_context);
}

static void timer_work_function_that_restarts_its_timer_while_it_is_released(void* context)
{
    TIMER_CONTEXT* timer_context = context;

    ASSERT_ARE_EQUAL(INTERLOCKED_HL_RESULT, INTERLOCKED_HL_OK, InterlockedHL_SetAndWake(&timer_context->callback_started, 1));
    ASSERT_ARE_EQUAL(INTERLOCKED_HL_RESULT, INTERLOCKED_HL_OK, InterlockedHL_WaitForValue(&g_hooks.held_timer_waiting_for_callbacks, 1, TIMER_WAIT_TIMEOUT_MS));

    // the context still has the timer: the release on the test thread waits for this callback before it clears it
    timer_context->restart_result = threadpool_timer_restart(timer_context->timer, UINT32_MAX, 0);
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
    (void)interlocked_exchange(&g_hooks.hold_next_arm, 0);
    (void)interlocked_exchange(&g_hooks.hold_next_wait, 0);
    (void)interlocked_exchange(&g_hooks.notify_next_wait, 0);
    (void)interlocked_exchange_pointer(&g_hooks.arming_held_timer, NULL);
    (void)interlocked_exchange_pointer(&g_hooks.held_timer, NULL);
    (void)interlocked_exchange(&g_hooks.held_timer_waiting_for_callbacks, 0);
    (void)interlocked_exchange(&g_hooks.held_timer_released_by_callback, 0);
    (void)interlocked_exchange(&g_hooks.held_timer_close_count, 0);
}

TEST_FUNCTION_CLEANUP(method_cleanup)
{
}

TEST_FUNCTION(a_timer_callback_releasing_the_last_reference_before_threadpool_timer_restart_releases_the_lock_does_not_dispose_the_timer_until_restart_is_done)
{
    // arrange
    EXECUTION_ENGINE_PARAMETERS execution_engine_parameters = { 1, 0 };
    EXECUTION_ENGINE_HANDLE execution_engine = execution_engine_create(&execution_engine_parameters);
    ASSERT_IS_NOT_NULL(execution_engine);

    THANDLE(THREADPOOL) threadpool = threadpool_create(execution_engine);
    ASSERT_IS_NOT_NULL(threadpool);

    TIMER_CONTEXT timer_context;

    // started with the longest delay, so that it only fires once threadpool_timer_restart arms it again
    THANDLE(THREADPOOL_TIMER) timer = threadpool_timer_start(threadpool, UINT32_MAX, 0, timer_work_function_that_releases_its_timer, &timer_context);
    ASSERT_IS_NOT_NULL(timer);
    // the context holds the only reference, like the retry timer of a call in the ELS block store retry client
    THANDLE_INITIALIZE_MOVE(THREADPOOL_TIMER)(&timer_context.timer, &timer);

    (void)interlocked_exchange(&g_hooks.hold_next_arm, 1);

    // act
    int result = threadpool_timer_restart(timer_context.timer, 0, 0);

    // assert
    ASSERT_ARE_EQUAL(int, 0, result);
    ASSERT_IS_NULL(timer_context.timer);
    // disposed when threadpool_timer_restart released its own reference
    ASSERT_ARE_EQUAL(int32_t, 1, interlocked_add(&g_hooks.held_timer_close_count, 0));

    // cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
    execution_engine_dec_ref(execution_engine);
}

TEST_FUNCTION(a_timer_callback_releasing_the_last_reference_while_threadpool_timer_cancel_waits_for_it_does_not_dispose_the_timer_until_cancel_is_done)
{
    // arrange
    EXECUTION_ENGINE_PARAMETERS execution_engine_parameters = { 1, 0 };
    EXECUTION_ENGINE_HANDLE execution_engine = execution_engine_create(&execution_engine_parameters);
    ASSERT_IS_NOT_NULL(execution_engine);

    THANDLE(THREADPOOL) threadpool = threadpool_create(execution_engine);
    ASSERT_IS_NOT_NULL(threadpool);

    TIMER_CONTEXT timer_context;
    (void)interlocked_exchange(&timer_context.callback_started, 0);

    THANDLE(THREADPOOL_TIMER) timer = threadpool_timer_start(threadpool, 0, 0, timer_work_function_that_releases_its_timer_while_it_is_cancelled, &timer_context);
    ASSERT_IS_NOT_NULL(timer);
    // the context holds the only reference
    THANDLE_INITIALIZE_MOVE(THREADPOOL_TIMER)(&timer_context.timer, &timer);
    ASSERT_ARE_EQUAL(INTERLOCKED_HL_RESULT, INTERLOCKED_HL_OK, InterlockedHL_WaitForValue(&timer_context.callback_started, 1, TIMER_WAIT_TIMEOUT_MS));

    (void)interlocked_exchange(&g_hooks.hold_next_wait, 1);

    // act
    threadpool_timer_cancel(timer_context.timer);

    // assert
    ASSERT_IS_NULL(timer_context.timer);
    // disposed when threadpool_timer_cancel released its own reference
    ASSERT_ARE_EQUAL(int32_t, 1, interlocked_add(&g_hooks.held_timer_close_count, 0));

    // cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
    execution_engine_dec_ref(execution_engine);
}

TEST_FUNCTION(a_timer_callback_restarting_its_timer_while_the_last_reference_is_released_does_not_dispose_the_timer_again)
{
    // arrange
    EXECUTION_ENGINE_PARAMETERS execution_engine_parameters = { 1, 0 };
    EXECUTION_ENGINE_HANDLE execution_engine = execution_engine_create(&execution_engine_parameters);
    ASSERT_IS_NOT_NULL(execution_engine);

    THANDLE(THREADPOOL) threadpool = threadpool_create(execution_engine);
    ASSERT_IS_NOT_NULL(threadpool);

    TIMER_CONTEXT timer_context;
    (void)interlocked_exchange(&timer_context.callback_started, 0);
    timer_context.restart_result = MU_FAILURE;

    THANDLE(THREADPOOL_TIMER) timer = threadpool_timer_start(threadpool, 0, 0, timer_work_function_that_restarts_its_timer_while_it_is_released, &timer_context);
    ASSERT_IS_NOT_NULL(timer);
    THANDLE_INITIALIZE_MOVE(THREADPOOL_TIMER)(&timer_context.timer, &timer);
    ASSERT_ARE_EQUAL(INTERLOCKED_HL_RESULT, INTERLOCKED_HL_OK, InterlockedHL_WaitForValue(&timer_context.callback_started, 1, TIMER_WAIT_TIMEOUT_MS));

    (void)interlocked_exchange(&g_hooks.notify_next_wait, 1);

    // act
    // waits for the callback, which restarts the timer
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer_context.timer, NULL);

    // assert
    ASSERT_ARE_EQUAL(int, 0, timer_context.restart_result);
    ASSERT_ARE_EQUAL(int32_t, 1, interlocked_add(&g_hooks.held_timer_close_count, 0));

    // cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
    execution_engine_dec_ref(execution_engine);
}

END_TEST_SUITE(TEST_SUITE_NAME_FROM_CMAKE)
