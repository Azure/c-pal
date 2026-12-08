// Copyright (c) Microsoft. All rights reserved.

#include "threadpool_linux_ut_pch.h"

#define TEST_START_DELAY_MS 42
#define TEST_TIMER_PERIOD_MS 2000
#define TEST_WAIT_TIMEOUT_S 30

static EXECUTION_ENGINE_HANDLE test_execution_engine = (EXECUTION_ENGINE_HANDLE)0x4243;
static EXECUTION_ENGINE_LINUX_WORK_HANDLE test_work = (EXECUTION_ENGINE_LINUX_WORK_HANDLE)0x4244;
static EXECUTION_ENGINE_LINUX_TIMER_HANDLE test_timer = (EXECUTION_ENGINE_LINUX_TIMER_HANDLE)0x4245;
static void* test_work_function_context = (void*)0x4246;
static void* test_work_function_context_2 = (void*)0x4247;

static EXECUTION_ENGINE_LINUX_WORK_FUNCTION captured_work_function;
static void* captured_work_function_context;
static EXECUTION_ENGINE_LINUX_WORK_FUNCTION captured_timer_function;
static void* captured_timer_function_context;
static volatile_atomic int32_t* captured_outstanding_callback_count;
static SRW_LOCK_LL* captured_timer_lock;
static int32_t outstanding_callback_count_seen_by_work_function;

typedef struct RELEASE_TIMER_AND_THREADPOOL_CONTEXT_TAG
{
    THANDLE(THREADPOOL) threadpool;
    THANDLE(THREADPOOL_TIMER) timer;
    pthread_t release_threadpool_thread;
    bool release_threadpool_thread_created;
} RELEASE_TIMER_AND_THREADPOOL_CONTEXT;

typedef enum DISPOSE_WAIT_HOOK_MODE_TAG
{
    DISPOSE_WAIT_HOOK_MODE_RETURN_OK,
    DISPOSE_WAIT_HOOK_MODE_RUN_OUTSTANDING_CALLBACK,
    DISPOSE_WAIT_HOOK_MODE_WAIT_FOR_TIMER_CALLBACK_THREAD
} DISPOSE_WAIT_HOOK_MODE;

static DISPOSE_WAIT_HOOK_MODE dispose_wait_hook_mode;
static EXECUTION_ENGINE_LINUX_WORK_FUNCTION outstanding_callback_to_run_while_dispose_waits;
static void* outstanding_callback_context_to_run_while_dispose_waits;

static pthread_mutex_t dispose_wait_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t dispose_wait_cond = PTHREAD_COND_INITIALIZER;
static bool threadpool_dispose_is_waiting;
static bool timer_callback_returned;
static int32_t outstanding_callback_count_when_dispose_starts_waiting;
static int32_t outstanding_callback_count_when_dispose_stops_waiting;

MU_DEFINE_ENUM_STRINGS(UMOCK_C_ERROR_CODE, UMOCK_C_ERROR_CODE_VALUES)

IMPLEMENT_UMOCK_C_ENUM_TYPE(INTERLOCKED_HL_RESULT, INTERLOCKED_HL_RESULT_VALUES);

static void on_umock_c_error(UMOCK_C_ERROR_CODE error_code)
{
    ASSERT_FAIL("umock_c reported error :%" PRI_MU_ENUM "", MU_ENUM_VALUE(UMOCK_C_ERROR_CODE, error_code));
}

static int32_t get_outstanding_callback_count(void)
{
    return real_interlocked_add(captured_outstanding_callback_count, 0);
}

MOCK_FUNCTION_WITH_CODE(, void, test_work_function, void*, context)
    outstanding_callback_count_seen_by_work_function = (captured_outstanding_callback_count == NULL) ? -1 : get_outstanding_callback_count();
MOCK_FUNCTION_END()

static void test_work_function_releasing_its_timer(void* context)
{
    THANDLE(THREADPOOL_TIMER)* timer = context;
    THANDLE_ASSIGN(THREADPOOL_TIMER)(timer, NULL);
}

static void test_work_function_cancelling_its_timer(void* context)
{
    THANDLE(THREADPOOL_TIMER)* timer = context;
    threadpool_timer_cancel(*timer);
}

static void test_work_function_restarting_its_timer(void* context)
{
    THANDLE(THREADPOOL_TIMER)* timer = context;
    ASSERT_ARE_EQUAL(int, 0, threadpool_timer_restart(*timer, 0, 0));
}

static void test_work_function_cancelling_and_restarting_its_timer(void* context)
{
    THANDLE(THREADPOOL_TIMER)* timer = context;
    threadpool_timer_cancel(*timer);
    ASSERT_ARE_EQUAL(int, 0, threadpool_timer_restart(*timer, 0, 0));
}

typedef struct TIMER_REPLACED_FROM_CALLBACK_CONTEXT_TAG
{
    THANDLE(THREADPOOL) threadpool;
    THANDLE(THREADPOOL_TIMER) timer;
    THANDLE(THREADPOOL_TIMER) new_timer;
} TIMER_REPLACED_FROM_CALLBACK_CONTEXT;

static void* freed_block_to_reuse;

static void hook_free_keeping_the_block(void* ptr)
{
    freed_block_to_reuse = ptr;
}

static void* hook_malloc_reusing_the_freed_block(size_t size)
{
    void* result;
    if (freed_block_to_reuse == NULL)
    {
        result = real_gballoc_hl_malloc(size);
    }
    else
    {
        result = freed_block_to_reuse;
        freed_block_to_reuse = NULL;
    }
    return result;
}

static void test_work_function_releasing_its_timer_and_restarting_a_new_one(void* context)
{
    TIMER_REPLACED_FROM_CALLBACK_CONTEXT* replace_context = context;

    THANDLE_ASSIGN(THREADPOOL_TIMER)(&replace_context->timer, NULL);

    // the malloc and free hooks of the test give the new timer the memory of the released one
    THANDLE(THREADPOOL_TIMER) new_timer = threadpool_timer_start(replace_context->threadpool, TEST_START_DELAY_MS, TEST_TIMER_PERIOD_MS, test_work_function, test_work_function_context);
    ASSERT_IS_NOT_NULL(new_timer);
    THANDLE_INITIALIZE_MOVE(THREADPOOL_TIMER)(&replace_context->new_timer, &new_timer);
    ASSERT_ARE_EQUAL(int, 0, threadpool_timer_restart(replace_context->new_timer, 0, 0));
}

// THANDLE(T) is a const pointer, so it is kept in a struct to be writable
static struct
{
    THANDLE(THREADPOOL_TIMER) timer;
} timer_released_by_callback;

static void hook_execution_engine_linux_set_timer_callback_releases_timer(EXECUTION_ENGINE_LINUX_TIMER_HANDLE timer, uint32_t start_delay_ms, uint32_t timer_period_ms)
{
    (void)timer;
    (void)start_delay_ms;
    (void)timer_period_ms;
    // the armed timer fires and its callback releases the reference held by the test
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer_released_by_callback.timer, NULL);
}

static void hook_execution_engine_linux_wait_for_timer_callback_releases_timer(EXECUTION_ENGINE_LINUX_TIMER_HANDLE timer, bool cancel_pending)
{
    (void)timer;
    (void)cancel_pending;
    // the running callback releases the reference held by the test
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer_released_by_callback.timer, NULL);
}

static void get_wait_deadline(struct timespec* deadline)
{
    (void)clock_gettime(CLOCK_REALTIME, deadline);
    deadline->tv_sec += TEST_WAIT_TIMEOUT_S;
}

static INTERLOCKED_HL_RESULT wait_for_value_while_running_the_outstanding_callback(int32_t volatile_atomic* address_to_check, int32_t value_to_wait)
{
    // The outstanding callback runs, as it would on a worker thread, while threadpool_dispose waits for it
    outstanding_callback_count_when_dispose_starts_waiting = real_interlocked_add(address_to_check, 0);
    outstanding_callback_to_run_while_dispose_waits(outstanding_callback_context_to_run_while_dispose_waits);
    outstanding_callback_count_when_dispose_stops_waiting = real_interlocked_add(address_to_check, 0);

    return (outstanding_callback_count_when_dispose_stops_waiting == value_to_wait) ? INTERLOCKED_HL_OK : INTERLOCKED_HL_ERROR;
}

static INTERLOCKED_HL_RESULT wait_for_value_and_the_timer_callback_thread(int32_t volatile_atomic* address_to_check, int32_t value_to_wait)
{
    // Runs on the thread releasing the threadpool. Besides waiting for the value, it also waits for the
    // timer callback to return, because umock_c is not thread safe and the callback still makes mocked calls
    struct timespec deadline;
    get_wait_deadline(&deadline);

    (void)pthread_mutex_lock(&dispose_wait_mutex);
    outstanding_callback_count_when_dispose_starts_waiting = real_interlocked_add(address_to_check, 0);
    threadpool_dispose_is_waiting = true;
    (void)pthread_cond_broadcast(&dispose_wait_cond);
    while (
        ((real_interlocked_add(address_to_check, 0) != value_to_wait) || !timer_callback_returned) &&
        (pthread_cond_timedwait(&dispose_wait_cond, &dispose_wait_mutex, &deadline) == 0)
        )
    {
    }
    outstanding_callback_count_when_dispose_stops_waiting = real_interlocked_add(address_to_check, 0);
    (void)pthread_mutex_unlock(&dispose_wait_mutex);

    return (outstanding_callback_count_when_dispose_stops_waiting == value_to_wait) ? INTERLOCKED_HL_OK : INTERLOCKED_HL_ERROR;
}

static INTERLOCKED_HL_RESULT hook_InterlockedHL_WaitForValue(int32_t volatile_atomic* address_to_check, int32_t value_to_wait, uint32_t timeout_ms)
{
    INTERLOCKED_HL_RESULT result;
    (void)timeout_ms;

    switch (dispose_wait_hook_mode)
    {
        case DISPOSE_WAIT_HOOK_MODE_RUN_OUTSTANDING_CALLBACK:
            result = wait_for_value_while_running_the_outstanding_callback(address_to_check, value_to_wait);
            break;
        case DISPOSE_WAIT_HOOK_MODE_WAIT_FOR_TIMER_CALLBACK_THREAD:
            result = wait_for_value_and_the_timer_callback_thread(address_to_check, value_to_wait);
            break;
        case DISPOSE_WAIT_HOOK_MODE_RETURN_OK:
        default:
            result = INTERLOCKED_HL_OK;
            break;
    }

    return result;
}

static void* release_threadpool_thread_func(void* arg)
{
    RELEASE_TIMER_AND_THREADPOOL_CONTEXT* release_context = arg;
    THANDLE_ASSIGN(THREADPOOL)(&release_context->threadpool, NULL);
    return NULL;
}

static void test_work_function_releasing_its_timer_and_the_threadpool(void* context)
{
    RELEASE_TIMER_AND_THREADPOOL_CONTEXT* release_context = context;

    THANDLE_ASSIGN(THREADPOOL_TIMER)(&release_context->timer, NULL);

    release_context->release_threadpool_thread_created = (pthread_create(&release_context->release_threadpool_thread, NULL, release_threadpool_thread_func, release_context) == 0);
    if (!release_context->release_threadpool_thread_created)
    {
        // the test asserts that the thread was created
    }
    else
    {
        // keep the timer callback running until threadpool_dispose waits for it
        struct timespec deadline;
        get_wait_deadline(&deadline);

        (void)pthread_mutex_lock(&dispose_wait_mutex);
        while (
            !threadpool_dispose_is_waiting &&
            (pthread_cond_timedwait(&dispose_wait_cond, &dispose_wait_mutex, &deadline) == 0)
            )
        {
        }
        (void)pthread_mutex_unlock(&dispose_wait_mutex);
    }
}

static void signal_timer_callback_returned(void)
{
    (void)pthread_mutex_lock(&dispose_wait_mutex);
    timer_callback_returned = true;
    (void)pthread_cond_broadcast(&dispose_wait_cond);
    (void)pthread_mutex_unlock(&dispose_wait_mutex);
}

static EXECUTION_ENGINE_LINUX_WORK_HANDLE hook_execution_engine_linux_create_work(EXECUTION_ENGINE_HANDLE execution_engine, EXECUTION_ENGINE_LINUX_WORK_FUNCTION work_function, void* work_function_context)
{
    (void)execution_engine;
    captured_work_function = work_function;
    captured_work_function_context = work_function_context;
    return test_work;
}

static EXECUTION_ENGINE_LINUX_TIMER_HANDLE hook_execution_engine_linux_create_timer(EXECUTION_ENGINE_HANDLE execution_engine, EXECUTION_ENGINE_LINUX_WORK_FUNCTION work_function, void* work_function_context)
{
    (void)execution_engine;
    captured_timer_function = work_function;
    captured_timer_function_context = work_function_context;
    return test_timer;
}

static void setup_threadpool_create_expectations(void)
{
    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_exchange(IGNORED_ARG, 1))
        .CallCannotFail();
    STRICT_EXPECTED_CALL(execution_engine_inc_ref(test_execution_engine));
    STRICT_EXPECTED_CALL(interlocked_exchange(IGNORED_ARG, 0))
        .CaptureArgumentValue_target(&captured_outstanding_callback_count)
        .CallCannotFail();
}

static void setup_threadpool_create_work_item_expectations(void)
{
    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_exchange(IGNORED_ARG, 1))
        .CallCannotFail();
    STRICT_EXPECTED_CALL(execution_engine_linux_create_work(test_execution_engine, IGNORED_ARG, IGNORED_ARG));
}

static void setup_threadpool_timer_start_expectations(uint32_t start_delay_ms, uint32_t timer_period_ms)
{
    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_exchange(IGNORED_ARG, 1))
        .CallCannotFail();
    STRICT_EXPECTED_CALL(srw_lock_ll_init(IGNORED_ARG))
        .CaptureArgumentValue_srw_lock_ll(&captured_timer_lock);
    STRICT_EXPECTED_CALL(execution_engine_linux_create_timer(test_execution_engine, IGNORED_ARG, IGNORED_ARG));
    STRICT_EXPECTED_CALL(execution_engine_linux_set_timer(test_timer, start_delay_ms, timer_period_ms));
}

static THANDLE(THREADPOOL) test_create_threadpool(void)
{
    setup_threadpool_create_expectations();
    THANDLE(THREADPOOL) threadpool = threadpool_create(test_execution_engine);
    ASSERT_IS_NOT_NULL(threadpool);
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    umock_c_reset_all_calls();
    return threadpool;
}

static THANDLE(THREADPOOL_WORK_ITEM) test_create_work_item(THANDLE(THREADPOOL) threadpool, void* work_function_context)
{
    setup_threadpool_create_work_item_expectations();
    THANDLE(THREADPOOL_WORK_ITEM) work_item = threadpool_create_work_item(threadpool, test_work_function, work_function_context);
    ASSERT_IS_NOT_NULL(work_item);
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    umock_c_reset_all_calls();
    return work_item;
}

static void* test_schedule_work(THANDLE(THREADPOOL) threadpool, void* work_function_context)
{
    void* scheduled_work_context;
    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG))
        .CaptureReturn(&scheduled_work_context);
    STRICT_EXPECTED_CALL(execution_engine_linux_create_work(test_execution_engine, IGNORED_ARG, IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_increment(captured_outstanding_callback_count));
    STRICT_EXPECTED_CALL(execution_engine_linux_submit_work(test_work));
    ASSERT_ARE_EQUAL(int, 0, threadpool_schedule_work(threadpool, test_work_function, work_function_context));
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    umock_c_reset_all_calls();
    return scheduled_work_context;
}

static THANDLE(THREADPOOL_TIMER) test_start_timer_with_work_function(THANDLE(THREADPOOL) threadpool, THREADPOOL_WORK_FUNCTION work_function, void* work_function_context)
{
    setup_threadpool_timer_start_expectations(TEST_START_DELAY_MS, TEST_TIMER_PERIOD_MS);
    THANDLE(THREADPOOL_TIMER) timer = threadpool_timer_start(threadpool, TEST_START_DELAY_MS, TEST_TIMER_PERIOD_MS, work_function, work_function_context);
    ASSERT_IS_NOT_NULL(timer);
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    umock_c_reset_all_calls();
    return timer;
}

static THANDLE(THREADPOOL_TIMER) test_start_timer(THANDLE(THREADPOOL) threadpool, void* work_function_context)
{
    return test_start_timer_with_work_function(threadpool, test_work_function, work_function_context);
}

static void setup_threadpool_timer_dispose_expectations(void)
{
    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));
    STRICT_EXPECTED_CALL(execution_engine_linux_disassociate_current_thread_from_timer(test_timer));
    STRICT_EXPECTED_CALL(execution_engine_linux_cancel_timer(test_timer));
    STRICT_EXPECTED_CALL(execution_engine_linux_wait_for_timer(test_timer, true));
    STRICT_EXPECTED_CALL(execution_engine_linux_close_timer(test_timer));
    STRICT_EXPECTED_CALL(srw_lock_ll_deinit(captured_timer_lock));
    STRICT_EXPECTED_CALL(free(IGNORED_ARG));
}

static void setup_threadpool_timer_cancel_from_its_callback_expectations(void)
{
    STRICT_EXPECTED_CALL(execution_engine_linux_disassociate_current_thread_from_timer(test_timer));
    STRICT_EXPECTED_CALL(srw_lock_ll_acquire_exclusive(captured_timer_lock));
    STRICT_EXPECTED_CALL(execution_engine_linux_cancel_timer(test_timer));
    STRICT_EXPECTED_CALL(execution_engine_linux_wait_for_timer(test_timer, true));
    STRICT_EXPECTED_CALL(srw_lock_ll_release_exclusive(captured_timer_lock));
}

static void setup_threadpool_timer_cancel_expectations(void)
{
    STRICT_EXPECTED_CALL(interlocked_increment(IGNORED_ARG));
    setup_threadpool_timer_cancel_from_its_callback_expectations();
    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));
}

static void test_cancel_timer(THANDLE(THREADPOOL_TIMER) timer)
{
    setup_threadpool_timer_cancel_expectations();
    threadpool_timer_cancel(timer);
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    umock_c_reset_all_calls();
}

BEGIN_TEST_SUITE(TEST_SUITE_NAME_FROM_CMAKE)

TEST_SUITE_INITIALIZE(suite_init)
{
    ASSERT_ARE_EQUAL(int, 0, real_gballoc_hl_init(NULL, NULL));

    ASSERT_ARE_EQUAL(int, 0, umock_c_init(on_umock_c_error), "umock_c_init failed");
    ASSERT_ARE_EQUAL(int, 0, umocktypes_stdint_register_types(), "umocktypes_stdint_register_types failed");
    ASSERT_ARE_EQUAL(int, 0, umocktypes_bool_register_types(), "umocktypes_bool_register_types failed");

    REGISTER_GBALLOC_HL_GLOBAL_MOCK_HOOK();
    REGISTER_GLOBAL_MOCK_FAIL_RETURN(malloc, NULL);
    REGISTER_INTERLOCKED_GLOBAL_MOCK_HOOK();
    REGISTER_SRW_LOCK_LL_GLOBAL_MOCK_HOOK();

    REGISTER_GLOBAL_MOCK_HOOK(execution_engine_linux_create_work, hook_execution_engine_linux_create_work);
    REGISTER_GLOBAL_MOCK_FAIL_RETURN(execution_engine_linux_create_work, NULL);
    REGISTER_GLOBAL_MOCK_HOOK(execution_engine_linux_create_timer, hook_execution_engine_linux_create_timer);
    REGISTER_GLOBAL_MOCK_FAIL_RETURN(execution_engine_linux_create_timer, NULL);
    REGISTER_GLOBAL_MOCK_HOOK(InterlockedHL_WaitForValue, hook_InterlockedHL_WaitForValue);

    REGISTER_UMOCK_ALIAS_TYPE(EXECUTION_ENGINE_HANDLE, void*);
    REGISTER_UMOCK_ALIAS_TYPE(EXECUTION_ENGINE_LINUX_WORK_HANDLE, void*);
    REGISTER_UMOCK_ALIAS_TYPE(EXECUTION_ENGINE_LINUX_TIMER_HANDLE, void*);
    REGISTER_UMOCK_ALIAS_TYPE(EXECUTION_ENGINE_LINUX_WORK_FUNCTION, void*);

    REGISTER_TYPE(INTERLOCKED_HL_RESULT, INTERLOCKED_HL_RESULT);
}

TEST_SUITE_CLEANUP(suite_cleanup)
{
    umock_c_deinit();

    real_gballoc_hl_deinit();
}

TEST_FUNCTION_INITIALIZE(method_init)
{
    umock_c_reset_all_calls();
    ASSERT_ARE_EQUAL(int, 0, umock_c_negative_tests_init(), "umock_c_negative_tests_init failed");

    captured_work_function = NULL;
    captured_work_function_context = NULL;
    captured_timer_function = NULL;
    captured_timer_function_context = NULL;
    captured_outstanding_callback_count = NULL;
    captured_timer_lock = NULL;
    outstanding_callback_count_seen_by_work_function = -1;

    dispose_wait_hook_mode = DISPOSE_WAIT_HOOK_MODE_RETURN_OK;
    outstanding_callback_to_run_while_dispose_waits = NULL;
    outstanding_callback_context_to_run_while_dispose_waits = NULL;
    threadpool_dispose_is_waiting = false;
    timer_callback_returned = false;
    outstanding_callback_count_when_dispose_starts_waiting = -1;
    outstanding_callback_count_when_dispose_stops_waiting = -1;

    REGISTER_GLOBAL_MOCK_HOOK(execution_engine_linux_set_timer, NULL);
    REGISTER_GLOBAL_MOCK_HOOK(execution_engine_linux_wait_for_timer, NULL);
    REGISTER_GBALLOC_HL_GLOBAL_MOCK_HOOK();
    freed_block_to_reuse = NULL;
}

TEST_FUNCTION_CLEANUP(method_cleanup)
{
    umock_c_negative_tests_deinit();
}

/* threadpool_create */

/*Tests_SRS_THREADPOOL_LINUX_42_001: [ If execution_engine is NULL, threadpool_create shall fail and return NULL. ]*/
TEST_FUNCTION(threadpool_create_with_NULL_execution_engine_fails)
{
    ///arrange

    ///act
    THANDLE(THREADPOOL) threadpool = threadpool_create(NULL);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NULL(threadpool);
}

/*Tests_SRS_THREADPOOL_LINUX_42_002: [ threadpool_create shall allocate a new threadpool object with threadpool_dispose as dispose function. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_003: [ threadpool_create shall increment the reference count on execution_engine by calling execution_engine_inc_ref. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_004: [ threadpool_create shall set the count of outstanding callbacks to 0. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_105: [ threadpool_create shall succeed and return the threadpool object. ]*/
TEST_FUNCTION(threadpool_create_succeeds)
{
    ///arrange
    setup_threadpool_create_expectations();

    ///act
    THANDLE(THREADPOOL) threadpool = threadpool_create(test_execution_engine);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NOT_NULL(threadpool);
    ASSERT_ARE_EQUAL(int32_t, 0, get_outstanding_callback_count());

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_005: [ If any error occurs, threadpool_create shall fail and return NULL. ]*/
TEST_FUNCTION(when_underlying_calls_fail_threadpool_create_fails)
{
    ///arrange
    setup_threadpool_create_expectations();

    umock_c_negative_tests_snapshot();

    for (size_t i = 0; i < umock_c_negative_tests_call_count(); i++)
    {
        if (umock_c_negative_tests_can_call_fail(i))
        {
            umock_c_negative_tests_reset();
            umock_c_negative_tests_fail_call(i);

            ///act
            THANDLE(THREADPOOL) threadpool = threadpool_create(test_execution_engine);

            ///assert
            ASSERT_IS_NULL(threadpool, "On failed call %zu", i);
        }
    }
}

/* threadpool_dispose */

/*Tests_SRS_THREADPOOL_LINUX_42_002: [ threadpool_create shall allocate a new threadpool object with threadpool_dispose as dispose function. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_104: [ threadpool_create shall store execution_engine in the threadpool object. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_006: [ threadpool_dispose shall wait for the count of outstanding callbacks to reach 0 by calling InterlockedHL_WaitForValue. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_007: [ threadpool_dispose shall decrement the reference count on the execution engine by calling execution_engine_dec_ref. ]*/
TEST_FUNCTION(threadpool_dispose_waits_for_the_outstanding_callbacks_and_decrements_the_execution_engine_reference_count)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();

    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));
    STRICT_EXPECTED_CALL(InterlockedHL_WaitForValue(captured_outstanding_callback_count, 0, UINT32_MAX));
    STRICT_EXPECTED_CALL(execution_engine_dec_ref(test_execution_engine));
    STRICT_EXPECTED_CALL(free(IGNORED_ARG));

    ///act
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NULL(threadpool);
}

/*Tests_SRS_THREADPOOL_LINUX_42_006: [ threadpool_dispose shall wait for the count of outstanding callbacks to reach 0 by calling InterlockedHL_WaitForValue. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_007: [ threadpool_dispose shall decrement the reference count on the execution engine by calling execution_engine_dec_ref. ]*/
TEST_FUNCTION(when_InterlockedHL_WaitForValue_fails_threadpool_dispose_still_decrements_the_execution_engine_reference_count)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();

    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));
    STRICT_EXPECTED_CALL(InterlockedHL_WaitForValue(captured_outstanding_callback_count, 0, UINT32_MAX))
        .SetReturn(INTERLOCKED_HL_ERROR);
    STRICT_EXPECTED_CALL(execution_engine_dec_ref(test_execution_engine));
    STRICT_EXPECTED_CALL(free(IGNORED_ARG));

    ///act
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NULL(threadpool);
}

/*Tests_SRS_THREADPOOL_LINUX_42_006: [ threadpool_dispose shall wait for the count of outstanding callbacks to reach 0 by calling InterlockedHL_WaitForValue. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_026: [ threadpool_schedule_work shall increment the count of outstanding callbacks by calling interlocked_increment. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_032: [ on_scheduled_work_callback shall decrement the count of outstanding callbacks of the threadpool by calling interlocked_decrement. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_109: [ If the count of outstanding callbacks reached 0, on_scheduled_work_callback shall wake the threads waiting for it by calling wake_by_address_all. ]*/
TEST_FUNCTION(threadpool_dispose_waits_for_the_outstanding_scheduled_work_callback)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    void* scheduled_work_context = test_schedule_work(threadpool, test_work_function_context);
    dispose_wait_hook_mode = DISPOSE_WAIT_HOOK_MODE_RUN_OUTSTANDING_CALLBACK;
    outstanding_callback_to_run_while_dispose_waits = captured_work_function;
    outstanding_callback_context_to_run_while_dispose_waits = captured_work_function_context;

    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));
    STRICT_EXPECTED_CALL(InterlockedHL_WaitForValue(captured_outstanding_callback_count, 0, UINT32_MAX));
    STRICT_EXPECTED_CALL(test_work_function(test_work_function_context));
    STRICT_EXPECTED_CALL(execution_engine_linux_close_work(test_work));
    STRICT_EXPECTED_CALL(free(scheduled_work_context));
    STRICT_EXPECTED_CALL(interlocked_decrement(captured_outstanding_callback_count));
    STRICT_EXPECTED_CALL(wake_by_address_all(captured_outstanding_callback_count));
    STRICT_EXPECTED_CALL(execution_engine_dec_ref(test_execution_engine));
    STRICT_EXPECTED_CALL(free(IGNORED_ARG));

    ///act
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_EQUAL(int32_t, 1, outstanding_callback_count_when_dispose_starts_waiting);
    ASSERT_ARE_EQUAL(int32_t, 1, outstanding_callback_count_seen_by_work_function);
    ASSERT_ARE_EQUAL(int32_t, 0, outstanding_callback_count_when_dispose_stops_waiting);
    ASSERT_IS_NULL(threadpool);
}

/* threadpool_create_work_item */

/*Tests_SRS_THREADPOOL_LINUX_42_008: [ If threadpool is NULL, threadpool_create_work_item shall fail and return NULL. ]*/
TEST_FUNCTION(threadpool_create_work_item_with_NULL_threadpool_fails)
{
    ///arrange

    ///act
    THANDLE(THREADPOOL_WORK_ITEM) work_item = threadpool_create_work_item(NULL, test_work_function, test_work_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NULL(work_item);
}

/*Tests_SRS_THREADPOOL_LINUX_42_009: [ If work_function is NULL, threadpool_create_work_item shall fail and return NULL. ]*/
TEST_FUNCTION(threadpool_create_work_item_with_NULL_work_function_fails)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();

    ///act
    THANDLE(THREADPOOL_WORK_ITEM) work_item = threadpool_create_work_item(threadpool, NULL, test_work_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NULL(work_item);

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_010: [ threadpool_create_work_item shall allocate a THANDLE(THREADPOOL_WORK_ITEM) with threadpool_dispose_work_item as dispose function. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_011: [ threadpool_create_work_item shall create a work object by calling execution_engine_linux_create_work with on_work_item_callback and the work item as context. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_012: [ threadpool_create_work_item shall succeed and return the work item. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_104: [ threadpool_create shall store execution_engine in the threadpool object. ]*/
TEST_FUNCTION(threadpool_create_work_item_succeeds)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    setup_threadpool_create_work_item_expectations();

    ///act
    THANDLE(THREADPOOL_WORK_ITEM) work_item = threadpool_create_work_item(threadpool, test_work_function, test_work_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NOT_NULL(work_item);
    ASSERT_IS_NOT_NULL(captured_work_function);
    ASSERT_ARE_EQUAL(void_ptr, (void*)work_item, captured_work_function_context);

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL_WORK_ITEM)(&work_item, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_013: [ If any error occurs, threadpool_create_work_item shall fail, free the work item and return NULL. ]*/
TEST_FUNCTION(when_execution_engine_linux_create_work_fails_threadpool_create_work_item_frees_the_work_item)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    void* work_item_memory;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG))
        .CaptureReturn(&work_item_memory);
    STRICT_EXPECTED_CALL(interlocked_exchange(IGNORED_ARG, 1));
    STRICT_EXPECTED_CALL(execution_engine_linux_create_work(test_execution_engine, IGNORED_ARG, IGNORED_ARG))
        .SetReturn(NULL);
    STRICT_EXPECTED_CALL(free(IGNORED_ARG))
        .ValidateArgumentValue_ptr(&work_item_memory);

    ///act
    THANDLE(THREADPOOL_WORK_ITEM) work_item = threadpool_create_work_item(threadpool, test_work_function, test_work_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NULL(work_item);

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_013: [ If any error occurs, threadpool_create_work_item shall fail, free the work item and return NULL. ]*/
TEST_FUNCTION(when_underlying_calls_fail_threadpool_create_work_item_fails)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    setup_threadpool_create_work_item_expectations();

    umock_c_negative_tests_snapshot();

    for (size_t i = 0; i < umock_c_negative_tests_call_count(); i++)
    {
        if (umock_c_negative_tests_can_call_fail(i))
        {
            umock_c_negative_tests_reset();
            umock_c_negative_tests_fail_call(i);

            ///act
            THANDLE(THREADPOOL_WORK_ITEM) work_item = threadpool_create_work_item(threadpool, test_work_function, test_work_function_context);

            ///assert
            ASSERT_IS_NULL(work_item, "On failed call %zu", i);
        }
    }

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* on_work_item_callback */

/*Tests_SRS_THREADPOOL_LINUX_42_106: [ threadpool_create_work_item shall store work_function and work_function_context in the work item. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_014: [ on_work_item_callback shall call the work_function of the work item with its work_function_context. ]*/
TEST_FUNCTION(on_work_item_callback_calls_the_work_function)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    THANDLE(THREADPOOL_WORK_ITEM) work_item = test_create_work_item(threadpool, test_work_function_context);

    STRICT_EXPECTED_CALL(test_work_function(test_work_function_context));

    ///act
    captured_work_function(captured_work_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL_WORK_ITEM)(&work_item, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_106: [ threadpool_create_work_item shall store work_function and work_function_context in the work item. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_014: [ on_work_item_callback shall call the work_function of the work item with its work_function_context. ]*/
TEST_FUNCTION(on_work_item_callback_with_NULL_work_function_context_calls_the_work_function)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    THANDLE(THREADPOOL_WORK_ITEM) work_item = test_create_work_item(threadpool, NULL);

    STRICT_EXPECTED_CALL(test_work_function(NULL));

    ///act
    captured_work_function(captured_work_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL_WORK_ITEM)(&work_item, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* threadpool_dispose_work_item */

/*Tests_SRS_THREADPOOL_LINUX_42_010: [ threadpool_create_work_item shall allocate a THANDLE(THREADPOOL_WORK_ITEM) with threadpool_dispose_work_item as dispose function. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_015: [ threadpool_dispose_work_item shall wait for the pending and running callbacks of the work item by calling execution_engine_linux_wait_for_work with cancel_pending set to false. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_016: [ threadpool_dispose_work_item shall close the work object by calling execution_engine_linux_close_work. ]*/
TEST_FUNCTION(threadpool_dispose_work_item_waits_for_the_callbacks_and_closes_the_work)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    THANDLE(THREADPOOL_WORK_ITEM) work_item = test_create_work_item(threadpool, test_work_function_context);

    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));
    STRICT_EXPECTED_CALL(execution_engine_linux_wait_for_work(test_work, false));
    STRICT_EXPECTED_CALL(execution_engine_linux_close_work(test_work));
    STRICT_EXPECTED_CALL(free(IGNORED_ARG));

    ///act
    THANDLE_ASSIGN(THREADPOOL_WORK_ITEM)(&work_item, NULL);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NULL(work_item);

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* threadpool_schedule_work_item */

/*Tests_SRS_THREADPOOL_LINUX_42_017: [ If threadpool is NULL, threadpool_schedule_work_item shall fail and return a non-zero value. ]*/
TEST_FUNCTION(threadpool_schedule_work_item_with_NULL_threadpool_fails)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    THANDLE(THREADPOOL_WORK_ITEM) work_item = test_create_work_item(threadpool, test_work_function_context);

    ///act
    int result = threadpool_schedule_work_item(NULL, work_item);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_NOT_EQUAL(int, 0, result);

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL_WORK_ITEM)(&work_item, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_018: [ If threadpool_work_item is NULL, threadpool_schedule_work_item shall fail and return a non-zero value. ]*/
TEST_FUNCTION(threadpool_schedule_work_item_with_NULL_work_item_fails)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();

    ///act
    int result = threadpool_schedule_work_item(threadpool, NULL);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_NOT_EQUAL(int, 0, result);

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_019: [ threadpool_schedule_work_item shall submit the work object of threadpool_work_item by calling execution_engine_linux_submit_work. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_020: [ threadpool_schedule_work_item shall succeed and return 0. ]*/
TEST_FUNCTION(threadpool_schedule_work_item_succeeds)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    THANDLE(THREADPOOL_WORK_ITEM) work_item = test_create_work_item(threadpool, test_work_function_context);

    STRICT_EXPECTED_CALL(execution_engine_linux_submit_work(test_work));

    ///act
    int result = threadpool_schedule_work_item(threadpool, work_item);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_EQUAL(int, 0, result);

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL_WORK_ITEM)(&work_item, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_019: [ threadpool_schedule_work_item shall submit the work object of threadpool_work_item by calling execution_engine_linux_submit_work. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_020: [ threadpool_schedule_work_item shall succeed and return 0. ]*/
TEST_FUNCTION(threadpool_schedule_work_item_twice_submits_the_work_twice)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    THANDLE(THREADPOOL_WORK_ITEM) work_item = test_create_work_item(threadpool, test_work_function_context);

    STRICT_EXPECTED_CALL(execution_engine_linux_submit_work(test_work));
    STRICT_EXPECTED_CALL(execution_engine_linux_submit_work(test_work));

    ///act
    int result_1 = threadpool_schedule_work_item(threadpool, work_item);
    int result_2 = threadpool_schedule_work_item(threadpool, work_item);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_EQUAL(int, 0, result_1);
    ASSERT_ARE_EQUAL(int, 0, result_2);

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL_WORK_ITEM)(&work_item, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* threadpool_schedule_work */

/*Tests_SRS_THREADPOOL_LINUX_42_021: [ If threadpool is NULL, threadpool_schedule_work shall fail and return a non-zero value. ]*/
TEST_FUNCTION(threadpool_schedule_work_with_NULL_threadpool_fails)
{
    ///arrange

    ///act
    int result = threadpool_schedule_work(NULL, test_work_function, test_work_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_NOT_EQUAL(int, 0, result);
}

/*Tests_SRS_THREADPOOL_LINUX_42_022: [ If work_function is NULL, threadpool_schedule_work shall fail and return a non-zero value. ]*/
TEST_FUNCTION(threadpool_schedule_work_with_NULL_work_function_fails)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();

    ///act
    int result = threadpool_schedule_work(threadpool, NULL, test_work_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_NOT_EQUAL(int, 0, result);
    ASSERT_ARE_EQUAL(int32_t, 0, get_outstanding_callback_count());

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_024: [ threadpool_schedule_work shall allocate a context. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_025: [ threadpool_schedule_work shall create a work object by calling execution_engine_linux_create_work with on_scheduled_work_callback and the context. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_026: [ threadpool_schedule_work shall increment the count of outstanding callbacks by calling interlocked_increment. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_027: [ threadpool_schedule_work shall submit the work object by calling execution_engine_linux_submit_work. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_108: [ threadpool_schedule_work shall succeed and return 0. ]*/
TEST_FUNCTION(threadpool_schedule_work_succeeds)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    void* scheduled_work_context;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG))
        .CaptureReturn(&scheduled_work_context);
    STRICT_EXPECTED_CALL(execution_engine_linux_create_work(test_execution_engine, IGNORED_ARG, IGNORED_ARG))
        .ValidateArgumentValue_work_function_context(&scheduled_work_context);
    STRICT_EXPECTED_CALL(interlocked_increment(captured_outstanding_callback_count));
    STRICT_EXPECTED_CALL(execution_engine_linux_submit_work(test_work));

    ///act
    int result = threadpool_schedule_work(threadpool, test_work_function, test_work_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_EQUAL(int, 0, result);
    ASSERT_IS_NOT_NULL(captured_work_function);
    ASSERT_ARE_EQUAL(int32_t, 1, get_outstanding_callback_count());

    ///cleanup
    captured_work_function(captured_work_function_context);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_023: [ work_function_context shall be allowed to be NULL. ]*/
TEST_FUNCTION(threadpool_schedule_work_with_NULL_work_function_context_succeeds)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(execution_engine_linux_create_work(test_execution_engine, IGNORED_ARG, IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_increment(captured_outstanding_callback_count));
    STRICT_EXPECTED_CALL(execution_engine_linux_submit_work(test_work));

    ///act
    int result = threadpool_schedule_work(threadpool, test_work_function, NULL);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_EQUAL(int, 0, result);
    ASSERT_ARE_EQUAL(int32_t, 1, get_outstanding_callback_count());

    ///cleanup
    captured_work_function(captured_work_function_context);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_028: [ If any error occurs, threadpool_schedule_work shall free the context, fail and return a non-zero value. ]*/
TEST_FUNCTION(when_execution_engine_linux_create_work_fails_threadpool_schedule_work_frees_the_context)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    void* scheduled_work_context;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG))
        .CaptureReturn(&scheduled_work_context);
    STRICT_EXPECTED_CALL(execution_engine_linux_create_work(test_execution_engine, IGNORED_ARG, IGNORED_ARG))
        .SetReturn(NULL);
    STRICT_EXPECTED_CALL(free(IGNORED_ARG))
        .ValidateArgumentValue_ptr(&scheduled_work_context);

    ///act
    int result = threadpool_schedule_work(threadpool, test_work_function, test_work_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_NOT_EQUAL(int, 0, result);
    ASSERT_ARE_EQUAL(int32_t, 0, get_outstanding_callback_count());

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_028: [ If any error occurs, threadpool_schedule_work shall free the context, fail and return a non-zero value. ]*/
TEST_FUNCTION(when_underlying_calls_fail_threadpool_schedule_work_fails)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(execution_engine_linux_create_work(test_execution_engine, IGNORED_ARG, IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_increment(captured_outstanding_callback_count))
        .CallCannotFail();
    STRICT_EXPECTED_CALL(execution_engine_linux_submit_work(test_work));

    umock_c_negative_tests_snapshot();

    for (size_t i = 0; i < umock_c_negative_tests_call_count(); i++)
    {
        if (umock_c_negative_tests_can_call_fail(i))
        {
            umock_c_negative_tests_reset();
            umock_c_negative_tests_fail_call(i);

            ///act
            int result = threadpool_schedule_work(threadpool, test_work_function, test_work_function_context);

            ///assert
            ASSERT_ARE_NOT_EQUAL(int, 0, result, "On failed call %zu", i);
            ASSERT_ARE_EQUAL(int32_t, 0, get_outstanding_callback_count(), "On failed call %zu", i);
        }
    }

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* on_scheduled_work_callback */

/*Tests_SRS_THREADPOOL_LINUX_42_107: [ threadpool_schedule_work shall store the threadpool, work_function and work_function_context in the context. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_029: [ on_scheduled_work_callback shall call work_function with work_function_context. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_030: [ on_scheduled_work_callback shall close the work object by calling execution_engine_linux_close_work. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_031: [ on_scheduled_work_callback shall free the context. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_032: [ on_scheduled_work_callback shall decrement the count of outstanding callbacks of the threadpool by calling interlocked_decrement. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_109: [ If the count of outstanding callbacks reached 0, on_scheduled_work_callback shall wake the threads waiting for it by calling wake_by_address_all. ]*/
TEST_FUNCTION(on_scheduled_work_callback_calls_the_work_function_closes_the_work_frees_the_context_and_wakes_the_waiters)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    void* scheduled_work_context = test_schedule_work(threadpool, test_work_function_context);

    STRICT_EXPECTED_CALL(test_work_function(test_work_function_context));
    STRICT_EXPECTED_CALL(execution_engine_linux_close_work(test_work));
    STRICT_EXPECTED_CALL(free(scheduled_work_context));
    STRICT_EXPECTED_CALL(interlocked_decrement(captured_outstanding_callback_count));
    STRICT_EXPECTED_CALL(wake_by_address_all(captured_outstanding_callback_count));

    ///act
    captured_work_function(captured_work_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_EQUAL(int32_t, 0, get_outstanding_callback_count());

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_107: [ threadpool_schedule_work shall store the threadpool, work_function and work_function_context in the context. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_029: [ on_scheduled_work_callback shall call work_function with work_function_context. ]*/
TEST_FUNCTION(on_scheduled_work_callback_with_NULL_work_function_context_calls_the_work_function)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    void* scheduled_work_context = test_schedule_work(threadpool, NULL);

    STRICT_EXPECTED_CALL(test_work_function(NULL));
    STRICT_EXPECTED_CALL(execution_engine_linux_close_work(test_work));
    STRICT_EXPECTED_CALL(free(scheduled_work_context));
    STRICT_EXPECTED_CALL(interlocked_decrement(captured_outstanding_callback_count));
    STRICT_EXPECTED_CALL(wake_by_address_all(captured_outstanding_callback_count));

    ///act
    captured_work_function(captured_work_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_032: [ on_scheduled_work_callback shall decrement the count of outstanding callbacks of the threadpool by calling interlocked_decrement. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_109: [ If the count of outstanding callbacks reached 0, on_scheduled_work_callback shall wake the threads waiting for it by calling wake_by_address_all. ]*/
TEST_FUNCTION(on_scheduled_work_callback_does_not_wake_when_other_scheduled_work_is_pending)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    void* scheduled_work_context_1 = test_schedule_work(threadpool, test_work_function_context);
    EXECUTION_ENGINE_LINUX_WORK_FUNCTION work_function_1 = captured_work_function;
    void* work_function_context_1 = captured_work_function_context;
    (void)test_schedule_work(threadpool, test_work_function_context_2);
    EXECUTION_ENGINE_LINUX_WORK_FUNCTION work_function_2 = captured_work_function;
    void* work_function_context_2 = captured_work_function_context;
    ASSERT_ARE_EQUAL(int32_t, 2, get_outstanding_callback_count());

    STRICT_EXPECTED_CALL(test_work_function(test_work_function_context));
    STRICT_EXPECTED_CALL(execution_engine_linux_close_work(test_work));
    STRICT_EXPECTED_CALL(free(scheduled_work_context_1));
    STRICT_EXPECTED_CALL(interlocked_decrement(captured_outstanding_callback_count));

    ///act
    work_function_1(work_function_context_1);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_EQUAL(int32_t, 1, get_outstanding_callback_count());

    ///cleanup
    work_function_2(work_function_context_2);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* threadpool_timer_start */

/*Tests_SRS_THREADPOOL_LINUX_42_033: [ If threadpool is NULL, threadpool_timer_start shall fail and return NULL. ]*/
TEST_FUNCTION(threadpool_timer_start_with_NULL_threadpool_fails)
{
    ///arrange

    ///act
    THANDLE(THREADPOOL_TIMER) timer = threadpool_timer_start(NULL, TEST_START_DELAY_MS, TEST_TIMER_PERIOD_MS, test_work_function, test_work_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NULL(timer);
}

/*Tests_SRS_THREADPOOL_LINUX_42_034: [ If work_function is NULL, threadpool_timer_start shall fail and return NULL. ]*/
TEST_FUNCTION(threadpool_timer_start_with_NULL_work_function_fails)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();

    ///act
    THANDLE(THREADPOOL_TIMER) timer = threadpool_timer_start(threadpool, TEST_START_DELAY_MS, TEST_TIMER_PERIOD_MS, NULL, test_work_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NULL(timer);

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_036: [ threadpool_timer_start shall allocate a THANDLE(THREADPOOL_TIMER) with threadpool_timer_dispose as dispose function. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_037: [ threadpool_timer_start shall initialize the lock guarding the timer state by calling srw_lock_ll_init. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_038: [ threadpool_timer_start shall create the timer by calling execution_engine_linux_create_timer with on_timer_callback and the timer as context. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_039: [ threadpool_timer_start shall arm the timer by calling execution_engine_linux_set_timer with start_delay_ms and timer_period_ms. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_040: [ threadpool_timer_start shall succeed and return the timer. ]*/
TEST_FUNCTION(threadpool_timer_start_succeeds)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    setup_threadpool_timer_start_expectations(TEST_START_DELAY_MS, TEST_TIMER_PERIOD_MS);

    ///act
    THANDLE(THREADPOOL_TIMER) timer = threadpool_timer_start(threadpool, TEST_START_DELAY_MS, TEST_TIMER_PERIOD_MS, test_work_function, test_work_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NOT_NULL(timer);
    ASSERT_IS_NOT_NULL(captured_timer_lock);
    ASSERT_IS_NOT_NULL(captured_timer_function);
    ASSERT_ARE_EQUAL(void_ptr, (void*)timer, captured_timer_function_context);

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_039: [ threadpool_timer_start shall arm the timer by calling execution_engine_linux_set_timer with start_delay_ms and timer_period_ms. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_040: [ threadpool_timer_start shall succeed and return the timer. ]*/
TEST_FUNCTION(threadpool_timer_start_with_0_timer_period_ms_succeeds)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    setup_threadpool_timer_start_expectations(TEST_START_DELAY_MS, 0);

    ///act
    THANDLE(THREADPOOL_TIMER) timer = threadpool_timer_start(threadpool, TEST_START_DELAY_MS, 0, test_work_function, test_work_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NOT_NULL(timer);

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_035: [ work_function_context shall be allowed to be NULL. ]*/
TEST_FUNCTION(threadpool_timer_start_with_NULL_work_function_context_succeeds)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    setup_threadpool_timer_start_expectations(TEST_START_DELAY_MS, TEST_TIMER_PERIOD_MS);

    ///act
    THANDLE(THREADPOOL_TIMER) timer = threadpool_timer_start(threadpool, TEST_START_DELAY_MS, TEST_TIMER_PERIOD_MS, test_work_function, NULL);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NOT_NULL(timer);

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_041: [ If any error occurs, threadpool_timer_start shall free the resources it allocated, fail and return NULL. ]*/
TEST_FUNCTION(when_srw_lock_ll_init_fails_threadpool_timer_start_frees_the_timer)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    void* timer_memory;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG))
        .CaptureReturn(&timer_memory);
    STRICT_EXPECTED_CALL(interlocked_exchange(IGNORED_ARG, 1));
    STRICT_EXPECTED_CALL(srw_lock_ll_init(IGNORED_ARG))
        .SetReturn(MU_FAILURE);
    STRICT_EXPECTED_CALL(free(IGNORED_ARG))
        .ValidateArgumentValue_ptr(&timer_memory);

    ///act
    THANDLE(THREADPOOL_TIMER) timer = threadpool_timer_start(threadpool, TEST_START_DELAY_MS, TEST_TIMER_PERIOD_MS, test_work_function, test_work_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NULL(timer);

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_041: [ If any error occurs, threadpool_timer_start shall free the resources it allocated, fail and return NULL. ]*/
TEST_FUNCTION(when_execution_engine_linux_create_timer_fails_threadpool_timer_start_deinitializes_the_lock_and_frees_the_timer)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    void* timer_memory;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG))
        .CaptureReturn(&timer_memory);
    STRICT_EXPECTED_CALL(interlocked_exchange(IGNORED_ARG, 1));
    STRICT_EXPECTED_CALL(srw_lock_ll_init(IGNORED_ARG))
        .CaptureArgumentValue_srw_lock_ll(&captured_timer_lock);
    STRICT_EXPECTED_CALL(execution_engine_linux_create_timer(test_execution_engine, IGNORED_ARG, IGNORED_ARG))
        .SetReturn(NULL);
    STRICT_EXPECTED_CALL(srw_lock_ll_deinit(IGNORED_ARG))
        .ValidateArgumentValue_srw_lock_ll(&captured_timer_lock);
    STRICT_EXPECTED_CALL(free(IGNORED_ARG))
        .ValidateArgumentValue_ptr(&timer_memory);

    ///act
    THANDLE(THREADPOOL_TIMER) timer = threadpool_timer_start(threadpool, TEST_START_DELAY_MS, TEST_TIMER_PERIOD_MS, test_work_function, test_work_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NULL(timer);

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_041: [ If any error occurs, threadpool_timer_start shall free the resources it allocated, fail and return NULL. ]*/
TEST_FUNCTION(when_underlying_calls_fail_threadpool_timer_start_fails)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    setup_threadpool_timer_start_expectations(TEST_START_DELAY_MS, TEST_TIMER_PERIOD_MS);

    umock_c_negative_tests_snapshot();

    for (size_t i = 0; i < umock_c_negative_tests_call_count(); i++)
    {
        if (umock_c_negative_tests_can_call_fail(i))
        {
            umock_c_negative_tests_reset();
            umock_c_negative_tests_fail_call(i);

            ///act
            THANDLE(THREADPOOL_TIMER) timer = threadpool_timer_start(threadpool, TEST_START_DELAY_MS, TEST_TIMER_PERIOD_MS, test_work_function, test_work_function_context);

            ///assert
            ASSERT_IS_NULL(timer, "On failed call %zu", i);
        }
    }

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* on_timer_callback */

/*Tests_SRS_THREADPOOL_LINUX_42_110: [ threadpool_timer_start shall store the threadpool, work_function and work_function_context in the timer. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_112: [ on_timer_callback shall increment the count of outstanding callbacks of the threadpool by calling interlocked_increment. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_042: [ on_timer_callback shall call the work_function of the timer with its work_function_context. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_113: [ After work_function returns, on_timer_callback shall decrement the count of outstanding callbacks of the threadpool by calling interlocked_decrement, without accessing the timer, which work_function can release. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_111: [ If the count of outstanding callbacks reached 0, on_timer_callback shall wake the threads waiting for it by calling wake_by_address_all. ]*/
TEST_FUNCTION(on_timer_callback_counts_the_callback_as_outstanding_while_it_calls_the_work_function)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    THANDLE(THREADPOOL_TIMER) timer = test_start_timer(threadpool, test_work_function_context);

    STRICT_EXPECTED_CALL(interlocked_increment(captured_outstanding_callback_count));
    STRICT_EXPECTED_CALL(test_work_function(test_work_function_context));
    STRICT_EXPECTED_CALL(interlocked_decrement(captured_outstanding_callback_count));
    STRICT_EXPECTED_CALL(wake_by_address_all(captured_outstanding_callback_count));

    ///act
    captured_timer_function(captured_timer_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_EQUAL(int32_t, 1, outstanding_callback_count_seen_by_work_function);
    ASSERT_ARE_EQUAL(int32_t, 0, get_outstanding_callback_count());

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_110: [ threadpool_timer_start shall store the threadpool, work_function and work_function_context in the timer. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_042: [ on_timer_callback shall call the work_function of the timer with its work_function_context. ]*/
TEST_FUNCTION(on_timer_callback_with_NULL_work_function_context_calls_the_work_function)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    THANDLE(THREADPOOL_TIMER) timer = test_start_timer(threadpool, NULL);

    STRICT_EXPECTED_CALL(interlocked_increment(captured_outstanding_callback_count));
    STRICT_EXPECTED_CALL(test_work_function(NULL));
    STRICT_EXPECTED_CALL(interlocked_decrement(captured_outstanding_callback_count));
    STRICT_EXPECTED_CALL(wake_by_address_all(captured_outstanding_callback_count));

    ///act
    captured_timer_function(captured_timer_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_110: [ threadpool_timer_start shall store the threadpool, work_function and work_function_context in the timer. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_112: [ on_timer_callback shall increment the count of outstanding callbacks of the threadpool by calling interlocked_increment. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_113: [ After work_function returns, on_timer_callback shall decrement the count of outstanding callbacks of the threadpool by calling interlocked_decrement, without accessing the timer, which work_function can release. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_111: [ If the count of outstanding callbacks reached 0, on_timer_callback shall wake the threads waiting for it by calling wake_by_address_all. ]*/
TEST_FUNCTION(on_timer_callback_counts_the_callback_on_the_threadpool_the_timer_was_started_on)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    volatile_atomic int32_t* outstanding_callback_count = captured_outstanding_callback_count;
    THANDLE(THREADPOOL_TIMER) timer = test_start_timer(threadpool, test_work_function_context);
    THANDLE(THREADPOOL) other_threadpool = test_create_threadpool();
    ASSERT_ARE_NOT_EQUAL(void_ptr, (void*)outstanding_callback_count, (void*)captured_outstanding_callback_count);

    STRICT_EXPECTED_CALL(interlocked_increment(outstanding_callback_count));
    STRICT_EXPECTED_CALL(test_work_function(test_work_function_context));
    STRICT_EXPECTED_CALL(interlocked_decrement(outstanding_callback_count));
    STRICT_EXPECTED_CALL(wake_by_address_all(outstanding_callback_count));

    ///act
    captured_timer_function(captured_timer_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_EQUAL(int32_t, 0, get_outstanding_callback_count());
    ASSERT_ARE_EQUAL(int32_t, 0, real_interlocked_add(outstanding_callback_count, 0));

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL)(&other_threadpool, NULL);
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_113: [ After work_function returns, on_timer_callback shall decrement the count of outstanding callbacks of the threadpool by calling interlocked_decrement, without accessing the timer, which work_function can release. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_111: [ If the count of outstanding callbacks reached 0, on_timer_callback shall wake the threads waiting for it by calling wake_by_address_all. ]*/
TEST_FUNCTION(on_timer_callback_does_not_wake_when_other_callbacks_are_outstanding)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    THANDLE(THREADPOOL_TIMER) timer = test_start_timer(threadpool, test_work_function_context);
    (void)test_schedule_work(threadpool, test_work_function_context_2);
    EXECUTION_ENGINE_LINUX_WORK_FUNCTION scheduled_work_function = captured_work_function;
    void* scheduled_work_function_context = captured_work_function_context;
    ASSERT_ARE_EQUAL(int32_t, 1, get_outstanding_callback_count());

    STRICT_EXPECTED_CALL(interlocked_increment(captured_outstanding_callback_count));
    STRICT_EXPECTED_CALL(test_work_function(test_work_function_context));
    STRICT_EXPECTED_CALL(interlocked_decrement(captured_outstanding_callback_count));

    ///act
    captured_timer_function(captured_timer_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_EQUAL(int32_t, 2, outstanding_callback_count_seen_by_work_function);
    ASSERT_ARE_EQUAL(int32_t, 1, get_outstanding_callback_count());

    ///cleanup
    scheduled_work_function(scheduled_work_function_context);
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_113: [ After work_function returns, on_timer_callback shall decrement the count of outstanding callbacks of the threadpool by calling interlocked_decrement, without accessing the timer, which work_function can release. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_111: [ If the count of outstanding callbacks reached 0, on_timer_callback shall wake the threads waiting for it by calling wake_by_address_all. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_114: [ threadpool_timer_dispose shall call execution_engine_linux_disassociate_current_thread_from_timer, so that it does not wait for the timer callback running on the current thread. ]*/
TEST_FUNCTION(on_timer_callback_does_not_access_the_timer_after_the_work_function_releases_it)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    THANDLE(THREADPOOL_TIMER) timer;
    THANDLE(THREADPOOL_TIMER) started_timer = test_start_timer_with_work_function(threadpool, test_work_function_releasing_its_timer, (void*)&timer);
    THANDLE_INITIALIZE_MOVE(THREADPOOL_TIMER)(&timer, &started_timer);

    STRICT_EXPECTED_CALL(interlocked_increment(captured_outstanding_callback_count));
    setup_threadpool_timer_dispose_expectations();
    STRICT_EXPECTED_CALL(interlocked_decrement(captured_outstanding_callback_count));
    STRICT_EXPECTED_CALL(wake_by_address_all(captured_outstanding_callback_count));

    ///act
    captured_timer_function(captured_timer_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NULL(timer);
    ASSERT_ARE_EQUAL(int32_t, 0, get_outstanding_callback_count());

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_006: [ threadpool_dispose shall wait for the count of outstanding callbacks to reach 0 by calling InterlockedHL_WaitForValue. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_112: [ on_timer_callback shall increment the count of outstanding callbacks of the threadpool by calling interlocked_increment. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_113: [ After work_function returns, on_timer_callback shall decrement the count of outstanding callbacks of the threadpool by calling interlocked_decrement, without accessing the timer, which work_function can release. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_111: [ If the count of outstanding callbacks reached 0, on_timer_callback shall wake the threads waiting for it by calling wake_by_address_all. ]*/
TEST_FUNCTION(threadpool_dispose_waits_for_a_running_timer_callback_that_released_its_timer)
{
    ///arrange
    RELEASE_TIMER_AND_THREADPOOL_CONTEXT release_context;
    release_context.release_threadpool_thread_created = false;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    THANDLE(THREADPOOL_TIMER) timer = test_start_timer_with_work_function(threadpool, test_work_function_releasing_its_timer_and_the_threadpool, &release_context);
    THANDLE_INITIALIZE_MOVE(THREADPOOL)(&release_context.threadpool, &threadpool);
    THANDLE_INITIALIZE_MOVE(THREADPOOL_TIMER)(&release_context.timer, &timer);
    dispose_wait_hook_mode = DISPOSE_WAIT_HOOK_MODE_WAIT_FOR_TIMER_CALLBACK_THREAD;

    STRICT_EXPECTED_CALL(interlocked_increment(captured_outstanding_callback_count));
    setup_threadpool_timer_dispose_expectations();
    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));
    STRICT_EXPECTED_CALL(InterlockedHL_WaitForValue(captured_outstanding_callback_count, 0, UINT32_MAX));
    STRICT_EXPECTED_CALL(interlocked_decrement(captured_outstanding_callback_count));
    STRICT_EXPECTED_CALL(wake_by_address_all(captured_outstanding_callback_count));
    STRICT_EXPECTED_CALL(execution_engine_dec_ref(test_execution_engine));
    STRICT_EXPECTED_CALL(free(IGNORED_ARG));

    ///act
    captured_timer_function(captured_timer_function_context);
    signal_timer_callback_returned();
    if (!release_context.release_threadpool_thread_created)
    {
        // asserted below
    }
    else
    {
        (void)pthread_join(release_context.release_threadpool_thread, NULL);
    }

    ///assert
    ASSERT_IS_TRUE(release_context.release_threadpool_thread_created);
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_EQUAL(int32_t, 1, outstanding_callback_count_when_dispose_starts_waiting);
    ASSERT_ARE_EQUAL(int32_t, 0, outstanding_callback_count_when_dispose_stops_waiting);
    ASSERT_IS_NULL(release_context.timer);
    ASSERT_IS_NULL(release_context.threadpool);
}

/* threadpool_timer_restart */

/*Tests_SRS_THREADPOOL_LINUX_42_043: [ If timer is NULL, threadpool_timer_restart shall fail and return a non-zero value. ]*/
TEST_FUNCTION(threadpool_timer_restart_with_NULL_timer_fails)
{
    ///arrange

    ///act
    int result = threadpool_timer_restart(NULL, 43, 1000);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_NOT_EQUAL(int, 0, result);
}

/*Tests_SRS_THREADPOOL_LINUX_42_116: [ If the current thread is not running the callback of timer, threadpool_timer_restart shall acquire a reference to timer by calling THANDLE_INITIALIZE. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_044: [ threadpool_timer_restart shall acquire the timer lock exclusively by calling srw_lock_ll_acquire_exclusive. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_045: [ threadpool_timer_restart shall re-arm the timer by calling execution_engine_linux_set_timer with start_delay_ms and timer_period_ms. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_046: [ threadpool_timer_restart shall release the timer lock by calling srw_lock_ll_release_exclusive. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_117: [ If threadpool_timer_restart acquired a reference to timer, threadpool_timer_restart shall release it by calling THANDLE_ASSIGN with NULL. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_047: [ threadpool_timer_restart shall succeed and return 0. ]*/
TEST_FUNCTION(threadpool_timer_restart_succeeds)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    THANDLE(THREADPOOL_TIMER) timer = test_start_timer(threadpool, test_work_function_context);

    STRICT_EXPECTED_CALL(interlocked_increment(IGNORED_ARG));
    STRICT_EXPECTED_CALL(srw_lock_ll_acquire_exclusive(captured_timer_lock));
    STRICT_EXPECTED_CALL(execution_engine_linux_set_timer(test_timer, 43, 1000));
    STRICT_EXPECTED_CALL(srw_lock_ll_release_exclusive(captured_timer_lock));
    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));

    ///act
    int result = threadpool_timer_restart(timer, 43, 1000);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_EQUAL(int, 0, result);

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_116: [ If the current thread is not running the callback of timer, threadpool_timer_restart shall acquire a reference to timer by calling THANDLE_INITIALIZE. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_044: [ threadpool_timer_restart shall acquire the timer lock exclusively by calling srw_lock_ll_acquire_exclusive. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_045: [ threadpool_timer_restart shall re-arm the timer by calling execution_engine_linux_set_timer with start_delay_ms and timer_period_ms. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_046: [ threadpool_timer_restart shall release the timer lock by calling srw_lock_ll_release_exclusive. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_117: [ If threadpool_timer_restart acquired a reference to timer, threadpool_timer_restart shall release it by calling THANDLE_ASSIGN with NULL. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_047: [ threadpool_timer_restart shall succeed and return 0. ]*/
TEST_FUNCTION(threadpool_timer_restart_after_threadpool_timer_cancel_succeeds)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    THANDLE(THREADPOOL_TIMER) timer = test_start_timer(threadpool, test_work_function_context);
    test_cancel_timer(timer);

    STRICT_EXPECTED_CALL(interlocked_increment(IGNORED_ARG));
    STRICT_EXPECTED_CALL(srw_lock_ll_acquire_exclusive(captured_timer_lock));
    STRICT_EXPECTED_CALL(execution_engine_linux_set_timer(test_timer, 0, 0));
    STRICT_EXPECTED_CALL(srw_lock_ll_release_exclusive(captured_timer_lock));
    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));

    ///act
    int result = threadpool_timer_restart(timer, 0, 0);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_EQUAL(int, 0, result);

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_116: [ If the current thread is not running the callback of timer, threadpool_timer_restart shall acquire a reference to timer by calling THANDLE_INITIALIZE. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_117: [ If threadpool_timer_restart acquired a reference to timer, threadpool_timer_restart shall release it by calling THANDLE_ASSIGN with NULL. ]*/
TEST_FUNCTION(threadpool_timer_restart_disposes_the_timer_after_releasing_the_lock_when_a_timer_callback_released_the_other_reference)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    THANDLE(THREADPOOL_TIMER) timer = test_start_timer(threadpool, test_work_function_context);
    THANDLE_INITIALIZE_MOVE(THREADPOOL_TIMER)(&timer_released_by_callback.timer, &timer);
    REGISTER_GLOBAL_MOCK_HOOK(execution_engine_linux_set_timer, hook_execution_engine_linux_set_timer_callback_releases_timer);

    STRICT_EXPECTED_CALL(interlocked_increment(IGNORED_ARG));
    STRICT_EXPECTED_CALL(srw_lock_ll_acquire_exclusive(captured_timer_lock));
    STRICT_EXPECTED_CALL(execution_engine_linux_set_timer(test_timer, 0, 0));
    // the callback releases the reference held by the test
    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));
    STRICT_EXPECTED_CALL(srw_lock_ll_release_exclusive(captured_timer_lock));
    setup_threadpool_timer_dispose_expectations();

    ///act
    // like a caller whose only reference to the timer can be released by the timer callback
    int result = threadpool_timer_restart(timer_released_by_callback.timer, 0, 0);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_EQUAL(int, 0, result);
    ASSERT_IS_NULL(timer_released_by_callback.timer);

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* threadpool_timer_cancel */

/*Tests_SRS_THREADPOOL_LINUX_42_048: [ If timer is NULL, threadpool_timer_cancel shall return. ]*/
TEST_FUNCTION(threadpool_timer_cancel_with_NULL_timer_returns)
{
    ///arrange

    ///act
    threadpool_timer_cancel(NULL);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
}

/*Tests_SRS_THREADPOOL_LINUX_42_118: [ If the current thread is not running the callback of timer, threadpool_timer_cancel shall acquire a reference to timer by calling THANDLE_INITIALIZE. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_115: [ Before acquiring the timer lock, threadpool_timer_cancel shall call execution_engine_linux_disassociate_current_thread_from_timer, so that it does not wait for the timer callback running on the current thread. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_049: [ threadpool_timer_cancel shall acquire the timer lock exclusively by calling srw_lock_ll_acquire_exclusive. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_050: [ threadpool_timer_cancel shall disarm the timer by calling execution_engine_linux_cancel_timer. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_051: [ threadpool_timer_cancel shall drop the callbacks that have not started and wait for the running callback by calling execution_engine_linux_wait_for_timer with cancel_pending set to true. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_052: [ threadpool_timer_cancel shall release the timer lock by calling srw_lock_ll_release_exclusive. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_119: [ If threadpool_timer_cancel acquired a reference to timer, threadpool_timer_cancel shall release it by calling THANDLE_ASSIGN with NULL. ]*/
TEST_FUNCTION(threadpool_timer_cancel_succeeds)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    THANDLE(THREADPOOL_TIMER) timer = test_start_timer(threadpool, test_work_function_context);

    setup_threadpool_timer_cancel_expectations();

    ///act
    threadpool_timer_cancel(timer);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_118: [ If the current thread is not running the callback of timer, threadpool_timer_cancel shall acquire a reference to timer by calling THANDLE_INITIALIZE. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_119: [ If threadpool_timer_cancel acquired a reference to timer, threadpool_timer_cancel shall release it by calling THANDLE_ASSIGN with NULL. ]*/
TEST_FUNCTION(threadpool_timer_cancel_disposes_the_timer_after_releasing_the_lock_when_the_callback_it_waits_for_released_the_other_reference)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    THANDLE(THREADPOOL_TIMER) timer = test_start_timer(threadpool, test_work_function_context);
    THANDLE_INITIALIZE_MOVE(THREADPOOL_TIMER)(&timer_released_by_callback.timer, &timer);
    REGISTER_GLOBAL_MOCK_HOOK(execution_engine_linux_wait_for_timer, hook_execution_engine_linux_wait_for_timer_callback_releases_timer);

    STRICT_EXPECTED_CALL(interlocked_increment(IGNORED_ARG));
    STRICT_EXPECTED_CALL(execution_engine_linux_disassociate_current_thread_from_timer(test_timer));
    STRICT_EXPECTED_CALL(srw_lock_ll_acquire_exclusive(captured_timer_lock));
    STRICT_EXPECTED_CALL(execution_engine_linux_cancel_timer(test_timer));
    STRICT_EXPECTED_CALL(execution_engine_linux_wait_for_timer(test_timer, true));
    // the callback releases the reference held by the test
    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));
    STRICT_EXPECTED_CALL(srw_lock_ll_release_exclusive(captured_timer_lock));
    setup_threadpool_timer_dispose_expectations();

    ///act
    // like a caller whose only reference to the timer can be released by the timer callback
    threadpool_timer_cancel(timer_released_by_callback.timer);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NULL(timer_released_by_callback.timer);

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_120: [ Before calling work_function, on_timer_callback shall record the timer as the timer callback running on the current thread. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_118: [ If the current thread is not running the callback of timer, threadpool_timer_cancel shall acquire a reference to timer by calling THANDLE_INITIALIZE. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_119: [ If threadpool_timer_cancel acquired a reference to timer, threadpool_timer_cancel shall release it by calling THANDLE_ASSIGN with NULL. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_115: [ Before acquiring the timer lock, threadpool_timer_cancel shall call execution_engine_linux_disassociate_current_thread_from_timer, so that it does not wait for the timer callback running on the current thread. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_113: [ After work_function returns, on_timer_callback shall decrement the count of outstanding callbacks of the threadpool by calling interlocked_decrement, without accessing the timer, which work_function can release. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_111: [ If the count of outstanding callbacks reached 0, on_timer_callback shall wake the threads waiting for it by calling wake_by_address_all. ]*/
TEST_FUNCTION(threadpool_timer_cancel_from_the_timer_callback_disassociates_the_thread_before_acquiring_the_lock)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    THANDLE(THREADPOOL_TIMER) timer;
    THANDLE(THREADPOOL_TIMER) started_timer = test_start_timer_with_work_function(threadpool, test_work_function_cancelling_its_timer, (void*)&timer);
    THANDLE_INITIALIZE_MOVE(THREADPOOL_TIMER)(&timer, &started_timer);

    STRICT_EXPECTED_CALL(interlocked_increment(captured_outstanding_callback_count));
    setup_threadpool_timer_cancel_from_its_callback_expectations();
    STRICT_EXPECTED_CALL(interlocked_decrement(captured_outstanding_callback_count));
    STRICT_EXPECTED_CALL(wake_by_address_all(captured_outstanding_callback_count));

    ///act
    captured_timer_function(captured_timer_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NOT_NULL(timer);
    ASSERT_ARE_EQUAL(int32_t, 0, get_outstanding_callback_count());

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_120: [ Before calling work_function, on_timer_callback shall record the timer as the timer callback running on the current thread. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_116: [ If the current thread is not running the callback of timer, threadpool_timer_restart shall acquire a reference to timer by calling THANDLE_INITIALIZE. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_117: [ If threadpool_timer_restart acquired a reference to timer, threadpool_timer_restart shall release it by calling THANDLE_ASSIGN with NULL. ]*/
TEST_FUNCTION(threadpool_timer_restart_from_the_timer_callback_does_not_acquire_a_reference)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    THANDLE(THREADPOOL_TIMER) timer;
    THANDLE(THREADPOOL_TIMER) started_timer = test_start_timer_with_work_function(threadpool, test_work_function_restarting_its_timer, (void*)&timer);
    THANDLE_INITIALIZE_MOVE(THREADPOOL_TIMER)(&timer, &started_timer);

    STRICT_EXPECTED_CALL(interlocked_increment(captured_outstanding_callback_count));
    STRICT_EXPECTED_CALL(srw_lock_ll_acquire_exclusive(captured_timer_lock));
    STRICT_EXPECTED_CALL(execution_engine_linux_set_timer(test_timer, 0, 0));
    STRICT_EXPECTED_CALL(srw_lock_ll_release_exclusive(captured_timer_lock));
    STRICT_EXPECTED_CALL(interlocked_decrement(captured_outstanding_callback_count));
    STRICT_EXPECTED_CALL(wake_by_address_all(captured_outstanding_callback_count));

    ///act
    captured_timer_function(captured_timer_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_121: [ After work_function returns, on_timer_callback shall clear the timer callback recorded for the current thread. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_116: [ If the current thread is not running the callback of timer, threadpool_timer_restart shall acquire a reference to timer by calling THANDLE_INITIALIZE. ]*/
TEST_FUNCTION(threadpool_timer_restart_after_the_timer_callback_returned_acquires_a_reference)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    THANDLE(THREADPOOL_TIMER) timer = test_start_timer(threadpool, test_work_function_context);
    captured_timer_function(captured_timer_function_context);
    umock_c_reset_all_calls();

    STRICT_EXPECTED_CALL(interlocked_increment(IGNORED_ARG));
    STRICT_EXPECTED_CALL(srw_lock_ll_acquire_exclusive(captured_timer_lock));
    STRICT_EXPECTED_CALL(execution_engine_linux_set_timer(test_timer, 0, 0));
    STRICT_EXPECTED_CALL(srw_lock_ll_release_exclusive(captured_timer_lock));
    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));

    ///act
    int result = threadpool_timer_restart(timer, 0, 0);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_EQUAL(int, 0, result);

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_123: [ If the current thread is running the callback of timer, threadpool_timer_cancel shall clear the timer callback recorded for the current thread. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_116: [ If the current thread is not running the callback of timer, threadpool_timer_restart shall acquire a reference to timer by calling THANDLE_INITIALIZE. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_117: [ If threadpool_timer_restart acquired a reference to timer, threadpool_timer_restart shall release it by calling THANDLE_ASSIGN with NULL. ]*/
TEST_FUNCTION(threadpool_timer_restart_from_the_timer_callback_after_cancelling_the_timer_acquires_a_reference)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    THANDLE(THREADPOOL_TIMER) timer;
    THANDLE(THREADPOOL_TIMER) started_timer = test_start_timer_with_work_function(threadpool, test_work_function_cancelling_and_restarting_its_timer, (void*)&timer);
    THANDLE_INITIALIZE_MOVE(THREADPOOL_TIMER)(&timer, &started_timer);

    STRICT_EXPECTED_CALL(interlocked_increment(captured_outstanding_callback_count));
    setup_threadpool_timer_cancel_from_its_callback_expectations();
    // the thread was disassociated from the timer callback by the cancel
    STRICT_EXPECTED_CALL(interlocked_increment(IGNORED_ARG));
    STRICT_EXPECTED_CALL(srw_lock_ll_acquire_exclusive(captured_timer_lock));
    STRICT_EXPECTED_CALL(execution_engine_linux_set_timer(test_timer, 0, 0));
    STRICT_EXPECTED_CALL(srw_lock_ll_release_exclusive(captured_timer_lock));
    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_decrement(captured_outstanding_callback_count));
    STRICT_EXPECTED_CALL(wake_by_address_all(captured_outstanding_callback_count));

    ///act
    captured_timer_function(captured_timer_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_122: [ If the current thread is running the callback of the timer, threadpool_timer_dispose shall clear the timer callback recorded for the current thread. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_116: [ If the current thread is not running the callback of timer, threadpool_timer_restart shall acquire a reference to timer by calling THANDLE_INITIALIZE. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_117: [ If threadpool_timer_restart acquired a reference to timer, threadpool_timer_restart shall release it by calling THANDLE_ASSIGN with NULL. ]*/
TEST_FUNCTION(threadpool_timer_restart_of_a_new_timer_at_the_address_of_the_timer_released_by_the_callback_acquires_a_reference)
{
    ///arrange
    TIMER_REPLACED_FROM_CALLBACK_CONTEXT replace_context;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    THANDLE(THREADPOOL_TIMER) started_timer = test_start_timer_with_work_function(threadpool, test_work_function_releasing_its_timer_and_restarting_a_new_one, &replace_context);
    THANDLE_INITIALIZE_MOVE(THREADPOOL)(&replace_context.threadpool, &threadpool);
    THANDLE_INITIALIZE_MOVE(THREADPOOL_TIMER)(&replace_context.timer, &started_timer);
    THANDLE_INITIALIZE(THREADPOOL_TIMER)(&replace_context.new_timer, NULL);
    REGISTER_GLOBAL_MOCK_HOOK(free, hook_free_keeping_the_block);
    REGISTER_GLOBAL_MOCK_HOOK(malloc, hook_malloc_reusing_the_freed_block);

    STRICT_EXPECTED_CALL(interlocked_increment(captured_outstanding_callback_count));
    setup_threadpool_timer_dispose_expectations();
    setup_threadpool_timer_start_expectations(TEST_START_DELAY_MS, TEST_TIMER_PERIOD_MS);
    STRICT_EXPECTED_CALL(interlocked_increment(IGNORED_ARG));
    STRICT_EXPECTED_CALL(srw_lock_ll_acquire_exclusive(IGNORED_ARG));
    STRICT_EXPECTED_CALL(execution_engine_linux_set_timer(test_timer, 0, 0));
    STRICT_EXPECTED_CALL(srw_lock_ll_release_exclusive(IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_decrement(captured_outstanding_callback_count));
    STRICT_EXPECTED_CALL(wake_by_address_all(captured_outstanding_callback_count));

    ///act
    captured_timer_function(captured_timer_function_context);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NULL(replace_context.timer);
    ASSERT_IS_NOT_NULL(replace_context.new_timer);

    ///cleanup
    REGISTER_GBALLOC_HL_GLOBAL_MOCK_HOOK();
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&replace_context.new_timer, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&replace_context.threadpool, NULL);
}

/* threadpool_timer_dispose */

/*Tests_SRS_THREADPOOL_LINUX_42_036: [ threadpool_timer_start shall allocate a THANDLE(THREADPOOL_TIMER) with threadpool_timer_dispose as dispose function. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_114: [ threadpool_timer_dispose shall call execution_engine_linux_disassociate_current_thread_from_timer, so that it does not wait for the timer callback running on the current thread. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_053: [ threadpool_timer_dispose shall disarm the timer by calling execution_engine_linux_cancel_timer. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_054: [ threadpool_timer_dispose shall drop the callbacks that have not started and wait for the running callback by calling execution_engine_linux_wait_for_timer with cancel_pending set to true. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_055: [ threadpool_timer_dispose shall close the timer by calling execution_engine_linux_close_timer. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_056: [ threadpool_timer_dispose shall de-initialize the timer lock by calling srw_lock_ll_deinit. ]*/
TEST_FUNCTION(threadpool_timer_dispose_disassociates_the_thread_cancels_the_timer_waits_closes_it_and_deinitializes_the_lock)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    THANDLE(THREADPOOL_TIMER) timer = test_start_timer(threadpool, test_work_function_context);

    setup_threadpool_timer_dispose_expectations();

    ///act
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer, NULL);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NULL(timer);

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_LINUX_42_114: [ threadpool_timer_dispose shall call execution_engine_linux_disassociate_current_thread_from_timer, so that it does not wait for the timer callback running on the current thread. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_053: [ threadpool_timer_dispose shall disarm the timer by calling execution_engine_linux_cancel_timer. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_054: [ threadpool_timer_dispose shall drop the callbacks that have not started and wait for the running callback by calling execution_engine_linux_wait_for_timer with cancel_pending set to true. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_055: [ threadpool_timer_dispose shall close the timer by calling execution_engine_linux_close_timer. ]*/
/*Tests_SRS_THREADPOOL_LINUX_42_056: [ threadpool_timer_dispose shall de-initialize the timer lock by calling srw_lock_ll_deinit. ]*/
TEST_FUNCTION(threadpool_timer_dispose_after_threadpool_timer_cancel_disassociates_the_thread_cancels_waits_closes_and_deinitializes_the_lock)
{
    ///arrange
    THANDLE(THREADPOOL) threadpool = test_create_threadpool();
    THANDLE(THREADPOOL_TIMER) timer = test_start_timer(threadpool, test_work_function_context);
    test_cancel_timer(timer);

    setup_threadpool_timer_dispose_expectations();

    ///act
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer, NULL);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NULL(timer);

    ///cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

END_TEST_SUITE(TEST_SUITE_NAME_FROM_CMAKE)
