# mocked_new_delete requirements

## Overview

`mocked_new_delete` replaces the global C++ `operator new(size_t)`, `operator new[](size_t)`, `operator delete(void*)`, `operator delete[](void*)`, `operator delete(void*, size_t)` and `operator delete[](void*, size_t)` so that unit tests can make C++ allocations fail through a umock-c mock. Tests must link with `c_pal_mocked_new_delete`.

`mocked_new_delete` starts disabled; `mocked_new_delete_enable` enables it and `mocked_new_delete_disable` disables it. While `mocked_new_delete` is enabled, the replaced `operator new` functions call `mocked_new_delete_malloc` and the replaced `operator delete` functions call `mocked_new_delete_free`, while holding an exclusive lock, because umock-c is not thread-safe; otherwise they call `malloc` and `free`. `malloc` and `free` are c-pal's `gballoc_hl_malloc` and `gballoc_hl_free` (through `c_pal/gballoc_hl_redirect.h`). The lock is not recursive, so the hooks of `mocked_new_delete_malloc` and `mocked_new_delete_free`, and code holding the lock taken by `mocked_new_delete_lock`, must not call the replaced operators.

## Exposed API

```c
MOCKABLE_FUNCTION(, void*, mocked_new_delete_malloc, size_t, size);

MOCKABLE_FUNCTION(, void, mocked_new_delete_free, void*, ptr);

int mocked_new_delete_enable(void);

void mocked_new_delete_disable(void);

void mocked_new_delete_lock(void);

void mocked_new_delete_unlock(void);
```

### mocked_new_delete_enable

```c
int mocked_new_delete_enable(void);
```

`mocked_new_delete_enable` routes subsequent calls of the replaced operators to `mocked_new_delete_malloc` and `mocked_new_delete_free`. Call it after `umock_c_init`, while no other thread allocates or frees.

**SRS_MOCKED_NEW_DELETE_16_001: [** If `mocked_new_delete` is already enabled, `mocked_new_delete_enable` shall return `0`. **]**

**SRS_MOCKED_NEW_DELETE_16_002: [** Otherwise: **]**

  - **SRS_MOCKED_NEW_DELETE_16_003: [** `mocked_new_delete_enable` shall create the lock by calling `srw_lock_create` with `false` and an empty lock name. **]**

  - **SRS_MOCKED_NEW_DELETE_16_004: [** `mocked_new_delete_enable` shall mark `mocked_new_delete` as enabled. **]**

  - **SRS_MOCKED_NEW_DELETE_16_005: [** `mocked_new_delete_enable` shall return `0` on success. **]**

**SRS_MOCKED_NEW_DELETE_16_006: [** If there are any failures, `mocked_new_delete_enable` shall fail and return a non-zero value. **]**

### mocked_new_delete_disable

```c
void mocked_new_delete_disable(void);
```

`mocked_new_delete_disable` routes subsequent calls of the replaced operators back to `malloc` and `free`. Call it before `umock_c_deinit`, while no other thread allocates or frees.

**SRS_MOCKED_NEW_DELETE_16_007: [** If `mocked_new_delete` is disabled, `mocked_new_delete_disable` shall return. **]**

**SRS_MOCKED_NEW_DELETE_16_008: [** Otherwise: **]**

  - **SRS_MOCKED_NEW_DELETE_16_009: [** `mocked_new_delete_disable` shall mark `mocked_new_delete` as disabled. **]**

  - **SRS_MOCKED_NEW_DELETE_16_010: [** `mocked_new_delete_disable` shall destroy the lock by calling `srw_lock_destroy`. **]**

### mocked_new_delete_lock

```c
void mocked_new_delete_lock(void);
```

`mocked_new_delete_lock` blocks mocked allocations and frees on other threads.

**SRS_MOCKED_NEW_DELETE_16_011: [** If `mocked_new_delete` is disabled, `mocked_new_delete_lock` shall return. **]**

**SRS_MOCKED_NEW_DELETE_16_012: [** Otherwise, `mocked_new_delete_lock` shall acquire the lock by calling `srw_lock_acquire_exclusive`. **]**

### mocked_new_delete_unlock

```c
void mocked_new_delete_unlock(void);
```

`mocked_new_delete_unlock` releases the lock acquired by `mocked_new_delete_lock`.

**SRS_MOCKED_NEW_DELETE_16_013: [** If `mocked_new_delete` is disabled, `mocked_new_delete_unlock` shall return. **]**

**SRS_MOCKED_NEW_DELETE_16_014: [** Otherwise, `mocked_new_delete_unlock` shall release the lock by calling `srw_lock_release_exclusive`. **]**

### operator new

```cpp
void* operator new(size_t size);
```

`operator new` allocates memory for C++ `new` expressions.

**SRS_MOCKED_NEW_DELETE_16_015: [** If `mocked_new_delete` is disabled, `operator new` shall allocate memory by calling `malloc` with `size`. **]**

**SRS_MOCKED_NEW_DELETE_16_016: [** Otherwise: **]**

  - **SRS_MOCKED_NEW_DELETE_16_017: [** `operator new` shall acquire the lock by calling `srw_lock_acquire_exclusive`. **]**

  - **SRS_MOCKED_NEW_DELETE_16_018: [** `operator new` shall allocate memory by calling `mocked_new_delete_malloc` with `size`. **]**

  - **SRS_MOCKED_NEW_DELETE_16_019: [** `operator new` shall release the lock by calling `srw_lock_release_exclusive`. **]**

**SRS_MOCKED_NEW_DELETE_16_020: [** `operator new` shall return the allocated memory on success. **]**

**SRS_MOCKED_NEW_DELETE_16_021: [** If there are any failures, `operator new` shall throw `std::bad_alloc`. **]**

### operator new[]

```cpp
void* operator new[](size_t size);
```

`operator new[]` allocates memory for C++ array `new` expressions.

**SRS_MOCKED_NEW_DELETE_16_034: [** If `mocked_new_delete` is disabled, `operator new[]` shall allocate memory by calling `malloc` with `size`. **]**

**SRS_MOCKED_NEW_DELETE_16_035: [** Otherwise: **]**

  - **SRS_MOCKED_NEW_DELETE_16_036: [** `operator new[]` shall acquire the lock by calling `srw_lock_acquire_exclusive`. **]**

  - **SRS_MOCKED_NEW_DELETE_16_037: [** `operator new[]` shall allocate memory by calling `mocked_new_delete_malloc` with `size`. **]**

  - **SRS_MOCKED_NEW_DELETE_16_038: [** `operator new[]` shall release the lock by calling `srw_lock_release_exclusive`. **]**

**SRS_MOCKED_NEW_DELETE_16_039: [** `operator new[]` shall return the allocated memory on success. **]**

**SRS_MOCKED_NEW_DELETE_16_040: [** If there are any failures, `operator new[]` shall throw `std::bad_alloc`. **]**

### operator delete

```cpp
void operator delete(void* ptr) noexcept;
```

`operator delete` frees memory allocated by `operator new`.

**SRS_MOCKED_NEW_DELETE_16_023: [** If `ptr` is `NULL`, `operator delete` shall return. **]**

**SRS_MOCKED_NEW_DELETE_16_041: [** If `mocked_new_delete` is disabled, `operator delete` shall free `ptr` by calling `free`. **]**

**SRS_MOCKED_NEW_DELETE_16_042: [** Otherwise: **]**

  - **SRS_MOCKED_NEW_DELETE_16_043: [** `operator delete` shall acquire the lock by calling `srw_lock_acquire_exclusive`. **]**

  - **SRS_MOCKED_NEW_DELETE_16_044: [** `operator delete` shall free `ptr` by calling `mocked_new_delete_free`. **]**

  - **SRS_MOCKED_NEW_DELETE_16_045: [** `operator delete` shall release the lock by calling `srw_lock_release_exclusive`. **]**

### operator delete[]

```cpp
void operator delete[](void* ptr) noexcept;
```

`operator delete[]` frees memory allocated by `operator new[]`.

**SRS_MOCKED_NEW_DELETE_16_046: [** If `ptr` is `NULL`, `operator delete[]` shall return. **]**

**SRS_MOCKED_NEW_DELETE_16_047: [** If `mocked_new_delete` is disabled, `operator delete[]` shall free `ptr` by calling `free`. **]**

**SRS_MOCKED_NEW_DELETE_16_048: [** Otherwise: **]**

  - **SRS_MOCKED_NEW_DELETE_16_049: [** `operator delete[]` shall acquire the lock by calling `srw_lock_acquire_exclusive`. **]**

  - **SRS_MOCKED_NEW_DELETE_16_050: [** `operator delete[]` shall free `ptr` by calling `mocked_new_delete_free`. **]**

  - **SRS_MOCKED_NEW_DELETE_16_051: [** `operator delete[]` shall release the lock by calling `srw_lock_release_exclusive`. **]**

### sized operator delete

```cpp
void operator delete(void* ptr, size_t size) noexcept;
```

Sized `operator delete` frees memory allocated by `operator new` when the compiler also passes the allocation size.

**SRS_MOCKED_NEW_DELETE_16_052: [** If `ptr` is `NULL`, sized `operator delete` shall return. **]**

**SRS_MOCKED_NEW_DELETE_16_053: [** If `mocked_new_delete` is disabled, sized `operator delete` shall free `ptr` by calling `free`. **]**

**SRS_MOCKED_NEW_DELETE_16_054: [** Otherwise: **]**

  - **SRS_MOCKED_NEW_DELETE_16_055: [** Sized `operator delete` shall acquire the lock by calling `srw_lock_acquire_exclusive`. **]**

  - **SRS_MOCKED_NEW_DELETE_16_056: [** Sized `operator delete` shall free `ptr` by calling `mocked_new_delete_free`. **]**

  - **SRS_MOCKED_NEW_DELETE_16_057: [** Sized `operator delete` shall release the lock by calling `srw_lock_release_exclusive`. **]**

### sized operator delete[]

```cpp
void operator delete[](void* ptr, size_t size) noexcept;
```

Sized `operator delete[]` frees memory allocated by `operator new[]` when the compiler also passes the allocation size.

**SRS_MOCKED_NEW_DELETE_16_058: [** If `ptr` is `NULL`, sized `operator delete[]` shall return. **]**

**SRS_MOCKED_NEW_DELETE_16_059: [** If `mocked_new_delete` is disabled, sized `operator delete[]` shall free `ptr` by calling `free`. **]**

**SRS_MOCKED_NEW_DELETE_16_060: [** Otherwise: **]**

  - **SRS_MOCKED_NEW_DELETE_16_061: [** Sized `operator delete[]` shall acquire the lock by calling `srw_lock_acquire_exclusive`. **]**

  - **SRS_MOCKED_NEW_DELETE_16_062: [** Sized `operator delete[]` shall free `ptr` by calling `mocked_new_delete_free`. **]**

  - **SRS_MOCKED_NEW_DELETE_16_063: [** Sized `operator delete[]` shall release the lock by calling `srw_lock_release_exclusive`. **]**
