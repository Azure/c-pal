#Copyright (c) Microsoft. All rights reserved.
#Licensed under the MIT license. See LICENSE file in the project root for full license information.

set(theseTestsName mocked_new_delete_ut)

set(${theseTestsName}_cpp_files
    ${theseTestsName}.cpp
    ../../src/mocked_new_delete.cpp
)

set(${theseTestsName}_h_files
    ../../inc/c_pal_test_helpers/mocked_new_delete.h
)

include_directories(${CMAKE_CURRENT_LIST_DIR}/../../inc)

build_test_artifacts(${theseTestsName} "tests/c_pal/test_helpers" ADDITIONAL_LIBS c_pal c_pal_reals
    MOCK_PRECOMPILE_HEADERS
        "c_pal/gballoc_hl.h"
        "c_pal/srw_lock.h"
        "c_pal_test_helpers/mocked_new_delete.h"
)
