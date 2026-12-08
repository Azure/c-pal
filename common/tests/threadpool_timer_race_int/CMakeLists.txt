#Copyright (c) Microsoft. All rights reserved.
#Licensed under the MIT license. See LICENSE file in the project root for full license information.

set(theseTestsName threadpool_timer_race_int)

set(${theseTestsName}_test_files
    ${theseTestsName}.c
)

# the threadpool of the platform, built with the hooks
if(MSVC)
    set(${theseTestsName}_c_files
        ${theseTestsName}_win32.c
    )
else()
    set(${theseTestsName}_c_files
        ${theseTestsName}_linux.c
    )
endif()

set(${theseTestsName}_h_files
    ${theseTestsName}_hooks.h
)

build_test_artifacts(${theseTestsName} "tests/c_pal/common" ADDITIONAL_LIBS pal_interfaces c_pal)
