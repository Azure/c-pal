// Copyright (c) Microsoft. All rights reserved.


#include "threadpool_win32_ut_pch.h"

static EXECUTION_ENGINE_HANDLE test_execution_engine = (EXECUTION_ENGINE_HANDLE)0x4243;
static PTP_POOL test_pool = (PTP_POOL)0x4244;

MU_DEFINE_ENUM_STRINGS(UMOCK_C_ERROR_CODE, UMOCK_C_ERROR_CODE_VALUES)

static void on_umock_c_error(UMOCK_C_ERROR_CODE error_code)
{
    ASSERT_FAIL("umock_c reported error :%" PRI_MU_ENUM "", MU_ENUM_VALUE(UMOCK_C_ERROR_CODE, error_code));
}

static char* umocktypes_stringify_PFILETIME(PFILETIME* value)
{
    char* result;

    if (value == NULL)
    {
        LogError("umocktypes_stringify_PFILETIME: NULL value.");
        result = NULL;
    }
    else
    {
        if (*value == NULL)
        {
            result = (char*)real_gballoc_hl_malloc(sizeof("NULL"));
            if (result != NULL)
            {
                (void)memcpy(result, "NULL", sizeof("NULL"));
            }
        }
        else
        {
            result = sprintf_char("FILETIME{dwLowDateTime=%" PRIu32 ", dwHighDateTime=%" PRIu32 "}", (*value)->dwLowDateTime, (*value)->dwHighDateTime);
            if (result == NULL)
            {
                LogError("umocktypes_stringify_PFILETIME: Cannot allocate memory for result.");
            }
            else
            {
                // ok
            }
        }
    }
    return result;
}

static int umocktypes_are_equal_PFILETIME(PFILETIME* left, PFILETIME* right)
{
    int result;

    if (
        (left == NULL) ||
        (right == NULL))
    {
        LogError("umocktypes_are_equal_PFILETIME: Bad arguments:left = %p, right = %p.", left, right);
        result = -1;
    }
    else if (*left == *right)
    {
        result = 1;
    }
    else if ((*left == NULL) || (*right == NULL))
    {
        result = 0;
    }
    else
    {
        if ((*left)->dwLowDateTime == (*right)->dwLowDateTime &&
            (*left)->dwHighDateTime == (*right)->dwHighDateTime)
        {
            result = 1;
        }
        else
        {
            result = 0;
        }
    }
    return result;
}

static int umocktypes_copy_PFILETIME(PFILETIME* destination, const PFILETIME* source)
{
    int result;

    if ((destination == NULL) || (source == NULL))
    {
        UMOCK_LOG("umocktypes_copy_PFILETIME: Bad arguments: destination = %p, source = %p.",
            destination, source);
        result = MU_FAILURE;
    }
    else
    {
        if (*source == NULL)
        {
            *destination = NULL;
            result = 0;
        }
        else
        {
            *destination = (PFILETIME)real_gballoc_hl_malloc(sizeof(FILETIME));
            if (*destination == NULL)
            {
                UMOCK_LOG("umocktypes_copy_PFILETIME: Failed allocating memory for the destination.");
                result = MU_FAILURE;
            }
            else
            {
                (*destination)->dwLowDateTime = (*source)->dwLowDateTime;
                (*destination)->dwHighDateTime = (*source)->dwHighDateTime;
                result = 0;
            }
        }
    }
    return result;
}

static void umocktypes_free_PFILETIME(PFILETIME* value)
{
    if (value != NULL)
    {
        real_gballoc_hl_free(*value);
    }
}

MOCK_FUNCTION_WITH_CODE(, void, mocked_InitializeThreadpoolEnvironment, PTP_CALLBACK_ENVIRON, pcbe)
    // We are using the Pool member to force a memory allocation to check for leaks
    pcbe->Pool = (PTP_POOL)real_gballoc_hl_malloc(1);
MOCK_FUNCTION_END()

MOCK_FUNCTION_WITH_CODE(, void, mocked_SetThreadpoolCallbackPool, PTP_CALLBACK_ENVIRON, pcbe, PTP_POOL, ptpp)
MOCK_FUNCTION_END()

MOCK_FUNCTION_WITH_CODE(, PTP_CLEANUP_GROUP, mocked_CreateThreadpoolCleanupGroup)
MOCK_FUNCTION_END((PTP_CLEANUP_GROUP)real_gballoc_hl_malloc(1))

MOCK_FUNCTION_WITH_CODE(, VOID, mocked_SetThreadpoolCallbackCleanupGroup, PTP_CALLBACK_ENVIRON, pcbe, PTP_CLEANUP_GROUP, ptpcg, PTP_CLEANUP_GROUP_CANCEL_CALLBACK, pfng)
MOCK_FUNCTION_END()

MOCK_FUNCTION_WITH_CODE(, PTP_WORK, mocked_CreateThreadpoolWork, PTP_WORK_CALLBACK, pfnwk, PVOID, pv, PTP_CALLBACK_ENVIRON, pcbe)
MOCK_FUNCTION_END((PTP_WORK)real_gballoc_hl_malloc(1))

MOCK_FUNCTION_WITH_CODE(, void, mocked_CloseThreadpoolWork, PTP_WORK, pwk)
    real_gballoc_hl_free(pwk);
MOCK_FUNCTION_END()

MOCK_FUNCTION_WITH_CODE(, PTP_TIMER, mocked_CreateThreadpoolTimer, PTP_TIMER_CALLBACK, pfnti, PVOID, pv, PTP_CALLBACK_ENVIRON, pcbe)
MOCK_FUNCTION_END((PTP_TIMER)real_gballoc_hl_malloc(1))

MOCK_FUNCTION_WITH_CODE(, void, mocked_CloseThreadpoolTimer, PTP_TIMER, pti)
    real_gballoc_hl_free(pti);
MOCK_FUNCTION_END()

MOCK_FUNCTION_WITH_CODE(, void, mocked_CloseThreadpoolCleanupGroup, PTP_CLEANUP_GROUP, ptpcg)
    real_gballoc_hl_free(ptpcg);
MOCK_FUNCTION_END()

MOCK_FUNCTION_WITH_CODE(, void, mocked_DestroyThreadpoolEnvironment, PTP_CALLBACK_ENVIRON, pcbe)
    // We are using the Pool member to force a memory allocation to check for leaks
    real_gballoc_hl_free(pcbe->Pool);
MOCK_FUNCTION_END()

MOCK_FUNCTION_WITH_CODE(, void, mocked_CloseThreadpoolCleanupGroupMembers, PTP_CLEANUP_GROUP, ptpcg, BOOL, fCancelPendingCallbacks, PVOID, pvCleanupContext)
MOCK_FUNCTION_END()

MOCK_FUNCTION_WITH_CODE(, void, mocked_SubmitThreadpoolWork, PTP_WORK, pwk)
MOCK_FUNCTION_END()

MOCK_FUNCTION_WITH_CODE(, void, mocked_SetThreadpoolTimer, PTP_TIMER, pti, PFILETIME, pftDueTime, DWORD, msPeriod, DWORD, msWindowLength)
MOCK_FUNCTION_END()

MOCK_FUNCTION_WITH_CODE(, void, mocked_WaitForThreadpoolTimerCallbacks, PTP_TIMER, pti, BOOL, fCancelPendingCallbacks)
MOCK_FUNCTION_END()

MOCK_FUNCTION_WITH_CODE(, void, mocked_WaitForThreadpoolWorkCallbacks, PTP_WORK, pwk, BOOL, fCancelPendingCallbacks)
MOCK_FUNCTION_END()

MOCK_FUNCTION_WITH_CODE(, void, mocked_DisassociateCurrentThreadFromCallback, PTP_CALLBACK_INSTANCE, pci)
MOCK_FUNCTION_END()

MOCK_FUNCTION_WITH_CODE(, void, test_work_function, void*, context)
MOCK_FUNCTION_END()

static PTP_CALLBACK_INSTANCE test_callback_instance = (PTP_CALLBACK_INSTANCE)0x4246;

#define TEST_WORK_FUNCTION_ACTION_VALUES \
    TEST_WORK_FUNCTION_ACTION_NONE, \
    TEST_WORK_FUNCTION_ACTION_RELEASE_TIMER, \
    TEST_WORK_FUNCTION_ACTION_CANCEL_TIMER, \
    TEST_WORK_FUNCTION_ACTION_CANCEL_AND_RELEASE_TIMER, \
    TEST_WORK_FUNCTION_ACTION_RESTART_TIMER

MU_DEFINE_ENUM_WITHOUT_INVALID(TEST_WORK_FUNCTION_ACTION, TEST_WORK_FUNCTION_ACTION_VALUES)

// THANDLE(T) is a const pointer, so it is kept in a struct to be writable
static struct
{
    THANDLE(THREADPOOL_TIMER) timer;
    TEST_WORK_FUNCTION_ACTION work_function_action;
    // the timer callback releases timer when SetThreadpoolTimer arms the timer
    bool release_timer_when_armed;
    // the running timer callback releases timer when WaitForThreadpoolTimerCallbacks waits for it
    bool release_timer_when_waiting_for_callbacks;
} g_work_function_data;

static void hook_test_work_function(void* context)
{
    (void)context;

    switch (g_work_function_data.work_function_action)
    {
        case TEST_WORK_FUNCTION_ACTION_RELEASE_TIMER:
            THANDLE_ASSIGN(THREADPOOL_TIMER)(&g_work_function_data.timer, NULL);
            break;
        case TEST_WORK_FUNCTION_ACTION_CANCEL_TIMER:
            threadpool_timer_cancel(g_work_function_data.timer);
            break;
        case TEST_WORK_FUNCTION_ACTION_CANCEL_AND_RELEASE_TIMER:
            threadpool_timer_cancel(g_work_function_data.timer);
            THANDLE_ASSIGN(THREADPOOL_TIMER)(&g_work_function_data.timer, NULL);
            break;
        case TEST_WORK_FUNCTION_ACTION_RESTART_TIMER:
            ASSERT_ARE_EQUAL(int, 0, threadpool_timer_restart(g_work_function_data.timer, 0, 0));
            break;
        case TEST_WORK_FUNCTION_ACTION_NONE:
        default:
            break;
    }
}

static void hook_mocked_SetThreadpoolTimer(PTP_TIMER pti, PFILETIME pftDueTime, DWORD msPeriod, DWORD msWindowLength)
{
    (void)pti;
    (void)msPeriod;
    (void)msWindowLength;
    if (
        g_work_function_data.release_timer_when_armed &&
        (pftDueTime != NULL)
        )
    {
        THANDLE_ASSIGN(THREADPOOL_TIMER)(&g_work_function_data.timer, NULL);
    }
}

static void hook_mocked_WaitForThreadpoolTimerCallbacks(PTP_TIMER pti, BOOL fCancelPendingCallbacks)
{
    (void)pti;
    (void)fCancelPendingCallbacks;
    if (g_work_function_data.release_timer_when_waiting_for_callbacks)
    {
        THANDLE_ASSIGN(THREADPOOL_TIMER)(&g_work_function_data.timer, NULL);
    }
}

static THANDLE(THREADPOOL) test_create_threadpool(PTP_CALLBACK_ENVIRON* cbe)
{
    STRICT_EXPECTED_CALL(mocked_InitializeThreadpoolEnvironment(IGNORED_ARG))
        .CaptureArgumentValue_pcbe(cbe);
    THANDLE(THREADPOOL) threadpool = threadpool_create(test_execution_engine);
    ASSERT_IS_NOT_NULL(threadpool);
    umock_c_reset_all_calls();
    return threadpool;
}

static THANDLE(THREADPOOL_TIMER) test_create_threadpool_and_start_timer(uint32_t start_delay_ms, uint32_t timer_period_ms, void* work_function_context, THANDLE(THREADPOOL)* threadpool, PTP_TIMER* ptp_timer, PTP_TIMER_CALLBACK* test_timer_callback, PVOID* test_timer_callback_context)
{
    PTP_CALLBACK_ENVIRON cbe;
    THANDLE(THREADPOOL) test_result = test_create_threadpool(&cbe);
    umock_c_reset_all_calls();

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolTimer(IGNORED_ARG, IGNORED_ARG, cbe))
        .CaptureArgumentValue_pfnti(test_timer_callback)
        .CaptureArgumentValue_pv(test_timer_callback_context)
        .CaptureReturn(ptp_timer);
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolTimer(IGNORED_ARG, IGNORED_ARG, 2000, 0));

    THANDLE(THREADPOOL_TIMER) timer_instance = threadpool_timer_start(test_result, start_delay_ms, timer_period_ms, test_work_function, work_function_context);
    ASSERT_IS_NOT_NULL(timer_instance);

    THANDLE_MOVE(THREADPOOL)(threadpool, &test_result);
    umock_c_reset_all_calls();
    return timer_instance;
}

BEGIN_TEST_SUITE(TEST_SUITE_NAME_FROM_CMAKE)

TEST_SUITE_INITIALIZE(suite_init)
{
    ASSERT_ARE_EQUAL(int, 0, real_gballoc_hl_init(NULL, NULL));

    ASSERT_ARE_EQUAL(int, 0, umock_c_init(on_umock_c_error), "umock_c_init failed");
    ASSERT_ARE_EQUAL(int, 0, umocktypes_stdint_register_types(), "umocktypes_stdint_register_types failed");
    ASSERT_ARE_EQUAL(int, 0, umocktypes_windows_register_types(), "umocktypes_windows_register_types failed");
    ASSERT_ARE_EQUAL(int, 0, REGISTER_TYPE(PFILETIME, PFILETIME));

    REGISTER_GBALLOC_HL_GLOBAL_MOCK_HOOK();
    REGISTER_GLOBAL_MOCK_FAIL_RETURN(malloc, NULL);
    REGISTER_INTERLOCKED_GLOBAL_MOCK_HOOK();

    REGISTER_GLOBAL_MOCK_HOOK(test_work_function, hook_test_work_function);
    REGISTER_GLOBAL_MOCK_HOOK(mocked_SetThreadpoolTimer, hook_mocked_SetThreadpoolTimer);
    REGISTER_GLOBAL_MOCK_HOOK(mocked_WaitForThreadpoolTimerCallbacks, hook_mocked_WaitForThreadpoolTimerCallbacks);

    REGISTER_GLOBAL_MOCK_RETURN(execution_engine_win32_get_threadpool, test_pool);
    REGISTER_GLOBAL_MOCK_FAIL_RETURN(execution_engine_win32_get_threadpool, NULL);
    REGISTER_GLOBAL_MOCK_FAIL_RETURN(mocked_CreateThreadpoolCleanupGroup, NULL);
    REGISTER_GLOBAL_MOCK_FAIL_RETURN(mocked_CreateThreadpoolWork, NULL);

    REGISTER_UMOCK_ALIAS_TYPE(EXECUTION_ENGINE_HANDLE, void*);
    REGISTER_UMOCK_ALIAS_TYPE(PTP_TIMER, void*);
    REGISTER_UMOCK_ALIAS_TYPE(PTP_TIMER_CALLBACK, void*);
    REGISTER_UMOCK_ALIAS_TYPE(PTP_CALLBACK_INSTANCE, void*);
}

TEST_SUITE_CLEANUP(suite_cleanup)
{
    umock_c_deinit();

    real_gballoc_hl_deinit();
}

TEST_FUNCTION_INITIALIZE(method_init)
{
    umock_c_reset_all_calls();
    umock_c_negative_tests_init();
    g_work_function_data.work_function_action = TEST_WORK_FUNCTION_ACTION_NONE;
    g_work_function_data.release_timer_when_armed = false;
    g_work_function_data.release_timer_when_waiting_for_callbacks = false;
}

TEST_FUNCTION_CLEANUP(method_cleanup)
{
    umock_c_negative_tests_deinit();
}

/* threadpool_create */

/* Tests_SRS_THREADPOOL_WIN32_01_002: [ If execution_engine is NULL, threadpool_create shall fail and return NULL. ]*/
TEST_FUNCTION(threadpool_create_with_NULL_execution_engine_fails)
{
    // arrange

    // act
    THANDLE(THREADPOOL) threadpool = threadpool_create(NULL);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NULL(threadpool);
}

/* Tests_SRS_THREADPOOL_WIN32_01_001: [ threadpool_create shall allocate a new threadpool object and on success shall return a non-NULL handle. ]*/
/* Tests_SRS_THREADPOOL_WIN32_01_025: [ threadpool_create shall obtain the PTP_POOL from the execution engine by calling execution_engine_win32_get_threadpool. ]*/
/* Tests_SRS_THREADPOOL_WIN32_01_026: [ threadpool_create shall initialize a thread pool environment by calling InitializeThreadpoolEnvironment. ]*/
/* Tests_SRS_THREADPOOL_WIN32_01_027: [ threadpool_create shall set the thread pool for the environment to the pool obtained from the execution engine by calling SetThreadpoolCallbackPool. ]*/
/* Tests_SRS_THREADPOOL_WIN32_01_028: [ threadpool_create shall create a threadpool cleanup group by calling CreateThreadpoolCleanupGroup. ]*/
/* Tests_SRS_THREADPOOL_WIN32_01_029: [ threadpool_create shall associate the cleanup group with the just created environment by calling SetThreadpoolCallbackCleanupGroup. ]*/
/* Tests_SRS_THREADPOOL_WIN32_42_027: [ threadpool_create shall increment the reference count on the execution_engine. ]*/
TEST_FUNCTION(threadpool_create_succeeds)
{
    // arrange
    PTP_CALLBACK_ENVIRON cbe;
    PTP_CLEANUP_GROUP test_cleanup_group;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_exchange(IGNORED_ARG, IGNORED_ARG));
    STRICT_EXPECTED_CALL(execution_engine_win32_get_threadpool(test_execution_engine));
    STRICT_EXPECTED_CALL(mocked_InitializeThreadpoolEnvironment(IGNORED_ARG))
        .CaptureArgumentValue_pcbe(&cbe);
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolCallbackPool(IGNORED_ARG, test_pool))
        .ValidateArgumentValue_pcbe(&cbe);
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolCleanupGroup())
        .CaptureReturn(&test_cleanup_group);
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolCallbackCleanupGroup(IGNORED_ARG, IGNORED_ARG, IGNORED_ARG))
        .ValidateArgumentValue_ptpcg(&test_cleanup_group);
    STRICT_EXPECTED_CALL(execution_engine_inc_ref(test_execution_engine));

    // act
    THANDLE(THREADPOOL) threadpool = threadpool_create(test_execution_engine);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NOT_NULL(threadpool);

    // cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_01_003: [ If any error occurs, threadpool_create shall fail and return NULL. ]*/
TEST_FUNCTION(when_underlying_calls_fail_threadpool_create_fails)
{
    // arrange
    size_t i;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_exchange(IGNORED_ARG, IGNORED_ARG))
        .CallCannotFail();
    STRICT_EXPECTED_CALL(execution_engine_win32_get_threadpool(test_execution_engine));
    STRICT_EXPECTED_CALL(mocked_InitializeThreadpoolEnvironment(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolCallbackPool(IGNORED_ARG, IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolCleanupGroup());
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolCallbackCleanupGroup(IGNORED_ARG, IGNORED_ARG, IGNORED_ARG));
    STRICT_EXPECTED_CALL(execution_engine_inc_ref(test_execution_engine));

    umock_c_negative_tests_snapshot();

    for (i = 0; i < umock_c_negative_tests_call_count(); i++)
    {
        if (umock_c_negative_tests_can_call_fail(i))
        {
            umock_c_negative_tests_reset();
            umock_c_negative_tests_fail_call(i);

            // act
            THANDLE(THREADPOOL) threadpool = threadpool_create(test_execution_engine);

            // assert
            ASSERT_IS_NULL(threadpool, "On failed call %zu", i);
        }
    }
}

/* threadpool_dispose */


/* Tests_SRS_THREADPOOL_WIN32_42_028: [ threadpool_dispose shall decrement the reference count on the execution_engine. ]*/
TEST_FUNCTION(threadpool_dispose_frees_resources)
{
    // arrange
    THANDLE(THREADPOOL) threadpool = threadpool_create(test_execution_engine);
    ASSERT_IS_NOT_NULL(threadpool);
    umock_c_reset_all_calls();

    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_CloseThreadpoolCleanupGroupMembers(IGNORED_ARG, IGNORED_ARG, IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_CloseThreadpoolCleanupGroup(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_DestroyThreadpoolEnvironment(IGNORED_ARG));

    // destroy calls
    STRICT_EXPECTED_CALL(execution_engine_dec_ref(test_execution_engine));
    STRICT_EXPECTED_CALL(free(IGNORED_ARG));

    // act
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
}

/* Tests_SRS_THREADPOOL_WIN32_01_030: [ threadpool_dispose shall wait for any executing callbacks by calling CloseThreadpoolCleanupGroupMembers, passing FALSE as fCancelPendingCallbacks. ]*/
/* Tests_SRS_THREADPOOL_WIN32_01_032: [ threadpool_dispose shall close the threadpool cleanup group by calling CloseThreadpoolCleanupGroup. ]*/
/* Tests_SRS_THREADPOOL_WIN32_01_033: [ threadpool_dispose shall destroy the thread pool environment created in threadpool_create. ]*/
TEST_FUNCTION(threadpool_dispose_performs_an_implicit_close)
{
    // arrange
    PTP_CALLBACK_ENVIRON cbe;
    PTP_CLEANUP_GROUP test_cleanup_group;
    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_exchange(IGNORED_ARG, IGNORED_ARG));
    STRICT_EXPECTED_CALL(execution_engine_win32_get_threadpool(test_execution_engine));
    STRICT_EXPECTED_CALL(mocked_InitializeThreadpoolEnvironment(IGNORED_ARG))
        .CaptureArgumentValue_pcbe(&cbe);
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolCallbackPool(IGNORED_ARG, test_pool))
        .ValidateArgumentValue_pcbe(&cbe);
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolCleanupGroup())
        .CaptureReturn(&test_cleanup_group);
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolCallbackCleanupGroup(IGNORED_ARG, IGNORED_ARG, IGNORED_ARG))
        .ValidateArgumentValue_ptpcg(&test_cleanup_group);
    STRICT_EXPECTED_CALL(execution_engine_inc_ref(test_execution_engine));
    THANDLE(THREADPOOL) threadpool = threadpool_create(test_execution_engine);
    ASSERT_IS_NOT_NULL(threadpool);
    umock_c_reset_all_calls();

    // destroy calls
    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_CloseThreadpoolCleanupGroupMembers(test_cleanup_group, FALSE, NULL));
    STRICT_EXPECTED_CALL(mocked_CloseThreadpoolCleanupGroup(test_cleanup_group));
    STRICT_EXPECTED_CALL(mocked_DestroyThreadpoolEnvironment(cbe));
    STRICT_EXPECTED_CALL(execution_engine_dec_ref(test_execution_engine));
    STRICT_EXPECTED_CALL(free(IGNORED_ARG));

    // act
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
}

/* threadpool_schedule_work */

/* Tests_SRS_THREADPOOL_WIN32_01_020: [ If threadpool is NULL, threadpool_schedule_work shall fail and return a non-zero value. ]*/
TEST_FUNCTION(threadpool_schedule_work_with_NULL_threadpool_fails)
{
    // arrange
    int result;

    // act
    result = threadpool_schedule_work(NULL, test_work_function, (void*)0x4243);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_NOT_EQUAL(int, 0, result);
}

/* Tests_SRS_THREADPOOL_WIN32_01_021: [ If work_function is NULL, threadpool_schedule_work shall fail and return a non-zero value. ]*/
TEST_FUNCTION(threadpool_schedule_work_with_NULL_work_function_fails)
{
    // arrange
    PTP_CALLBACK_ENVIRON cbe;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool(&cbe);
    int result;

    // act
    result = threadpool_schedule_work(threadpool, NULL, (void*)0x4243);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_NOT_EQUAL(int, 0, result);

    // cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_01_023: [ Otherwise threadpool_schedule_work shall allocate a context where work_function and context shall be saved. ]*/
/* Tests_SRS_THREADPOOL_WIN32_01_034: [ threadpool_schedule_work shall call CreateThreadpoolWork to schedule execution the callback while passing to it the on_work_callback function and the newly created context. ]*/
/* Tests_SRS_THREADPOOL_WIN32_01_041: [ threadpool_schedule_work shall call SubmitThreadpoolWork to submit the work item for execution. ]*/
TEST_FUNCTION(threadpool_schedule_work_succeeds)
{
    // arrange
    PTP_CALLBACK_ENVIRON cbe;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool(&cbe);

    int result;
    PTP_WORK_CALLBACK test_work_callback;
    PVOID test_work_callback_context;
    PTP_WORK ptp_work;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolWork(IGNORED_ARG, IGNORED_ARG, cbe))
        .CaptureArgumentValue_pfnwk(&test_work_callback)
        .CaptureArgumentValue_pv(&test_work_callback_context)
        .CaptureReturn(&ptp_work);
    STRICT_EXPECTED_CALL(mocked_SubmitThreadpoolWork(IGNORED_ARG))
        .ValidateArgumentValue_pwk(&ptp_work);

    // act
    result = threadpool_schedule_work(threadpool, test_work_function, (void*)0x4243);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_EQUAL(int, 0, result);

    // cleanup
    test_work_callback(NULL, test_work_callback_context, ptp_work);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_01_022: [ work_function_context shall be allowed to be NULL. ]*/
TEST_FUNCTION(threadpool_schedule_work_succeeds_with_NULL_work_function_context)
{
    // arrange
    PTP_CALLBACK_ENVIRON cbe;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool(&cbe);

    int result;
    PTP_WORK_CALLBACK test_work_callback;
    PVOID test_work_callback_context;
    PTP_WORK ptp_work;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolWork(IGNORED_ARG, IGNORED_ARG, cbe))
        .CaptureArgumentValue_pfnwk(&test_work_callback)
        .CaptureArgumentValue_pv(&test_work_callback_context)
        .CaptureReturn(&ptp_work);
    STRICT_EXPECTED_CALL(mocked_SubmitThreadpoolWork(IGNORED_ARG))
        .ValidateArgumentValue_pwk(&ptp_work);

    // act
    result = threadpool_schedule_work(threadpool, test_work_function, NULL);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_EQUAL(int, 0, result);

    // cleanup
    test_work_callback(NULL, test_work_callback_context, ptp_work);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_01_024: [ If any error occurs, threadpool_schedule_work shall fail and return a non-zero value. ]*/
TEST_FUNCTION(when_underlying_calls_fail_threadpool_schedule_work_fails)
{
    // arrange
    PTP_CALLBACK_ENVIRON cbe;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool(&cbe);

    int result;
    size_t i;
    PTP_WORK ptp_work;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolWork(IGNORED_ARG, IGNORED_ARG, cbe))
        .CaptureReturn(&ptp_work);
    STRICT_EXPECTED_CALL(mocked_SubmitThreadpoolWork(IGNORED_ARG))
        .ValidateArgumentValue_pwk(&ptp_work);

    umock_c_negative_tests_snapshot();

    for (i = 0; i < umock_c_negative_tests_call_count(); i++)
    {
        if (umock_c_negative_tests_can_call_fail(i))
        {
            umock_c_negative_tests_reset();
            umock_c_negative_tests_fail_call(i);

            // act
            result = threadpool_schedule_work(threadpool, test_work_function, (void*)0x4243);

            // assert
            ASSERT_ARE_NOT_EQUAL(int, 0, result, "On failed call %zu", i);
        }
    }

    // cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* on_work_callback */

/* Tests_SRS_THREADPOOL_WIN32_01_035: [ If context is NULL, on_work_callback shall return. ]*/
TEST_FUNCTION(on_work_callback_with_NULL_context_returns)
{
    // arrange
    PTP_CALLBACK_ENVIRON cbe;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool(&cbe);

    PTP_WORK_CALLBACK test_work_callback;
    PVOID test_work_callback_context;
    PTP_WORK ptp_work;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolWork(IGNORED_ARG, IGNORED_ARG, cbe))
        .CaptureArgumentValue_pfnwk(&test_work_callback)
        .CaptureArgumentValue_pv(&test_work_callback_context)
        .CaptureReturn(&ptp_work);
    threadpool_schedule_work(threadpool, test_work_function, (void*)0x4243);
    umock_c_reset_all_calls();

    // act
    test_work_callback(NULL, NULL, ptp_work);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    // cleanup
    test_work_callback(NULL, test_work_callback_context, ptp_work);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_01_036: [ Otherwise context shall be used as the context created in threadpool_schedule_work. ]*/
/* Tests_SRS_THREADPOOL_WIN32_01_037: [ The work_function callback passed to threadpool_schedule_work shall be called, passing to it the work_function_context argument passed to threadpool_schedule_work. ]*/
/* Tests_SRS_THREADPOOL_WIN32_01_038: [ on_work_callback shall call CloseThreadpoolWork. ]*/
/* Tests_SRS_THREADPOOL_WIN32_01_039: [ on_work_callback shall free the context allocated in threadpool_schedule_work. ]*/
TEST_FUNCTION(on_work_callback_triggers_the_user_work_function)
{
    // arrange
    PTP_CALLBACK_ENVIRON cbe;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool(&cbe);

    PTP_WORK_CALLBACK test_work_callback;
    PVOID test_work_callback_context;
    PTP_WORK ptp_work;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolWork(IGNORED_ARG, IGNORED_ARG, cbe))
        .CaptureArgumentValue_pfnwk(&test_work_callback)
        .CaptureArgumentValue_pv(&test_work_callback_context)
        .CaptureReturn(&ptp_work);
    threadpool_schedule_work(threadpool, test_work_function, (void*)0x4243);
    umock_c_reset_all_calls();

    STRICT_EXPECTED_CALL(test_work_function((void*)0x4243));
    STRICT_EXPECTED_CALL(mocked_CloseThreadpoolWork(ptp_work));
    STRICT_EXPECTED_CALL(free(IGNORED_ARG));

    // act
    test_work_callback(NULL, test_work_callback_context, ptp_work);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    // cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_01_036: [ Otherwise context shall be used as the context created in threadpool_schedule_work. ]*/
/* Tests_SRS_THREADPOOL_WIN32_01_037: [ The work_function callback passed to threadpool_schedule_work shall be called, passing to it the work_function_context argument passed to threadpool_schedule_work. ]*/
/* Tests_SRS_THREADPOOL_WIN32_01_038: [ on_work_callback shall call CloseThreadpoolWork. ]*/
/* Tests_SRS_THREADPOOL_WIN32_01_039: [ on_work_callback shall free the context allocated in threadpool_schedule_work. ]*/
TEST_FUNCTION(on_work_callback_triggers_2_user_work_functions)
{
    // arrange
    PTP_CALLBACK_ENVIRON cbe;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool(&cbe);

    PTP_WORK_CALLBACK test_work_callback;
    PVOID test_work_callback_context_1;
    PVOID test_work_callback_context_2;
    PTP_WORK ptp_work_1;
    PTP_WORK ptp_work_2;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolWork(IGNORED_ARG, IGNORED_ARG, cbe))
        .CaptureArgumentValue_pfnwk(&test_work_callback)
        .CaptureArgumentValue_pv(&test_work_callback_context_1)
        .CaptureReturn(&ptp_work_1);
    STRICT_EXPECTED_CALL(mocked_SubmitThreadpoolWork(IGNORED_ARG))
        .ValidateArgumentValue_pwk(&ptp_work_1);

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolWork(IGNORED_ARG, IGNORED_ARG, cbe))
        .CaptureArgumentValue_pfnwk(&test_work_callback)
        .CaptureArgumentValue_pv(&test_work_callback_context_2)
        .CaptureReturn(&ptp_work_2);
    STRICT_EXPECTED_CALL(mocked_SubmitThreadpoolWork(IGNORED_ARG))
        .ValidateArgumentValue_pwk(&ptp_work_2);

    threadpool_schedule_work(threadpool, test_work_function, (void*)0x4243);
    threadpool_schedule_work(threadpool, test_work_function, (void*)0x4244);
    umock_c_reset_all_calls();

    STRICT_EXPECTED_CALL(test_work_function((void*)0x4243));
    STRICT_EXPECTED_CALL(mocked_CloseThreadpoolWork(ptp_work_1));
    STRICT_EXPECTED_CALL(free(IGNORED_ARG));

    STRICT_EXPECTED_CALL(test_work_function((void*)0x4244));
    STRICT_EXPECTED_CALL(mocked_CloseThreadpoolWork(ptp_work_2));
    STRICT_EXPECTED_CALL(free(IGNORED_ARG));

    // act
    test_work_callback(NULL, test_work_callback_context_1, ptp_work_1);
    test_work_callback(NULL, test_work_callback_context_2, ptp_work_2);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    // cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_01_036: [ Otherwise context shall be used as the context created in threadpool_schedule_work. ]*/
/* Tests_SRS_THREADPOOL_WIN32_01_037: [ The work_function callback passed to threadpool_schedule_work shall be called, passing to it the work_function_context argument passed to threadpool_schedule_work. ]*/
/* Tests_SRS_THREADPOOL_WIN32_01_038: [ on_work_callback shall call CloseThreadpoolWork. ]*/
/* Tests_SRS_THREADPOOL_WIN32_01_039: [ on_work_callback shall free the context allocated in threadpool_schedule_work. ]*/
TEST_FUNCTION(on_work_callback_triggers_the_user_work_function_with_NULL_work_function_context)
{
    // arrange
    PTP_CALLBACK_ENVIRON cbe;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool(&cbe);

    PTP_WORK_CALLBACK test_work_callback;
    PVOID test_work_callback_context;
    PTP_WORK ptp_work;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolWork(IGNORED_ARG, IGNORED_ARG, cbe))
        .CaptureArgumentValue_pfnwk(&test_work_callback)
        .CaptureArgumentValue_pv(&test_work_callback_context)
        .CaptureReturn(&ptp_work);
    threadpool_schedule_work(threadpool, test_work_function, NULL);
    umock_c_reset_all_calls();

    STRICT_EXPECTED_CALL(test_work_function(NULL));
    STRICT_EXPECTED_CALL(mocked_CloseThreadpoolWork(ptp_work));
    STRICT_EXPECTED_CALL(free(IGNORED_ARG));

    // act
    test_work_callback(NULL, test_work_callback_context, ptp_work);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    // cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* threadpool_timer_start */

/* Tests_SRS_THREADPOOL_WIN32_42_001: [ If threadpool is NULL, threadpool_schedule_work shall fail and return NULL. ]*/
TEST_FUNCTION(threadpool_timer_start_with_NULL_threadpool_fails)
{
    // arrange

    // act
    THANDLE(THREADPOOL_TIMER) timer_instance = threadpool_timer_start(NULL, 42, 2000, test_work_function, (void*)0x4243);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NULL(timer_instance);
}

/* Tests_SRS_THREADPOOL_WIN32_42_002: [ If work_function is NULL, threadpool_schedule_work shall fail and return NULL. ]*/
TEST_FUNCTION(threadpool_timer_start_with_NULL_work_function_fails)
{
    // arrange
    PTP_CALLBACK_ENVIRON cbe;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool(&cbe);

    // act
    THANDLE(THREADPOOL_TIMER) timer_instance = threadpool_timer_start(threadpool, 42, 2000, NULL, (void*)0x4243);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NULL(timer_instance);

    // cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_42_005: [ threadpool_timer_start shall allocate memory for THANDLE(THREADPOOL_TIMER), passing threadpool_timer_dispose as dispose function, and store work_function and work_function_context in it. ]*/
/* Tests_SRS_THREADPOOL_WIN32_42_006: [ threadpool_timer_start shall call CreateThreadpoolTimer to schedule execution the callback while passing to it the on_timer_callback function and the newly created context. ]*/
/* Tests_SRS_THREADPOOL_WIN32_07_002: [ threadpool_timer_start shall initialize the lock guarding the timer state by calling srw_lock_ll_init. ]*/
/* Tests_SRS_THREADPOOL_WIN32_42_007: [ threadpool_timer_start shall call SetThreadpoolTimer, passing negative start_delay_ms as pftDueTime, timer_period_ms as msPeriod, and 0 as msWindowLength. ]*/
/* Tests_SRS_THREADPOOL_WIN32_42_010: [ threadpool_timer_start shall succeed and return a non-NULL handle. ]*/
TEST_FUNCTION(threadpool_timer_start_succeeds)
{
    // arrange
    PTP_CALLBACK_ENVIRON cbe;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool(&cbe);

    PTP_TIMER_CALLBACK test_timer_callback;
    PVOID test_timer_callback_context;
    PTP_TIMER ptp_timer;

    ULARGE_INTEGER ularge_due_time;
    ularge_due_time.QuadPart = (ULONGLONG)-((int64_t)42 * 10000);
    FILETIME filetime_expected;
    filetime_expected.dwHighDateTime = ularge_due_time.HighPart;
    filetime_expected.dwLowDateTime = ularge_due_time.LowPart;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    //interlocked_exchange for the reference count from THANDLE
    STRICT_EXPECTED_CALL(interlocked_exchange(IGNORED_ARG, 1));
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolTimer(IGNORED_ARG, IGNORED_ARG, cbe))
        .CaptureArgumentValue_pfnti(&test_timer_callback)
        .CaptureArgumentValue_pv(&test_timer_callback_context)
        .CaptureReturn(&ptp_timer);
    STRICT_EXPECTED_CALL(srw_lock_ll_init(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolTimer(IGNORED_ARG, &filetime_expected, 2000, 0))
        .ValidateArgumentValue_pti(&ptp_timer);

    // act
    THANDLE(THREADPOOL_TIMER) timer_instance = threadpool_timer_start(threadpool, 42, 2000, test_work_function, (void*)0x4243);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NOT_NULL(timer_instance);

    // cleanup
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer_instance, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_42_004: [ work_function_context shall be allowed to be NULL. ]*/
TEST_FUNCTION(threadpool_timer_start_with_NULL_work_function_context_succeeds)
{
    // arrange
    PTP_CALLBACK_ENVIRON cbe;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool(&cbe);

    PTP_TIMER_CALLBACK test_timer_callback;
    PVOID test_timer_callback_context;
    PTP_TIMER ptp_timer;

    ULARGE_INTEGER ularge_due_time;
    ularge_due_time.QuadPart = (ULONGLONG)-((int64_t)42 * 10000);
    FILETIME filetime_expected;
    filetime_expected.dwHighDateTime = ularge_due_time.HighPart;
    filetime_expected.dwLowDateTime = ularge_due_time.LowPart;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    //interlocked_exchange for the reference count from THANDLE
    STRICT_EXPECTED_CALL(interlocked_exchange(IGNORED_ARG, 1));
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolTimer(IGNORED_ARG, IGNORED_ARG, cbe))
        .CaptureArgumentValue_pfnti(&test_timer_callback)
        .CaptureArgumentValue_pv(&test_timer_callback_context)
        .CaptureReturn(&ptp_timer);
    STRICT_EXPECTED_CALL(srw_lock_ll_init(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolTimer(IGNORED_ARG, &filetime_expected, 2000, 0))
        .ValidateArgumentValue_pti(&ptp_timer);

    // act
    THANDLE(THREADPOOL_TIMER) timer_instance = threadpool_timer_start(threadpool, 42, 2000, test_work_function, NULL);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NOT_NULL(timer_instance);

    // cleanup
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer_instance, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_42_008: [ If any error occurs, threadpool_timer_start shall fail and return NULL. ]*/
TEST_FUNCTION(threadpool_timer_start_fails_when_underlying_functions_fail)
{
    // arrange
    PTP_CALLBACK_ENVIRON cbe;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool(&cbe);

    PTP_TIMER_CALLBACK test_timer_callback;
    PVOID test_timer_callback_context;
    PTP_TIMER ptp_timer;

    ULARGE_INTEGER ularge_due_time;
    ularge_due_time.QuadPart = (ULONGLONG)-((int64_t)42 * 10000);
    FILETIME filetime_expected;
    filetime_expected.dwHighDateTime = ularge_due_time.HighPart;
    filetime_expected.dwLowDateTime = ularge_due_time.LowPart;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    //interlocked_exchange for the reference count from THANDLE
    STRICT_EXPECTED_CALL(interlocked_exchange(IGNORED_ARG, 1)).CallCannotFail();
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolTimer(IGNORED_ARG, IGNORED_ARG, cbe))
        .CaptureArgumentValue_pfnti(&test_timer_callback)
        .CaptureArgumentValue_pv(&test_timer_callback_context)
        .CaptureReturn(&ptp_timer);
    STRICT_EXPECTED_CALL(srw_lock_ll_init(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolTimer(IGNORED_ARG, &filetime_expected, 2000, 0))
        .ValidateArgumentValue_pti(&ptp_timer);


    umock_c_negative_tests_snapshot();

    for (size_t i = 0; i < umock_c_negative_tests_call_count(); i++)
    {
        if (umock_c_negative_tests_can_call_fail(i))
        {
            umock_c_negative_tests_reset();
            umock_c_negative_tests_fail_call(i);

            // act
            THANDLE(THREADPOOL_TIMER) timer_instance = threadpool_timer_start(threadpool, 42, 2000, test_work_function, (void*)0x4243);

            // assert
            ASSERT_IS_NULL(timer_instance, "On failed call %zu", i);
        }
    }

    // cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* threadpool_timer_restart */

/* Tests_SRS_THREADPOOL_WIN32_42_019: [ If timer is NULL, threadpool_timer_restart shall fail and return a non-zero value. ]*/
TEST_FUNCTION(threadpool_timer_restart_with_NULL_timer_fails)
{
    // arrange

    // act
    int result = threadpool_timer_restart(NULL, 43, 1000);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_NOT_EQUAL(int, 0, result);
}

/* Tests_SRS_THREADPOOL_WIN32_42_033: [ If the current thread is not running the callback of timer, threadpool_timer_restart shall acquire a reference to timer by calling THANDLE_INITIALIZE. ]*/
/* Tests_SRS_THREADPOOL_WIN32_07_003: [ threadpool_timer_restart shall acquire an exclusive lock. ]*/
/* Tests_SRS_THREADPOOL_WIN32_42_022: [ threadpool_timer_restart shall call SetThreadpoolTimer, passing negative start_delay_ms as pftDueTime, timer_period_ms as msPeriod, and 0 as msWindowLength. ]*/
/* Tests_SRS_THREADPOOL_WIN32_07_004: [ threadpool_timer_restart shall release the exclusive lock. ]*/
/* Tests_SRS_THREADPOOL_WIN32_42_034: [ If threadpool_timer_restart acquired a reference to timer, threadpool_timer_restart shall release it by calling THANDLE_ASSIGN with NULL. ]*/
/* Tests_SRS_THREADPOOL_WIN32_42_023: [ threadpool_timer_restart shall succeed and return 0. ]*/
TEST_FUNCTION(threadpool_timer_restart_succeeds)
{
    // arrange
    THANDLE(THREADPOOL) threadpool = NULL;
    PTP_TIMER_CALLBACK test_timer_callback;
    PVOID test_timer_callback_context;
    PTP_TIMER ptp_timer;
    THANDLE(THREADPOOL_TIMER) timer_instance = test_create_threadpool_and_start_timer(42, 2000, (void*)0x4243, &threadpool, &ptp_timer, &test_timer_callback, &test_timer_callback_context);

    ULARGE_INTEGER ularge_due_time;
    ularge_due_time.QuadPart = (ULONGLONG)-((int64_t)43 * 10000);
    FILETIME filetime_expected;
    filetime_expected.dwHighDateTime = ularge_due_time.HighPart;
    filetime_expected.dwLowDateTime = ularge_due_time.LowPart;

    STRICT_EXPECTED_CALL(interlocked_increment(IGNORED_ARG));
    STRICT_EXPECTED_CALL(srw_lock_ll_acquire_exclusive(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolTimer(IGNORED_ARG, &filetime_expected, 1000, 0))
        .ValidateArgumentValue_pti(&ptp_timer);
    STRICT_EXPECTED_CALL(srw_lock_ll_release_exclusive(IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));

    // act
    int result = threadpool_timer_restart(timer_instance, 43, 1000);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_EQUAL(int, 0, result);

    // cleanup
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer_instance, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_42_033: [ If the current thread is not running the callback of timer, threadpool_timer_restart shall acquire a reference to timer by calling THANDLE_INITIALIZE. ]*/
/* Tests_SRS_THREADPOOL_WIN32_42_034: [ If threadpool_timer_restart acquired a reference to timer, threadpool_timer_restart shall release it by calling THANDLE_ASSIGN with NULL. ]*/
TEST_FUNCTION(threadpool_timer_restart_disposes_the_timer_after_releasing_the_lock_when_a_timer_callback_released_the_other_reference)
{
    // arrange
    THANDLE(THREADPOOL) threadpool = NULL;
    PTP_TIMER_CALLBACK test_timer_callback;
    PVOID test_timer_callback_context;
    PTP_TIMER ptp_timer;
    THANDLE(THREADPOOL_TIMER) timer_instance = test_create_threadpool_and_start_timer(42, 2000, (void*)0x4243, &threadpool, &ptp_timer, &test_timer_callback, &test_timer_callback_context);
    THANDLE_INITIALIZE_MOVE(THREADPOOL_TIMER)(&g_work_function_data.timer, &timer_instance);
    g_work_function_data.release_timer_when_armed = true;

    STRICT_EXPECTED_CALL(interlocked_increment(IGNORED_ARG));
    STRICT_EXPECTED_CALL(srw_lock_ll_acquire_exclusive(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolTimer(ptp_timer, IGNORED_ARG, 0, 0));
    // the callback releases the reference held by the test
    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));
    STRICT_EXPECTED_CALL(srw_lock_ll_release_exclusive(IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolTimer(ptp_timer, NULL, 0, 0));
    STRICT_EXPECTED_CALL(mocked_WaitForThreadpoolTimerCallbacks(ptp_timer, TRUE));
    STRICT_EXPECTED_CALL(mocked_CloseThreadpoolTimer(ptp_timer));
    STRICT_EXPECTED_CALL(srw_lock_ll_deinit(IGNORED_ARG));
    STRICT_EXPECTED_CALL(free(IGNORED_ARG));

    // act
    // like a caller whose only reference to the timer can be released by the timer callback
    int result = threadpool_timer_restart(g_work_function_data.timer, 0, 0);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_EQUAL(int, 0, result);
    ASSERT_IS_NULL(g_work_function_data.timer);

    // cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_42_033: [ If the current thread is not running the callback of timer, threadpool_timer_restart shall acquire a reference to timer by calling THANDLE_INITIALIZE. ]*/
/* Tests_SRS_THREADPOOL_WIN32_42_034: [ If threadpool_timer_restart acquired a reference to timer, threadpool_timer_restart shall release it by calling THANDLE_ASSIGN with NULL. ]*/
TEST_FUNCTION(threadpool_timer_restart_from_the_timer_callback_does_not_acquire_a_reference)
{
    // arrange
    THANDLE(THREADPOOL) threadpool = NULL;
    PTP_TIMER_CALLBACK test_timer_callback;
    PVOID test_timer_callback_context;
    PTP_TIMER ptp_timer;
    THANDLE(THREADPOOL_TIMER) timer_instance = test_create_threadpool_and_start_timer(42, 2000, (void*)0x4243, &threadpool, &ptp_timer, &test_timer_callback, &test_timer_callback_context);
    THANDLE_INITIALIZE_MOVE(THREADPOOL_TIMER)(&g_work_function_data.timer, &timer_instance);
    g_work_function_data.work_function_action = TEST_WORK_FUNCTION_ACTION_RESTART_TIMER;

    STRICT_EXPECTED_CALL(test_work_function((void*)0x4243));
    STRICT_EXPECTED_CALL(srw_lock_ll_acquire_exclusive(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolTimer(ptp_timer, IGNORED_ARG, 0, 0));
    STRICT_EXPECTED_CALL(srw_lock_ll_release_exclusive(IGNORED_ARG));

    // act
    test_timer_callback(test_callback_instance, test_timer_callback_context, ptp_timer);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    // cleanup
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&g_work_function_data.timer, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* threadpool_timer_cancel */

/*Tests_SRS_THREADPOOL_WIN32_42_024: [ If timer is NULL, threadpool_timer_cancel shall fail and return. ]*/
TEST_FUNCTION(threadpool_timer_cancel_with_NULL_timer_fails)
{
    // arrange

    // act
    threadpool_timer_cancel(NULL);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
}

/*Tests_SRS_THREADPOOL_WIN32_42_035: [ If the current thread is not running the callback of timer, threadpool_timer_cancel shall acquire a reference to timer by calling THANDLE_INITIALIZE. ]*/
/*Tests_SRS_THREADPOOL_WIN32_07_005: [ threadpool_timer_cancel shall acquire an exclusive lock. ]*/
/*Tests_SRS_THREADPOOL_WIN32_42_025: [ threadpool_timer_cancel shall call SetThreadpoolTimer with NULL for pftDueTime and 0 for msPeriod and msWindowLength to cancel ongoing timers. ]*/
/*Tests_SRS_THREADPOOL_WIN32_42_026: [ threadpool_timer_cancel shall call WaitForThreadpoolTimerCallbacks. ]*/
/*Tests_SRS_THREADPOOL_WIN32_07_006: [ threadpool_timer_cancel shall release the exclusive lock. ]*/
/*Tests_SRS_THREADPOOL_WIN32_42_036: [ If threadpool_timer_cancel acquired a reference to timer, threadpool_timer_cancel shall release it by calling THANDLE_ASSIGN with NULL. ]*/
TEST_FUNCTION(threadpool_timer_cancel_succeeds)
{
    // arrange
    THANDLE(THREADPOOL) threadpool = NULL;
    PTP_TIMER_CALLBACK test_timer_callback;
    PVOID test_timer_callback_context;
    PTP_TIMER ptp_timer;
    THANDLE(THREADPOOL_TIMER) timer_instance = test_create_threadpool_and_start_timer(42, 2000, (void*)0x4243, &threadpool, &ptp_timer, &test_timer_callback, &test_timer_callback_context);

    STRICT_EXPECTED_CALL(interlocked_increment(IGNORED_ARG));
    STRICT_EXPECTED_CALL(srw_lock_ll_acquire_exclusive(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolTimer(ptp_timer, NULL, 0, 0));
    STRICT_EXPECTED_CALL(mocked_WaitForThreadpoolTimerCallbacks(ptp_timer, TRUE));
    STRICT_EXPECTED_CALL(srw_lock_ll_release_exclusive(IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));

    // act
    threadpool_timer_cancel(timer_instance);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    // cleanup
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer_instance, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/*Tests_SRS_THREADPOOL_WIN32_42_035: [ If the current thread is not running the callback of timer, threadpool_timer_cancel shall acquire a reference to timer by calling THANDLE_INITIALIZE. ]*/
/*Tests_SRS_THREADPOOL_WIN32_42_036: [ If threadpool_timer_cancel acquired a reference to timer, threadpool_timer_cancel shall release it by calling THANDLE_ASSIGN with NULL. ]*/
TEST_FUNCTION(threadpool_timer_cancel_disposes_the_timer_after_releasing_the_lock_when_the_callback_it_waits_for_released_the_other_reference)
{
    // arrange
    THANDLE(THREADPOOL) threadpool = NULL;
    PTP_TIMER_CALLBACK test_timer_callback;
    PVOID test_timer_callback_context;
    PTP_TIMER ptp_timer;
    THANDLE(THREADPOOL_TIMER) timer_instance = test_create_threadpool_and_start_timer(42, 2000, (void*)0x4243, &threadpool, &ptp_timer, &test_timer_callback, &test_timer_callback_context);
    THANDLE_INITIALIZE_MOVE(THREADPOOL_TIMER)(&g_work_function_data.timer, &timer_instance);
    g_work_function_data.release_timer_when_waiting_for_callbacks = true;

    STRICT_EXPECTED_CALL(interlocked_increment(IGNORED_ARG));
    STRICT_EXPECTED_CALL(srw_lock_ll_acquire_exclusive(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolTimer(ptp_timer, NULL, 0, 0));
    STRICT_EXPECTED_CALL(mocked_WaitForThreadpoolTimerCallbacks(ptp_timer, TRUE));
    // the callback releases the reference held by the test
    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));
    STRICT_EXPECTED_CALL(srw_lock_ll_release_exclusive(IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolTimer(ptp_timer, NULL, 0, 0));
    STRICT_EXPECTED_CALL(mocked_WaitForThreadpoolTimerCallbacks(ptp_timer, TRUE));
    STRICT_EXPECTED_CALL(mocked_CloseThreadpoolTimer(ptp_timer));
    STRICT_EXPECTED_CALL(srw_lock_ll_deinit(IGNORED_ARG));
    STRICT_EXPECTED_CALL(free(IGNORED_ARG));

    // act
    // like a caller whose only reference to the timer can be released by the timer callback
    threadpool_timer_cancel(g_work_function_data.timer);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NULL(g_work_function_data.timer);

    // cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* threadpool_timer_dispose */

/* Tests_SRS_THREADPOOL_WIN32_42_012: [ threadpool_timer_dispose shall call SetThreadpoolTimer with NULL for pftDueTime and 0 for msPeriod and msWindowLength to cancel ongoing timers. ]*/
/* Tests_SRS_THREADPOOL_WIN32_42_013: [ threadpool_timer_dispose shall call WaitForThreadpoolTimerCallbacks. ]*/
/* Tests_SRS_THREADPOOL_WIN32_42_014: [ threadpool_timer_dispose shall call CloseThreadpoolTimer. ]*/
/* Tests_SRS_THREADPOOL_WIN32_07_001: [ threadpool_timer_dispose shall call srw_lock_ll_deinit. ]*/
TEST_FUNCTION(threadpool_timer_destroy_succeeds)
{
    // arrange
    THANDLE(THREADPOOL) threadpool = NULL;
    PTP_TIMER_CALLBACK test_timer_callback;
    PVOID test_timer_callback_context;
    PTP_TIMER ptp_timer;
    THANDLE(THREADPOOL_TIMER) timer_instance = test_create_threadpool_and_start_timer(42, 2000, (void*)0x4243, &threadpool, &ptp_timer, &test_timer_callback, &test_timer_callback_context);

    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolTimer(ptp_timer, NULL, 0, 0));
    STRICT_EXPECTED_CALL(mocked_WaitForThreadpoolTimerCallbacks(ptp_timer, TRUE));
    STRICT_EXPECTED_CALL(mocked_CloseThreadpoolTimer(ptp_timer));
    STRICT_EXPECTED_CALL(srw_lock_ll_deinit(IGNORED_ARG));
    STRICT_EXPECTED_CALL(free(IGNORED_ARG));

    // act
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer_instance, NULL);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    // cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* on_timer_callback */

/* Tests_SRS_THREADPOOL_WIN32_42_016: [ If context is NULL, on_work_callback shall return. ]*/
TEST_FUNCTION(on_timer_callback_with_NULL_context_returns)
{
    // arrange
    THANDLE(THREADPOOL) threadpool = NULL;
    PTP_TIMER_CALLBACK test_timer_callback;
    PVOID test_timer_callback_context;
    PTP_TIMER ptp_timer;
    THANDLE(THREADPOOL_TIMER) timer_instance = test_create_threadpool_and_start_timer(42, 2000, (void*)0x4243, &threadpool, &ptp_timer, &test_timer_callback, &test_timer_callback_context);

    // act
    test_timer_callback(NULL, NULL, ptp_timer);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    // cleanup
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer_instance, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_42_017: [ Otherwise context shall be used as the context created in threadpool_schedule_work. ]*/
/* Tests_SRS_THREADPOOL_WIN32_42_018: [ The work_function callback passed to threadpool_schedule_work shall be called, passing to it the work_function_context argument passed to threadpool_schedule_work. ]*/
TEST_FUNCTION(on_timer_callback_calls_user_callback)
{
    // arrange
    THANDLE(THREADPOOL) threadpool = NULL;
    PTP_TIMER_CALLBACK test_timer_callback;
    PVOID test_timer_callback_context;
    PTP_TIMER ptp_timer;
    THANDLE(THREADPOOL_TIMER) timer_instance = test_create_threadpool_and_start_timer(42, 2000, (void*)0x4243, &threadpool, &ptp_timer, &test_timer_callback, &test_timer_callback_context);

    STRICT_EXPECTED_CALL(test_work_function((void*)0x4243));

    // act
    test_timer_callback(NULL, test_timer_callback_context, ptp_timer);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    // cleanup
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer_instance, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_42_017: [ Otherwise context shall be used as the context created in threadpool_schedule_work. ]*/
/* Tests_SRS_THREADPOOL_WIN32_42_018: [ The work_function callback passed to threadpool_schedule_work shall be called, passing to it the work_function_context argument passed to threadpool_schedule_work. ]*/
TEST_FUNCTION(on_timer_callback_calls_user_callback_multiple_times_as_timer_fires)
{
    // arrange
    THANDLE(THREADPOOL) threadpool = NULL;
    PTP_TIMER_CALLBACK test_timer_callback;
    PVOID test_timer_callback_context;
    PTP_TIMER ptp_timer;
    THANDLE(THREADPOOL_TIMER) timer_instance = test_create_threadpool_and_start_timer(42, 2000, (void*)0x4243, &threadpool, &ptp_timer, &test_timer_callback, &test_timer_callback_context);

    uint32_t timer_fire_count = 10;

    for (uint32_t i = 0; i < timer_fire_count; i++)
    {
        STRICT_EXPECTED_CALL(test_work_function((void*)0x4243));
    }

    // act
    for (uint32_t i = 0; i < timer_fire_count; i++)
    {
        test_timer_callback(NULL, test_timer_callback_context, ptp_timer);
    }

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    // cleanup
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer_instance, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_42_031: [ Before calling work_function, on_timer_callback shall record timer and instance as the timer callback running on the current thread. ]*/
/* Tests_SRS_THREADPOOL_WIN32_42_030: [ If the current thread is running the callback of the timer, threadpool_timer_dispose shall call DisassociateCurrentThreadFromCallback with the callback instance and clear the timer callback recorded for the current thread. ]*/
TEST_FUNCTION(on_timer_callback_releasing_its_timer_disassociates_the_thread_before_waiting)
{
    // arrange
    THANDLE(THREADPOOL) threadpool = NULL;
    PTP_TIMER_CALLBACK test_timer_callback;
    PVOID test_timer_callback_context;
    PTP_TIMER ptp_timer;
    THANDLE(THREADPOOL_TIMER) timer_instance = test_create_threadpool_and_start_timer(42, 2000, (void*)0x4243, &threadpool, &ptp_timer, &test_timer_callback, &test_timer_callback_context);
    THANDLE_INITIALIZE_MOVE(THREADPOOL_TIMER)(&g_work_function_data.timer, &timer_instance);
    g_work_function_data.work_function_action = TEST_WORK_FUNCTION_ACTION_RELEASE_TIMER;

    STRICT_EXPECTED_CALL(test_work_function((void*)0x4243));
    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_DisassociateCurrentThreadFromCallback(test_callback_instance));
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolTimer(ptp_timer, NULL, 0, 0));
    STRICT_EXPECTED_CALL(mocked_WaitForThreadpoolTimerCallbacks(ptp_timer, TRUE));
    STRICT_EXPECTED_CALL(mocked_CloseThreadpoolTimer(ptp_timer));
    STRICT_EXPECTED_CALL(srw_lock_ll_deinit(IGNORED_ARG));
    STRICT_EXPECTED_CALL(free(IGNORED_ARG));

    // act
    test_timer_callback(test_callback_instance, test_timer_callback_context, ptp_timer);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_IS_NULL(g_work_function_data.timer);

    // cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_42_031: [ Before calling work_function, on_timer_callback shall record timer and instance as the timer callback running on the current thread. ]*/
/* Tests_SRS_THREADPOOL_WIN32_42_029: [ If the current thread is running the callback of timer, threadpool_timer_cancel shall call DisassociateCurrentThreadFromCallback with the callback instance and clear the timer callback recorded for the current thread. ]*/
/* Tests_SRS_THREADPOOL_WIN32_42_035: [ If the current thread is not running the callback of timer, threadpool_timer_cancel shall acquire a reference to timer by calling THANDLE_INITIALIZE. ]*/
/* Tests_SRS_THREADPOOL_WIN32_42_036: [ If threadpool_timer_cancel acquired a reference to timer, threadpool_timer_cancel shall release it by calling THANDLE_ASSIGN with NULL. ]*/
TEST_FUNCTION(on_timer_callback_cancelling_its_timer_disassociates_the_thread_before_taking_the_lock)
{
    // arrange
    THANDLE(THREADPOOL) threadpool = NULL;
    PTP_TIMER_CALLBACK test_timer_callback;
    PVOID test_timer_callback_context;
    PTP_TIMER ptp_timer;
    THANDLE(THREADPOOL_TIMER) timer_instance = test_create_threadpool_and_start_timer(42, 2000, (void*)0x4243, &threadpool, &ptp_timer, &test_timer_callback, &test_timer_callback_context);
    THANDLE_INITIALIZE_MOVE(THREADPOOL_TIMER)(&g_work_function_data.timer, &timer_instance);
    g_work_function_data.work_function_action = TEST_WORK_FUNCTION_ACTION_CANCEL_TIMER;

    STRICT_EXPECTED_CALL(test_work_function((void*)0x4243));
    STRICT_EXPECTED_CALL(mocked_DisassociateCurrentThreadFromCallback(test_callback_instance));
    STRICT_EXPECTED_CALL(srw_lock_ll_acquire_exclusive(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolTimer(ptp_timer, NULL, 0, 0));
    STRICT_EXPECTED_CALL(mocked_WaitForThreadpoolTimerCallbacks(ptp_timer, TRUE));
    STRICT_EXPECTED_CALL(srw_lock_ll_release_exclusive(IGNORED_ARG));

    // act
    test_timer_callback(test_callback_instance, test_timer_callback_context, ptp_timer);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    // cleanup
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&g_work_function_data.timer, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_42_029: [ If the current thread is running the callback of timer, threadpool_timer_cancel shall call DisassociateCurrentThreadFromCallback with the callback instance and clear the timer callback recorded for the current thread. ]*/
/* Tests_SRS_THREADPOOL_WIN32_42_030: [ If the current thread is running the callback of the timer, threadpool_timer_dispose shall call DisassociateCurrentThreadFromCallback with the callback instance and clear the timer callback recorded for the current thread. ]*/
TEST_FUNCTION(on_timer_callback_cancelling_and_releasing_its_timer_disassociates_the_thread_once)
{
    // arrange
    THANDLE(THREADPOOL) threadpool = NULL;
    PTP_TIMER_CALLBACK test_timer_callback;
    PVOID test_timer_callback_context;
    PTP_TIMER ptp_timer;
    THANDLE(THREADPOOL_TIMER) timer_instance = test_create_threadpool_and_start_timer(42, 2000, (void*)0x4243, &threadpool, &ptp_timer, &test_timer_callback, &test_timer_callback_context);
    THANDLE_INITIALIZE_MOVE(THREADPOOL_TIMER)(&g_work_function_data.timer, &timer_instance);
    g_work_function_data.work_function_action = TEST_WORK_FUNCTION_ACTION_CANCEL_AND_RELEASE_TIMER;

    STRICT_EXPECTED_CALL(test_work_function((void*)0x4243));
    STRICT_EXPECTED_CALL(mocked_DisassociateCurrentThreadFromCallback(test_callback_instance));
    STRICT_EXPECTED_CALL(srw_lock_ll_acquire_exclusive(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolTimer(ptp_timer, NULL, 0, 0));
    STRICT_EXPECTED_CALL(mocked_WaitForThreadpoolTimerCallbacks(ptp_timer, TRUE));
    STRICT_EXPECTED_CALL(srw_lock_ll_release_exclusive(IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolTimer(ptp_timer, NULL, 0, 0));
    STRICT_EXPECTED_CALL(mocked_WaitForThreadpoolTimerCallbacks(ptp_timer, TRUE));
    STRICT_EXPECTED_CALL(mocked_CloseThreadpoolTimer(ptp_timer));
    STRICT_EXPECTED_CALL(srw_lock_ll_deinit(IGNORED_ARG));
    STRICT_EXPECTED_CALL(free(IGNORED_ARG));

    // act
    test_timer_callback(test_callback_instance, test_timer_callback_context, ptp_timer);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    // cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_42_030: [ If the current thread is running the callback of the timer, threadpool_timer_dispose shall call DisassociateCurrentThreadFromCallback with the callback instance and clear the timer callback recorded for the current thread. ]*/
TEST_FUNCTION(on_timer_callback_releasing_another_timer_does_not_disassociate_the_thread)
{
    // arrange
    THANDLE(THREADPOOL) threadpool = NULL;
    PTP_TIMER_CALLBACK test_timer_callback;
    PVOID test_timer_callback_context;
    PTP_TIMER ptp_timer;
    THANDLE(THREADPOOL_TIMER) timer_instance = test_create_threadpool_and_start_timer(42, 2000, (void*)0x4243, &threadpool, &ptp_timer, &test_timer_callback, &test_timer_callback_context);

    THANDLE(THREADPOOL) other_threadpool = NULL;
    PTP_TIMER_CALLBACK other_timer_callback;
    PVOID other_timer_callback_context;
    PTP_TIMER other_ptp_timer;
    THANDLE(THREADPOOL_TIMER) other_timer_instance = test_create_threadpool_and_start_timer(42, 2000, (void*)0x4244, &other_threadpool, &other_ptp_timer, &other_timer_callback, &other_timer_callback_context);
    THANDLE_INITIALIZE_MOVE(THREADPOOL_TIMER)(&g_work_function_data.timer, &other_timer_instance);
    g_work_function_data.work_function_action = TEST_WORK_FUNCTION_ACTION_RELEASE_TIMER;

    STRICT_EXPECTED_CALL(test_work_function((void*)0x4243));
    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolTimer(other_ptp_timer, NULL, 0, 0));
    STRICT_EXPECTED_CALL(mocked_WaitForThreadpoolTimerCallbacks(other_ptp_timer, TRUE));
    STRICT_EXPECTED_CALL(mocked_CloseThreadpoolTimer(other_ptp_timer));
    STRICT_EXPECTED_CALL(srw_lock_ll_deinit(IGNORED_ARG));
    STRICT_EXPECTED_CALL(free(IGNORED_ARG));

    // act
    test_timer_callback(test_callback_instance, test_timer_callback_context, ptp_timer);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    // cleanup
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer_instance, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&other_threadpool, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_42_032: [ After work_function returns, on_timer_callback shall clear the timer callback recorded for the current thread without accessing context, which work_function can free by releasing the timer. ]*/
TEST_FUNCTION(threadpool_timer_cancel_after_the_timer_callback_returned_does_not_disassociate_the_thread)
{
    // arrange
    THANDLE(THREADPOOL) threadpool = NULL;
    PTP_TIMER_CALLBACK test_timer_callback;
    PVOID test_timer_callback_context;
    PTP_TIMER ptp_timer;
    THANDLE(THREADPOOL_TIMER) timer_instance = test_create_threadpool_and_start_timer(42, 2000, (void*)0x4243, &threadpool, &ptp_timer, &test_timer_callback, &test_timer_callback_context);
    test_timer_callback(test_callback_instance, test_timer_callback_context, ptp_timer);
    umock_c_reset_all_calls();

    STRICT_EXPECTED_CALL(interlocked_increment(IGNORED_ARG));
    STRICT_EXPECTED_CALL(srw_lock_ll_acquire_exclusive(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_SetThreadpoolTimer(ptp_timer, NULL, 0, 0));
    STRICT_EXPECTED_CALL(mocked_WaitForThreadpoolTimerCallbacks(ptp_timer, TRUE));
    STRICT_EXPECTED_CALL(srw_lock_ll_release_exclusive(IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));

    // act
    threadpool_timer_cancel(timer_instance);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    // cleanup
    THANDLE_ASSIGN(THREADPOOL_TIMER)(&timer_instance, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* on_work_callback_v2 */

/* Tests_SRS_THREADPOOL_WIN32_05_001: [ If context is NULL, on_work_callback_v2 shall Log Message with severity CRITICAL and terminate. ]*/
TEST_FUNCTION(on_work_callback_v2_with_NULL_context_returns)
{
    // arrange
    PTP_CALLBACK_ENVIRON cbe;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool(&cbe);

    PVOID test_work_item_context;
    PTP_WORK_CALLBACK test_work_callback_v2;
    PTP_WORK ptp_work;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_exchange(IGNORED_ARG, IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolWork(IGNORED_ARG, IGNORED_ARG, cbe))
        .CaptureArgumentValue_pfnwk(&test_work_callback_v2)
        .CaptureArgumentValue_pv(&test_work_item_context)
        .CaptureReturn(&ptp_work);

    // act
    THANDLE(THREADPOOL_WORK_ITEM) return_work_item_context = threadpool_create_work_item(threadpool, test_work_function, (void*)0x4243);
    ASSERT_IS_NOT_NULL(return_work_item_context);
    // assert
    ASSERT_ARE_EQUAL(void_ptr, return_work_item_context, (THANDLE(THREADPOOL_WORK_ITEM))test_work_item_context);

    umock_c_reset_all_calls();

    STRICT_EXPECTED_CALL(ps_util_terminate_process());

    // act
    test_work_callback_v2(NULL, NULL, ptp_work);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    // cleanup
    //TODO Needs to change, the cleanup park
    THANDLE_ASSIGN(THREADPOOL_WORK_ITEM)(&return_work_item_context, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_05_002: [ Otherwise context shall be used as the context created in threadpool_create_work_item. ] */
/* Tests_SRS_THREADPOOL_WIN32_05_003: [ The work_function callback passed to threadpool_create_work_item shall be called with the work_function_context as an argument. work_function_context was set inside the threadpool_create_work_item as an argument to CreateThreadpoolContext. ] */
TEST_FUNCTION(on_work_callback_v2_triggers_the_user_work_function)
{
    // arrange
    PTP_CALLBACK_ENVIRON cbe;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool(&cbe);

    PVOID test_work_item_context;
    PTP_WORK_CALLBACK test_work_callback_v2;
    PTP_WORK ptp_work;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_exchange(IGNORED_ARG, IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolWork(IGNORED_ARG, IGNORED_ARG, cbe))
        .CaptureArgumentValue_pfnwk(&test_work_callback_v2)
        .CaptureArgumentValue_pv(&test_work_item_context)
        .CaptureReturn(&ptp_work);
    STRICT_EXPECTED_CALL(mocked_SubmitThreadpoolWork(IGNORED_ARG))
        .ValidateArgumentValue_pwk(&ptp_work);

    // act
    THANDLE(THREADPOOL_WORK_ITEM) return_work_item_context = threadpool_create_work_item(threadpool, test_work_function, (void*)0x4243);
    threadpool_schedule_work_item(threadpool, return_work_item_context);

    // assert
    ASSERT_ARE_EQUAL(void_ptr, return_work_item_context, (THANDLE(THREADPOOL_WORK_ITEM))test_work_item_context);

    umock_c_reset_all_calls();

    STRICT_EXPECTED_CALL(test_work_function((void*)0x4243));

    // act
    test_work_callback_v2(NULL, test_work_item_context, ptp_work);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    // cleanup
    THANDLE_ASSIGN(THREADPOOL_WORK_ITEM)(&return_work_item_context, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_05_002: [ Otherwise context shall be used as the context created in threadpool_create_work_item. ] */
/* Tests_SRS_THREADPOOL_WIN32_05_003: [ The work_function callback passed to threadpool_create_work_item shall be called with the work_function_context as an argument. work_function_context was set inside the threadpool_create_work_item as an argument to CreateThreadpoolContext. ] */
TEST_FUNCTION(on_work_callback_v2_triggers_2_user_work_functions)
{
    // arrange
    PTP_CALLBACK_ENVIRON cbe;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool(&cbe);

    PVOID test_work_item_context_1;
    PTP_WORK_CALLBACK test_work_callback_v2;
    PTP_WORK ptp_work_1;
    PVOID test_work_item_context_2;
    PTP_WORK ptp_work_2;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_exchange(IGNORED_ARG, IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolWork(IGNORED_ARG, IGNORED_ARG, cbe))
        .CaptureArgumentValue_pfnwk(&test_work_callback_v2)
        .CaptureArgumentValue_pv(&test_work_item_context_1)
        .CaptureReturn(&ptp_work_1);
    STRICT_EXPECTED_CALL(mocked_SubmitThreadpoolWork(IGNORED_ARG))
        .ValidateArgumentValue_pwk(&ptp_work_1);

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_exchange(IGNORED_ARG, IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolWork(IGNORED_ARG, IGNORED_ARG, cbe))
        .CaptureArgumentValue_pfnwk(&test_work_callback_v2)
        .CaptureArgumentValue_pv(&test_work_item_context_2)
        .CaptureReturn(&ptp_work_2);
    STRICT_EXPECTED_CALL(mocked_SubmitThreadpoolWork(IGNORED_ARG))
        .ValidateArgumentValue_pwk(&ptp_work_2);


    // act
    THANDLE(THREADPOOL_WORK_ITEM) return_work_item_context_1 = threadpool_create_work_item(threadpool, test_work_function, (void*)0x4243);
    threadpool_schedule_work_item(threadpool, return_work_item_context_1);
    ASSERT_ARE_EQUAL(void_ptr, return_work_item_context_1, (THANDLE(THREADPOOL_WORK_ITEM))test_work_item_context_1);

    THANDLE(THREADPOOL_WORK_ITEM) return_work_item_context_2 = threadpool_create_work_item(threadpool, test_work_function, (void*)0x4244);
    threadpool_schedule_work_item(threadpool, return_work_item_context_2);
    ASSERT_ARE_EQUAL(void_ptr, return_work_item_context_2, (THANDLE(THREADPOOL_WORK_ITEM))test_work_item_context_2);

    umock_c_reset_all_calls();

    STRICT_EXPECTED_CALL(test_work_function((void*)0x4243));
    STRICT_EXPECTED_CALL(test_work_function((void*)0x4244));

    // act
    test_work_callback_v2(NULL, test_work_item_context_1, ptp_work_1);
    test_work_callback_v2(NULL, test_work_item_context_2, ptp_work_2);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    // cleanup
    THANDLE_ASSIGN(THREADPOOL_WORK_ITEM)(&return_work_item_context_1, NULL);
    THANDLE_ASSIGN(THREADPOOL_WORK_ITEM)(&return_work_item_context_2, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_05_002: [ Otherwise context shall be used as the context created in threadpool_create_work_item. ] */
/* Tests_SRS_THREADPOOL_WIN32_05_003: [ The work_function callback passed to threadpool_create_work_item shall be called with the work_function_context as an argument. work_function_context was set inside the threadpool_create_work_item as an argument to CreateThreadpoolContext. ] */
TEST_FUNCTION(on_work_callback_v2_triggers_the_user_work_function_with_NULL_work_function_context)
{
    // arrange
    PTP_CALLBACK_ENVIRON cbe;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool(&cbe);

    PVOID test_work_item_context;
    PTP_WORK_CALLBACK test_work_callback_v2;
    PTP_WORK ptp_work;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_exchange(IGNORED_ARG, IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolWork(IGNORED_ARG, IGNORED_ARG, cbe))
        .CaptureArgumentValue_pfnwk(&test_work_callback_v2)
        .CaptureArgumentValue_pv(&test_work_item_context)
        .CaptureReturn(&ptp_work);
    STRICT_EXPECTED_CALL(mocked_SubmitThreadpoolWork(IGNORED_ARG))
        .ValidateArgumentValue_pwk(&ptp_work);

    // act
    THANDLE(THREADPOOL_WORK_ITEM) return_work_item_context = threadpool_create_work_item(threadpool, test_work_function, NULL);
    threadpool_schedule_work_item(threadpool, return_work_item_context);

    // assert
    ASSERT_ARE_EQUAL(void_ptr, return_work_item_context, (THANDLE(THREADPOOL_WORK_ITEM)) test_work_item_context);

    umock_c_reset_all_calls();

    STRICT_EXPECTED_CALL(test_work_function(NULL));

    // act
    test_work_callback_v2(NULL, test_work_item_context, ptp_work);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    // cleanup
    THANDLE_ASSIGN(THREADPOOL_WORK_ITEM)(&return_work_item_context, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* threadpool_create_work_item */

/* Tests_SRS_THREADPOOL_WIN32_05_004: [ If threadpool is NULL, threadpool_create_work_item shall fail and return a NULL value. ] */

TEST_FUNCTION(threadpool_create_work_item_fails_for_NULL_threadpool)
{
    // arrange

    // act
    THANDLE(THREADPOOL_WORK_ITEM) return_work_item_context = threadpool_create_work_item(NULL, test_work_function, (void*)0x4243);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_EQUAL(void_ptr, NULL, return_work_item_context);
}

/* Tests_SRS_THREADPOOL_WIN32_05_005: [ If work_function is NULL, threadpool_create_work_item shall fail and return a NULL value. ] */

TEST_FUNCTION(threadpool_create_work_item_fails_for_NULL_test_work_function)
{
    // arrange
    PTP_CALLBACK_ENVIRON cbe;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool(&cbe);

    // act
    THANDLE(THREADPOOL_WORK_ITEM) return_work_item_context = threadpool_create_work_item(threadpool, NULL, (void*)0x4243);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_EQUAL(void_ptr, NULL, return_work_item_context);

    // cleanup

    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_05_007: [ If any error occurs, threadpool_create_work_item shall fail and return a NULL value. ]*/
/* Tests_SRS_THREADPOOL_WIN32_05_010: [ If any error occurs, threadpool_create_work_item shall fail, free the newly created context and return a NULL value. ]*/
TEST_FUNCTION(when_underlying_calls_fail_threadpool_create_work_item_fails)
{
    // arrange
    PTP_CALLBACK_ENVIRON cbe;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool(&cbe);

    size_t i;
    PTP_WORK ptp_work;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolWork(IGNORED_ARG, IGNORED_ARG, cbe))
        .CaptureReturn(&ptp_work);

    umock_c_negative_tests_snapshot();

    for (i = 0; i < umock_c_negative_tests_call_count(); i++)
    {
        if (umock_c_negative_tests_can_call_fail(i))
        {
            umock_c_negative_tests_reset();
            umock_c_negative_tests_fail_call(i);

            // act
            THANDLE(THREADPOOL_WORK_ITEM) result = threadpool_create_work_item(threadpool, test_work_function, (void*)0x4243);

            // assert
            ASSERT_ARE_EQUAL(void_ptr, NULL, result, "On failed call %zu", i);
        }
    }

    // cleanup
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_05_006: [ Otherwise threadpool_create_work_item shall allocate a context of type THANDLE(THREADPOOL_WORK_ITEM) with the dispose function being threadpool_dispose_work_item. ] */
/* Tests_SRS_THREADPOOL_WIN32_05_008: [ threadpool_create_work_item shall create threadpool_work_item member variable ptp_work of type PTP_WORK by calling CreateThreadpoolWork to set the callback function as on_work_callback_v2. ] */
/* Tests_SRS_THREADPOOL_WIN32_05_009: [ If there are no errors then this threadpool_work_item of type THANDLE(THREADPOOL_WORK_ITEM) would be returned indicating a succcess to the caller. ] */
TEST_FUNCTION(threadpool_create_work_item_succeeds)
{
    // arrange
    PTP_CALLBACK_ENVIRON cbe;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool(&cbe);

    PVOID test_work_item_context;
    PTP_WORK_CALLBACK test_work_callback_v2;
    PTP_WORK ptp_work;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_exchange(IGNORED_ARG, IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolWork(IGNORED_ARG, IGNORED_ARG, cbe))
        .CaptureArgumentValue_pfnwk(&test_work_callback_v2)
        .CaptureArgumentValue_pv(&test_work_item_context)
        .CaptureReturn(&ptp_work);

    // act
    THANDLE(THREADPOOL_WORK_ITEM) return_work_item_context = threadpool_create_work_item(threadpool, test_work_function, (void*)0x4243);

    // assert
    ASSERT_ARE_EQUAL(void_ptr, return_work_item_context, (THANDLE(THREADPOOL_WORK_ITEM))test_work_item_context);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    // cleanup
    THANDLE_ASSIGN(THREADPOOL_WORK_ITEM)(&return_work_item_context, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* threadpool_schedule_work_item */

/* Tests_SRS_THREADPOOL_WIN32_05_011: [ If threadpool is NULL, threadpool_schedule_work_item shall fail and return a non-zero value. ] */
TEST_FUNCTION(threadpool_schedule_work_item_fails_for_NULL_threadpool)
{
    // arrange
    int schedule_return_status;

    // act
    schedule_return_status = threadpool_schedule_work_item(NULL, (void*)0x4243);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_NOT_EQUAL(int, 0, schedule_return_status);
}

/* Tests_SRS_THREADPOOL_WIN32_05_012: [ If threadpool_work_item is NULL, threadpool_schedule_work_item shall fail and return a non-zero value. ] */
TEST_FUNCTION(threadpool_schedule_work_item_fails_for_NULL_work_item_context)
{
    // arrange
    int schedule_return_status;
    PTP_CALLBACK_ENVIRON cbe;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool(&cbe);

    // act
    schedule_return_status = threadpool_schedule_work_item(threadpool, NULL);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
    ASSERT_ARE_NOT_EQUAL(int, 0, schedule_return_status);

    // cleanup

    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* Tests_SRS_THREADPOOL_WIN32_05_013: [ threadpool_schedule_work_item shall call SubmitThreadpoolWork to submit the work item for execution. ] */
TEST_FUNCTION(threadpool_schedule_work_item_succeeds)
{
    // arrange
    int schedule_return_status = 0;
    PTP_CALLBACK_ENVIRON cbe;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool(&cbe);

    PVOID test_work_item_context;
    PTP_WORK_CALLBACK test_work_callback_v2;
    PTP_WORK ptp_work;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_exchange(IGNORED_ARG, IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolWork(IGNORED_ARG, IGNORED_ARG, cbe))
        .CaptureArgumentValue_pfnwk(&test_work_callback_v2)
        .CaptureArgumentValue_pv(&test_work_item_context)
        .CaptureReturn(&ptp_work);

    THANDLE(THREADPOOL_WORK_ITEM) return_work_item_context = threadpool_create_work_item(threadpool, test_work_function, (void*)0x4243);
    ASSERT_ARE_EQUAL(void_ptr, return_work_item_context, (THANDLE(THREADPOOL_WORK_ITEM))test_work_item_context);
    umock_c_reset_all_calls();

    STRICT_EXPECTED_CALL(mocked_SubmitThreadpoolWork(IGNORED_ARG))
        .ValidateArgumentValue_pwk(&ptp_work);

    // act
    schedule_return_status = threadpool_schedule_work_item(threadpool, return_work_item_context);

    // assert
    ASSERT_ARE_EQUAL(int, 0, schedule_return_status);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    // cleanup
    THANDLE_ASSIGN(THREADPOOL_WORK_ITEM)(&return_work_item_context, NULL);
    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

/* threadpool_destroy_work_item */

/* Tests_SRS_THREADPOOL_WIN32_05_016: [ threadpool_destroy_work_item shall call WaitForThreadpoolWorkCallbacks to wait on all outstanding tasks being scheduled on this ptp_work. ] * /
/* Tests_SRS_THREADPOOL_WIN32_05_017: [ threadpool_dispose_work_item shall call CloseThreadpoolWork to close ptp_work. ] */
TEST_FUNCTION(threadpool_destroy_work_item_succeeds)
{
    // arrange
    int schedule_return_status = 0;
    PTP_CALLBACK_ENVIRON cbe;
    THANDLE(THREADPOOL) threadpool = test_create_threadpool(&cbe);

    PVOID test_work_item_context;
    PTP_WORK_CALLBACK test_work_callback_v2;
    PTP_WORK ptp_work;

    STRICT_EXPECTED_CALL(malloc(IGNORED_ARG));
    STRICT_EXPECTED_CALL(interlocked_exchange(IGNORED_ARG, IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_CreateThreadpoolWork(IGNORED_ARG, IGNORED_ARG, cbe))
        .CaptureArgumentValue_pfnwk(&test_work_callback_v2)
        .CaptureArgumentValue_pv(&test_work_item_context)
        .CaptureReturn(&ptp_work);

    THANDLE(THREADPOOL_WORK_ITEM) return_work_item_context = threadpool_create_work_item(threadpool, test_work_function, (void*)0x4243);
    ASSERT_ARE_EQUAL(void_ptr, return_work_item_context, (THANDLE(THREADPOOL_WORK_ITEM))test_work_item_context);
    umock_c_reset_all_calls();

    STRICT_EXPECTED_CALL(mocked_SubmitThreadpoolWork(IGNORED_ARG))
        .ValidateArgumentValue_pwk(&ptp_work);
    STRICT_EXPECTED_CALL(test_work_function((void*)0x4243));

    // act
    schedule_return_status = threadpool_schedule_work_item(threadpool, return_work_item_context);
    ASSERT_ARE_EQUAL(int, 0, schedule_return_status);
    umock_c_reset_all_calls();

    STRICT_EXPECTED_CALL(interlocked_decrement(IGNORED_ARG));
    STRICT_EXPECTED_CALL(mocked_WaitForThreadpoolWorkCallbacks(ptp_work, false));
    STRICT_EXPECTED_CALL(mocked_CloseThreadpoolWork(ptp_work));
    STRICT_EXPECTED_CALL(free(IGNORED_ARG));

    THANDLE_ASSIGN(THREADPOOL_WORK_ITEM)(&return_work_item_context, NULL);

    // assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    // cleanup

    THANDLE_ASSIGN(THREADPOOL)(&threadpool, NULL);
}

END_TEST_SUITE(TEST_SUITE_NAME_FROM_CMAKE)
