#Copyright (c) Microsoft. All rights reserved.
#Licensed under the MIT license. See LICENSE file in the project root for full license information.

set(c_pal_mocked_new_delete_h_files
    inc/c_pal_test_helpers/mocked_new_delete.h
)

set(c_pal_mocked_new_delete_cpp_files
    src/mocked_new_delete_with_reals.cpp
)

FILE(GLOB c_pal_mocked_new_delete_md_files "devdoc/*.md")
SOURCE_GROUP(devdoc FILES ${c_pal_mocked_new_delete_md_files})

# Separate from c_pal because it replaces the global operator new/delete in every binary that links it.
add_library(c_pal_mocked_new_delete STATIC ${c_pal_mocked_new_delete_h_files} ${c_pal_mocked_new_delete_cpp_files} ${c_pal_mocked_new_delete_md_files})
target_include_directories(c_pal_mocked_new_delete PUBLIC ${CMAKE_CURRENT_LIST_DIR}/inc)
target_link_libraries(c_pal_mocked_new_delete c_pal_reals)

if(${run_unittests})
    build_test_folder(tests/mocked_new_delete_ut)
    build_test_folder(tests/mocked_new_delete_with_reals_ut)
endif()
