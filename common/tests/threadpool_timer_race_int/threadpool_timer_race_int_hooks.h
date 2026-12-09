// Copyright (c) Microsoft. All rights reserved.
// Licensed under the MIT license. See LICENSE file in the project root for full license information.

#ifndef THREADPOOL_TIMER_RACE_INT_HOOKS_H
#define THREADPOOL_TIMER_RACE_INT_HOOKS_H

/* The threadpool of the platform is built with the timer functions it calls wrapped, and the wrappers call these
around the real functions. timer is the platform timer (PTP_TIMER, EXECUTION_ENGINE_LINUX_TIMER_HANDLE). */

void threadpool_timer_race_int_before_arming_timer(void* timer);
void threadpool_timer_race_int_after_arming_timer(void* timer);
void threadpool_timer_race_int_before_waiting_for_timer_callbacks(void* timer);
void threadpool_timer_race_int_before_closing_timer(void* timer);

#endif // THREADPOOL_TIMER_RACE_INT_HOOKS_H
