// Copyright (c) Microsoft. All rights reserved.
// Licensed under the MIT license. See LICENSE file in the project root for full license information.

#include <cstddef>
#include <new>

#include "testrunnerswitcher.h"
#include "umock_c/umock_c.h"
#include "umock_c/umocktypes_bool.h"
#include "umock_c/umocktypes_charptr.h"

#include "c_pal/gballoc_hl_redirect.h"

#include "macro_utils/macro_utils.h"

#include "real_gballoc_hl.h"
#include "real_srw_lock.h"

#define TEST_ALLOCATION_SIZE ((size_t)32)

MU_DEFINE_ENUM_STRINGS(UMOCK_C_ERROR_CODE, UMOCK_C_ERROR_CODE_VALUES)

static void on_umock_c_error(UMOCK_C_ERROR_CODE error_code)
{
    ASSERT_FAIL("umock_c reported error :%" PRI_MU_ENUM "", MU_ENUM_VALUE(UMOCK_C_ERROR_CODE, error_code));
}

BEGIN_TEST_SUITE(TEST_SUITE_NAME_FROM_CMAKE)

TEST_SUITE_INITIALIZE(suite_init)
{
    ASSERT_ARE_EQUAL(int, 0, real_gballoc_hl_init(nullptr, nullptr));
    ASSERT_ARE_EQUAL(int, 0, umock_c_init(on_umock_c_error));
    ASSERT_ARE_EQUAL(int, 0, umocktypes_bool_register_types());
    ASSERT_ARE_EQUAL(int, 0, umocktypes_charptr_register_types());

    REGISTER_UMOCK_ALIAS_TYPE(SRW_LOCK_HANDLE, void*);

    REGISTER_GBALLOC_HL_GLOBAL_MOCK_HOOK();
    REGISTER_SRW_LOCK_GLOBAL_MOCK_HOOK();
    REGISTER_GLOBAL_MOCK_HOOK(mocked_new_delete_malloc, real_gballoc_hl_malloc);
    REGISTER_GLOBAL_MOCK_FAIL_RETURN(mocked_new_delete_malloc, nullptr);
    REGISTER_GLOBAL_MOCK_HOOK(mocked_new_delete_free, real_gballoc_hl_free);
}

TEST_SUITE_CLEANUP(suite_cleanup)
{
    umock_c_deinit();
    real_gballoc_hl_deinit();
}

TEST_FUNCTION_INITIALIZE(method_init)
{
    ASSERT_ARE_EQUAL(int, 0, mocked_new_delete_enable());
    mocked_new_delete_lock();
    umock_c_reset_all_calls();
    mocked_new_delete_unlock();
}

TEST_FUNCTION_CLEANUP(method_cleanup)
{
    mocked_new_delete_disable();
}

/*Tests_SRS_MOCKED_NEW_DELETE_16_015: [ If mocked_new_delete is disabled, operator new shall allocate memory by calling malloc with size. ]*/
TEST_FUNCTION(operator_new_when_mocked_new_delete_is_disabled_records_no_call_when_gballoc_hl_is_mocked)
{
    ///arrange
    mocked_new_delete_disable();

    ///act
    void* ptr = ::operator new(TEST_ALLOCATION_SIZE);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    ///cleanup
    ::operator delete(ptr);
}

/*Tests_SRS_MOCKED_NEW_DELETE_16_018: [ operator new shall allocate memory by calling mocked_new_delete_malloc with size. ]*/
TEST_FUNCTION(operator_new_records_only_mocked_new_delete_malloc_when_srw_lock_and_gballoc_hl_are_mocked)
{
    ///arrange
    STRICT_EXPECTED_CALL(mocked_new_delete_malloc(TEST_ALLOCATION_SIZE));

    ///act
    void* ptr = ::operator new(TEST_ALLOCATION_SIZE);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());

    ///cleanup
    ::operator delete(ptr);
}

/*Tests_SRS_MOCKED_NEW_DELETE_16_041: [ If mocked_new_delete is disabled, operator delete shall free ptr by calling free. ]*/
TEST_FUNCTION(operator_delete_when_mocked_new_delete_is_disabled_records_no_call_when_gballoc_hl_is_mocked)
{
    ///arrange
    mocked_new_delete_disable();
    void* ptr = ::operator new(TEST_ALLOCATION_SIZE);
    umock_c_reset_all_calls();

    ///act
    ::operator delete(ptr);

    ///assert
    ASSERT_ARE_EQUAL(char_ptr, umock_c_get_expected_calls(), umock_c_get_actual_calls());
}

END_TEST_SUITE(TEST_SUITE_NAME_FROM_CMAKE)
