# sync

## Overview

`sync` provides platform-independent synchronization primitives:

- `wait_on_address`: causes the thread to wait until anothr thread calls `wake_by_address_[single/all]` on the same address.
- `wake_on_address_[single/all]`: causes the thread(s) that are waiting inside a `wait_on_address` call to continue execution.

## Exposed API

```c
MOCKABLE_FUNCTION(, bool, wait_on_address, volatile_atomic int32_t*, address, int32_t*, compare_address, uint32_t, timeout_ms);
MOCKABLE_FUNCTION(, WAIT_ON_ADDRESS_RESULT, wait_on_address_no_log, volatile_atomic int32_t*, address, int32_t, compare_value, uint32_t, timeout_ms);
MOCKABLE_FUNCTION(, void, wake_by_address_all, volatile_atomic int32_t*, address);
MOCKABLE_FUNCTION(, void, wake_by_address_single, volatile_atomic int32_t*, address);
```

## wait_on_address

```c
MOCKABLE_FUNCTION(, bool, wait_on_address, volatile_atomic int32_t*, address, int32_t*, compare_address, uint32_t, timeout_ms)
```
`wait_on_address` causes the executing thread to sleep if the value `*address` and `*compare_address` have the same value. The thread sleeps until the timeout elapses or another thread calls `wake_by_address_[single/all]` on the same address that the current thread is waiting on.

**SRS_SYNC_43_001: [** `wait_on_address` shall atomically compare `*address` and `*compare_address`.**]**

**SRS_SYNC_43_002: [** `wait_on_address` shall immediately return `true` if `*address` is not equal to `*compare_address`.**]**

**SRS_SYNC_43_007: [** If `*address` is equal to `*compare_address`, `wait_on_address` shall cause the thread to sleep. **]**

**SRS_SYNC_43_009: [** If `timeout_ms` milliseconds elapse, `wait_on_address` shall return `false`. **]**

**SRS_SYNC_43_008: [**`wait_on_address` shall wait indefinitely until it is woken up by a call to `wake_by_address_[single/all]` if `timeout_ms` is equal to `UINT32_MAX`**]**

**SRS_SYNC_43_003: [** `wait_on_address` shall wait until another thread in the same process signals at `address` using `wake_by_address_[single/all]` and return `true`. **]**

## wait_on_address_no_log

`wait_on_address_no_log` waits on a 32-bit value without logging or allocating. The caller must recheck `*address` after `WAIT_ON_ADDRESS_OK`; a wakeup does not mean that the value changed.

**SRS_SYNC_88_001: [** `wait_on_address_no_log` shall wait while `*address` equals `compare_value`, with `UINT32_MAX` indicating an indefinite wait. **]**

**SRS_SYNC_88_002: [** `wait_on_address_no_log` shall return `WAIT_ON_ADDRESS_OK` on a wakeup, value mismatch, or interrupted wait, `WAIT_ON_ADDRESS_TIMEOUT` on timeout, and `WAIT_ON_ADDRESS_ERROR` on any other wait error, without logging or allocating. **]**

## wake_by_address_all

```c
MOCKABLE_FUNCTION(, void, wake_by_address_all, volatile_atomic int32_t*, address)
```
`wake_by_address_all` wakes up all the threads waiting in a `wait_on_address` call on the given `address`.

**SRS_SYNC_43_004: [** `wake_by_address_all` shall cause all the thread(s) waiting on a call to `wait_on_address` with argument `address` to continue execution. **]**

## wake_by_address_single

```c
MOCKABLE_FUNCTION(, void, wake_by_address_single, volatile_atomic int32_t*, address)
```
`wake_by_address_single` wakes up a single thread waiting in a `wait_on_address` call on the given `address`.

**SRS_SYNC_43_005: [** `wake_by_address_single` shall cause one thread waiting on a call to `wait_on_address` with argument `address` to continue execution. **]**