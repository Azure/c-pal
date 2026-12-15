# gballoc_ll_jemalloc requirements

## Overview

gballoc_ll_jemalloc is a module that delegates all call of its APIs to the ones from jemalloc.

## References
[jemalloc](https://github.com/jemalloc/jemalloc)


## Exposed API

```c
    MOCKABLE_FUNCTION(, int, gballoc_ll_init, void*, params);
    MOCKABLE_FUNCTION(, void, gballoc_ll_deinit);

    MOCKABLE_FUNCTION(, void*, gballoc_ll_malloc, size_t, size);
    MOCKABLE_FUNCTION(, void*, gballoc_ll_malloc_2, size_t, nmemb, size_t, size);
    MOCKABLE_FUNCTION(, void*, gballoc_ll_malloc_flex, size_t, base, size_t, nmemb, size_t, size);
    MOCKABLE_FUNCTION(, void*, gballoc_ll_malloc_aligned, size_t, alignment, size_t, size);
    MOCKABLE_FUNCTION(, void, gballoc_ll_free, void*, ptr);
    MOCKABLE_FUNCTION(, void, gballoc_ll_free_aligned, void*, ptr);
    MOCKABLE_FUNCTION(, void*, gballoc_ll_calloc, size_t, nmemb, size_t, size);
    MOCKABLE_FUNCTION(, void*, gballoc_ll_realloc, void*, ptr, size_t, size);
    MOCKABLE_FUNCTION(, void*, gballoc_ll_realloc_2, void*, ptr, size_t, nmemb, size_t, size);
    MOCKABLE_FUNCTION(, void*, gballoc_ll_realloc_flex, void*, ptr, size_t, base, size_t, nmemb, size_t, size);

    MOCKABLE_FUNCTION(, size_t, gballoc_ll_size, void*, ptr);

    MOCKABLE_FUNCTION(, void, gballoc_ll_print_stats);

    MOCKABLE_FUNCTION(, int, gballoc_ll_set_option, const char*, option_name, void*, option_value);
```

### gballoc_ll_init
```c
MOCKABLE_FUNCTION(, int, gballoc_ll_init, void*, params);
```

`gballoc_ll_init` returns. `params` exists as a placeholder and is ignored. This function is not thread-safe.

`gballoc_ll_init` also forces jemalloc's one-time global initialization to run on the calling (single) thread. jemalloc initializes lazily on its first allocation, and that one-time initialization is not safe to run concurrently; without this priming, several threads making the process's first ever allocation at the same time race jemalloc's initialization and corrupt its global state. `je_malloc_conf` (if used) must therefore be configured before `gballoc_ll_init` is called.

**SRS_GBALLOC_LL_JEMALLOC_02_011: [** `gballoc_ll_init` shall force jemalloc's one-time initialization to run on the calling thread by calling `je_malloc`. **]**

**SRS_GBALLOC_LL_JEMALLOC_02_012: [** If `je_malloc` fails then `gballoc_ll_init` shall fail and return a non-zero value. **]**

**SRS_GBALLOC_LL_JEMALLOC_02_013: [** `gballoc_ll_init` shall free the priming allocation by calling `je_free`. **]**

**SRS_GBALLOC_LL_JEMALLOC_01_001: [** `gballoc_ll_init` shall return 0. **]**


### gballoc_ll_deinit
```c
MOCKABLE_FUNCTION(, void, gballoc_ll_deinit);
```

`gballoc_ll_deinit` stops the decay timer thread, if it is running, and returns.

**SRS_GBALLOC_LL_JEMALLOC_22_004: [** If the decay timer thread is running, `gballoc_ll_deinit` shall stop it. **]**

**SRS_GBALLOC_LL_JEMALLOC_01_002: [** `gballoc_ll_deinit` shall return. **]**

### gballoc_ll_malloc
```c
MOCKABLE_FUNCTION(, void*, gballoc_ll_malloc, size_t, size);
```

`gballoc_ll_malloc` calls `je_malloc` and return a memory area of `size` bytes.

**SRS_GBALLOC_LL_JEMALLOC_01_003: [** `gballoc_ll_malloc` shall call `je_malloc` and returns what `je_malloc` returned. **]**


### gballoc_ll_malloc_2
```c
MOCKABLE_FUNCTION(, void*, gballoc_ll_malloc_2, size_t, nmemb, size_t, size);
```

`gballoc_ll_malloc_2` returns what `je_malloc` returns when called with `nmemb`*`size`. This is useful for example when allocating a pointer to an array of `nmemb` elements each having `size` size. The function checks for arithmetic overflows.

**SRS_GBALLOC_LL_JEMALLOC_02_001: [** If `nmemb` * `size` exceeds `SIZE_MAX` then `gballoc_ll_malloc_2` shall fail and return `NULL`. **]**

**SRS_GBALLOC_LL_JEMALLOC_02_002: [** `gballoc_ll_malloc_2` shall call `je_malloc(nmemb*size)` and returns what `je_malloc` returned. **]**


### gballoc_ll_malloc_flex
```c
MOCKABLE_FUNCTION(, void*, gballoc_ll_malloc_flex, size_t, base, size_t, nmemb, size_t, size);
```

`gballoc_ll_malloc_flex` returns what `je_malloc` returns when called with `base + nmemb * size`. This is useful for example when allocating a structure with a flexible array member. The function checks for arithmetic overflows.

**SRS_GBALLOC_LL_JEMALLOC_02_004: [** If `base` + `nmemb` * `size` exceeds `SIZE_MAX` then `gballoc_ll_malloc_flex` shall fail and return `NULL`. **]**

**SRS_GBALLOC_LL_JEMALLOC_02_005: [** `gballoc_ll_malloc_flex` shall return what `je_malloc(base + nmemb * size)` returns. **]**


### gballoc_ll_malloc_aligned
```c
MOCKABLE_FUNCTION(, void*, gballoc_ll_malloc_aligned, size_t, alignment, size_t, size);
```

`gballoc_ll_malloc_aligned` calls `je_mallocx` and return a memory area of `size` bytes aligned to `alignment`. `alignment` has to be a power of 2 and at least `sizeof(void*)`.

**SRS_GBALLOC_LL_JEMALLOC_22_001: [** If `alignment` is not a power of 2 or is less than `sizeof(void*)` then `gballoc_ll_malloc_aligned` shall fail and return `NULL`. **]**

**SRS_GBALLOC_LL_JEMALLOC_22_002: [** `gballoc_ll_malloc_aligned` shall call `je_mallocx(size, MALLOCX_ALIGN(alignment))` and return what `je_mallocx` returned. **]**

### gballoc_ll_free_aligned
```c
MOCKABLE_FUNCTION(, void, gballoc_ll_free_aligned, void*, ptr);
```

`gballoc_ll_free_aligned` frees `ptr`.

**SRS_GBALLOC_LL_JEMALLOC_22_003: [** `gballoc_ll_free_aligned` shall call `je_free(ptr)`. **]**


### gballoc_ll_free
```c
MOCKABLE_FUNCTION(, void, gballoc_ll_free, void*, ptr);
```

`gballoc_ll_free` frees `ptr`.

**SRS_GBALLOC_LL_JEMALLOC_01_004: [** `gballoc_ll_free` shall call `je_free(ptr)`. **]**


### gballoc_ll_calloc
```c
MOCKABLE_FUNCTION(, void*, gballoc_ll_calloc, size_t, nmemb, size_t, size);
```

`gballoc_ll_calloc` returns a memory area of `nmemb*size` bytes initialized to 0.

**SRS_GBALLOC_LL_JEMALLOC_01_005: [** `gballoc_ll_calloc` shall call `je_calloc(nmemb, size)` and return what `je_calloc` returned. **]**


### gballoc_ll_realloc
```c
MOCKABLE_FUNCTION(, void*, gballoc_ll_realloc, void*, ptr, size_t, size);
```

`gballoc_ll_realloc` reallocates `ptr` to have size `size`.

**SRS_GBALLOC_LL_JEMALLOC_01_006: [** `gballoc_ll_realloc` calls `je_realloc(ptr, size)` and returns what `je_realloc` returned. **]**


### gballoc_ll_realloc_2
```c
MOCKABLE_FUNCTION(, void*, gballoc_ll_realloc_2, void*, ptr, size_t, nmemb, size_t, size);
```

`gballoc_ll_realloc_2` calls `je_realloc(ptr, nmemb * size)`. This is useful for example when resizing a previously allocated array of elements. The function checks for arithmetic overflows.

**SRS_GBALLOC_LL_JEMALLOC_02_006: [** If `nmemb` * `size` exceeds `SIZE_MAX` then `gballoc_ll_realloc_2` shall fail and return `NULL`. **]**

**SRS_GBALLOC_LL_JEMALLOC_02_007: [** `gballoc_ll_realloc_2` shall return what `je_realloc(ptr, nmemb * size)` returns. **]**


### gballoc_ll_realloc_flex
```c
MOCKABLE_FUNCTION(, void*, gballoc_ll_realloc_flex, void*, ptr, size_t, base, size_t, nmemb, size_t, size);
```

`gballoc_ll_realloc_flex` calls `je_realloc(ptr, base + nmemb * size)`. This is useful when reallocating a structure that has a flexible array member. The function checks for arithmetic overflows.

**SRS_GBALLOC_LL_JEMALLOC_02_008: [** If `nmemb` * `size` exceeds `SIZE_MAX` then `gballoc_ll_realloc_flex` shall fail and return `NULL`. **]**

**SRS_GBALLOC_LL_JEMALLOC_02_009: [** If `base` + `nmemb` * `size` exceeds `SIZE_MAX` then `gballoc_ll_realloc_flex` shall fail and return `NULL`. **]**

**SRS_GBALLOC_LL_JEMALLOC_02_010: [** `gballoc_ll_realloc_flex` shall return what `je_realloc(ptr, base + nmemb * size)` returns. **]**

### gballoc_ll_size
```c
MOCKABLE_FUNCTION(, size_t, gballoc_ll_size, void*, ptr);
```

`gballoc_ll_size` returns the size of the memory block at `ptr`.

**SRS_GBALLOC_LL_JEMALLOC_01_007: [** `gballoc_ll_size` shall call `je_malloc_usable_size` and return what `je_malloc_usable_size` returned. **]**

### gballoc_ll_print_stats

```c
MOCKABLE_FUNCTION(, void, gballoc_ll_print_stats);
```

`gballoc_ll_print_stats` prints the memory allocation statistics.

**SRS_GBALLOC_LL_JEMALLOC_01_008: [** `gballoc_ll_print_stats` shall call `je_malloc_stats_print` and pass to it `jemalloc_print_stats_callback` as print callback. **]**

### jemalloc_print_stats_callback

```c
static void jemalloc_print_stats_callback(void* context, const char* text)
```

`jemalloc_print_stats_callback` is the callback that logs the stats information.

**SRS_GBALLOC_LL_JEMALLOC_01_009: [** If `text` is NULL, `jemalloc_print_stats_callback` shall return. **]**

**SRS_GBALLOC_LL_JEMALLOC_01_010: [** Otherwise, `jemalloc_print_stats_callback` shall print (log) `text`, breaking it does in chunks of `LOG_MAX_MESSAGE_LENGTH / 2`. **]**

### gballoc_ll_set_option

```c
MOCKABLE_FUNCTION(, int, gballoc_ll_set_option, const char*, option_name, void*, option_value);
```

`gballoc_ll_set_option` sets the option `option_name` to `option_value`.

Calls that set `decay_timer_period` and calls to `gballoc_ll_deinit` can run at the same time; they stop and start the decay timer thread one at a time.

**SRS_GBALLOC_LL_JEMALLOC_28_001: [** If `option_name` is `NULL`, `gballoc_ll_set_option` shall fail and return a non-zero value. **]**

**SRS_GBALLOC_LL_JEMALLOC_28_002: [** If `option_value` is `NULL`, `gballoc_ll_set_option` shall fail and return a non-zero value. **]**

**SRS_GBALLOC_LL_JEMALLOC_28_003: [** If `option_name` has value as `dirty_decay` or `muzzy_decay`: **]**

- **SRS_GBALLOC_LL_JEMALLOC_28_004: [** `gballoc_ll_set_option` shall fetch the `decay_milliseconds` value by casting `option_value` to `int64_t`. **]**

- **SRS_GBALLOC_LL_JEMALLOC_28_005: [** `gballoc_ll_set_option` shall retrieve the old decay value and set the new decay value to `decay_milliseconds` for new arenas by calling `je_mallctl` with `arenas.dirty_decay_ms` if `option_name` is `dirty_decay` or `arenas.muzzy_decay_ms` if `option_name` is `muzzy_decay` as the command. **]**

- **SRS_GBALLOC_LL_JEMALLOC_28_007: [** `gballoc_ll_set_option` shall fetch the number of existing jemalloc arenas by calling `je_mallctl` with `opt.narenas` as the command. **]**

- **SRS_GBALLOC_LL_JEMALLOC_28_008: [** For each existing arena except last (since it is reserved for huge arena) **]**

    - **SRS_GBALLOC_LL_JEMALLOC_28_009: [** `gballoc_ll_set_option` shall set the decay time for the arena to `decay_milliseconds` milliseconds by calling `je_mallctl` with `arena.<i>.dirty_decay_ms` if `option_name` is `dirty_decay` or `arena.<i>.muzzy_decay_ms` if `option_name` is `muzzy_decay` as the command. **]**

    - **SRS_GBALLOC_LL_JEMALLOC_28_020: [** If `je_mallctl` returns `EFAULT`, `gballoc_ll_set_option` shall continue without failing as this error is expected when the arena doesn't exist. **]**

`decay_timer_period` sets the period, in milliseconds, of a thread that runs decay on all arenas; 0 stops the thread. jemalloc runs decay on an arena only while that arena allocates or frees memory, and the jemalloc background thread that runs decay on a timer is available only on pthread platforms. This thread does that job on Windows. Decay keeps using the `dirty_decay` and `muzzy_decay` times.

**SRS_GBALLOC_LL_JEMALLOC_22_005: [** If `option_name` has value as `decay_timer_period`: **]**

- **SRS_GBALLOC_LL_JEMALLOC_22_006: [** `gballoc_ll_set_option` shall fetch the `period_ms` value by casting `option_value` to `uint32_t`. **]**

- **SRS_GBALLOC_LL_JEMALLOC_22_007: [** If `period_ms` is `UINT32_MAX`, `gballoc_ll_set_option` shall fail and return a non-zero value. **]**

- **SRS_GBALLOC_LL_JEMALLOC_22_008: [** If the decay timer thread is running, `gballoc_ll_set_option` shall stop it. **]**

- **SRS_GBALLOC_LL_JEMALLOC_22_009: [** If `period_ms` is 0, `gballoc_ll_set_option` shall return 0. **]**

- **SRS_GBALLOC_LL_JEMALLOC_22_010: [** Otherwise, `gballoc_ll_set_option` shall start a decay timer thread by calling `ThreadAPI_Create` with `decay_timer_thread_func`. **]**

- **SRS_GBALLOC_LL_JEMALLOC_22_011: [** If `ThreadAPI_Create` fails, `gballoc_ll_set_option` shall fail and return a non-zero value. **]**

**SRS_GBALLOC_LL_JEMALLOC_28_017: [** Otherwise `gballoc_ll_set_option` shall fail and return a non-zero value. **]**

**SRS_GBALLOC_LL_JEMALLOC_28_019: [** If `decay_milliseconds` is less than -1, `gballoc_ll_set_option` shall fail and return a non-zero value. **]**

**SRS_GBALLOC_LL_JEMALLOC_28_018: [** If there are any errors, `gballoc_ll_set_option` shall fail and return a non-zero value. **]**

### decay_timer_thread_func

```c
static int decay_timer_thread_func(void* arg)
```

`decay_timer_thread_func` is the decay timer thread. Once per period it runs decay on all arenas.

**SRS_GBALLOC_LL_JEMALLOC_22_012: [** `decay_timer_thread_func` shall loop until the stop flag is set: **]**

- **SRS_GBALLOC_LL_JEMALLOC_22_013: [** `decay_timer_thread_func` shall wait for the period to elapse or for the stop flag to change by calling `wait_on_address`. **]**

- **SRS_GBALLOC_LL_JEMALLOC_22_014: [** If `wait_on_address` returns `WAIT_ON_ADDRESS_TIMEOUT`, `decay_timer_thread_func` shall run decay on all arenas by calling `je_mallctl` with `arena.<MALLCTL_ARENAS_ALL>.decay` as the command. **]**

- **SRS_GBALLOC_LL_JEMALLOC_22_015: [** If `je_mallctl` fails, `decay_timer_thread_func` shall log an error and continue. **]**

- **SRS_GBALLOC_LL_JEMALLOC_22_016: [** If `wait_on_address` returns `WAIT_ON_ADDRESS_ERROR`, `decay_timer_thread_func` shall log an error and return. **]**

**SRS_GBALLOC_LL_JEMALLOC_22_017: [** To stop the decay timer thread, the stop flag shall be set by calling `interlocked_exchange`, the thread shall be woken by calling `wake_by_address_single` and joined by calling `ThreadAPI_Join`. **]**

**SRS_GBALLOC_LL_JEMALLOC_22_018: [** The decay timer thread shall be stopped and started while holding an exclusive lock acquired by calling `AcquireSRWLockExclusive` and released by calling `ReleaseSRWLockExclusive`. **]**
