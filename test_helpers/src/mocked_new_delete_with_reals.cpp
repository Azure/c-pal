// Copyright (c) Microsoft. All rights reserved.
// Licensed under the MIT license. See LICENSE file in the project root for full license information.

// Builds mocked_new_delete against the real_ functions, the same way the c_pal_reals libraries are built,
// so that test suites mocking c_pal/srw_lock.h or c_pal/gballoc_hl.h do not intercept its locking and allocation.

#include "real_gballoc_hl_renames.h" // IWYU pragma: keep
#include "real_srw_lock_renames.h" // IWYU pragma: keep

#include "mocked_new_delete.cpp"
