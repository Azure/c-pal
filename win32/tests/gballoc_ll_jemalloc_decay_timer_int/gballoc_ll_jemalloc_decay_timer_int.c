// Copyright (c) Microsoft. All rights reserved.
// Licensed under the MIT license. See LICENSE file in the project root for full license information.

#include <stdlib.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "macro_utils/macro_utils.h"
#include "testrunnerswitcher.h"

#include "c_logging/logger.h"

#include "c_pal/gballoc_ll.h"
#include "c_pal/threadapi.h"

#include "jemalloc/jemalloc.h"

#define DECAY_TIMER_TEST_ALLOCATIONS 64
#define DECAY_TIMER_TEST_ALLOCATION_SIZE (1024 * 1024)

// Creates an arena with a 100 ms dirty decay, frees 64 MB in it, waits 1 second without using the arena, and returns its dirty page count
static size_t get_dirty_pages_after_idle_wait(void)
{
    unsigned arena_ind;
    size_t arena_ind_size = sizeof(arena_ind);
    ASSERT_ARE_EQUAL(int, 0, je_mallctl("arenas.create", &arena_ind, &arena_ind_size, NULL, 0));

    char command[64];
    int64_t dirty_decay_ms = 100;
    (void)snprintf(command, sizeof(command), "arena.%u.dirty_decay_ms", arena_ind);
    ASSERT_ARE_EQUAL(int, 0, je_mallctl(command, NULL, NULL, &dirty_decay_ms, sizeof(dirty_decay_ms)));

    void* ptr[DECAY_TIMER_TEST_ALLOCATIONS];
    for (uint32_t i = 0; i < DECAY_TIMER_TEST_ALLOCATIONS; i++)
    {
        ptr[i] = je_mallocx(DECAY_TIMER_TEST_ALLOCATION_SIZE, MALLOCX_ARENA(arena_ind) | MALLOCX_TCACHE_NONE);
        ASSERT_IS_NOT_NULL(ptr[i]);
        (void)memset(ptr[i], 0xA5, DECAY_TIMER_TEST_ALLOCATION_SIZE);
    }
    for (uint32_t i = 0; i < DECAY_TIMER_TEST_ALLOCATIONS; i++)
    {
        je_dallocx(ptr[i], MALLOCX_TCACHE_NONE);
    }

    ThreadAPI_Sleep(1000);

    // refresh the stats
    uint64_t epoch = 1;
    size_t epoch_size = sizeof(epoch);
    ASSERT_ARE_EQUAL(int, 0, je_mallctl("epoch", &epoch, &epoch_size, &epoch, epoch_size));

    size_t pdirty;
    size_t pdirty_size = sizeof(pdirty);
    (void)snprintf(command, sizeof(command), "stats.arenas.%u.pdirty", arena_ind);
    ASSERT_ARE_EQUAL(int, 0, je_mallctl(command, &pdirty, &pdirty_size, NULL, 0));
    LogInfo("arena %u has %zu dirty pages after 1 second", arena_ind, pdirty);

    (void)snprintf(command, sizeof(command), "arena.%u.destroy", arena_ind);
    ASSERT_ARE_EQUAL(int, 0, je_mallctl(command, NULL, NULL, NULL, 0));

    return pdirty;
}

BEGIN_TEST_SUITE(TEST_SUITE_NAME_FROM_CMAKE)

TEST_SUITE_INITIALIZE(TestClassInitialize)
{
    ASSERT_ARE_EQUAL(int, 0, gballoc_ll_init(NULL));
}

TEST_SUITE_CLEANUP(TestClassCleanup)
{
    gballoc_ll_deinit();
}

TEST_FUNCTION_INITIALIZE(TestMethodInitialize)
{
}

TEST_FUNCTION_CLEANUP(TestMethodCleanup)
{
    uint32_t period_ms = 0;
    ASSERT_ARE_EQUAL(int, 0, gballoc_ll_set_option("decay_timer_period", &period_ms));
}

TEST_FUNCTION(gballoc_ll_set_option_without_decay_timer_keeps_dirty_pages_of_an_idle_arena)
{
    ///arrange
    uint32_t period_ms = 0;
    ASSERT_ARE_EQUAL(int, 0, gballoc_ll_set_option("decay_timer_period", &period_ms));

    ///act
    size_t pdirty = get_dirty_pages_after_idle_wait();

    ///assert
    ASSERT_IS_TRUE(pdirty > 0);
}

TEST_FUNCTION(gballoc_ll_set_option_with_decay_timer_purges_dirty_pages_of_an_idle_arena)
{
    ///arrange
    uint32_t period_ms = 50;
    ASSERT_ARE_EQUAL(int, 0, gballoc_ll_set_option("decay_timer_period", &period_ms));

    ///act
    size_t pdirty = get_dirty_pages_after_idle_wait();

    ///assert
    ASSERT_ARE_EQUAL(size_t, 0, pdirty);
}

TEST_FUNCTION(gballoc_ll_deinit_stops_the_decay_timer)
{
    ///arrange
    uint32_t period_ms = 50;
    ASSERT_ARE_EQUAL(int, 0, gballoc_ll_set_option("decay_timer_period", &period_ms));

    ///act
    gballoc_ll_deinit();

    ///assert
    size_t pdirty = get_dirty_pages_after_idle_wait();
    ASSERT_IS_TRUE(pdirty > 0);
}

END_TEST_SUITE(TEST_SUITE_NAME_FROM_CMAKE)
