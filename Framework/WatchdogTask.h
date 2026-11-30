// *****************************************************************************
// @file WatchdogTask.h
// @author Nicolai Shlapunov
//
// @details DevCore: Watchdog task, header
//
// @section COPYRIGHT
//
//  Copyright (c) 2026, Devtronic & Nicolai Shlapunov
//  All rights reserved.
//
// @section LICENSE
//
//  SPDX-License-Identifier: BSD-3-Clause
//
//  Software License Agreement (BSD 3-Clause License)
//
//  Redistribution and use in source and binary forms, with or without
//  modification, are permitted provided that the following conditions are met:
//
//  1. Redistributions of source code must retain the above copyright notice,
//     this list of conditions and the following disclaimer.
//
//  2. Redistributions in binary form must reproduce the above copyright notice,
//     this list of conditions and the following disclaimer in the documentation
//     and/or other materials provided with the distribution.
//
//  3. Neither the name of Devtronic nor the names of its contributors may be
//     used to endorse or promote products derived from this software without
//     specific prior written permission.
//
//  THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
//  AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
//  IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
//  ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
//  LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
//  CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
//  SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
//  INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
//  CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
//  ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
//  POSSIBILITY OF SUCH DAMAGE.
//
// @section SUPPORT
//
//  Devtronic invests time and resources providing this open source code,
//  please support Devtronic and open-source hardware/software by
//  donations and/or purchasing products from Devtronic.
//
// *****************************************************************************

#ifndef WatchdogTask_h
#define WatchdogTask_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "DevCfg.h"

#include "Framework/AppTask.h"
#include "Interfaces/IWatchdog.h"

// *****************************************************************************
// ***   Compiled only if watchdog is enabled   ********************************
// *****************************************************************************
#if defined(WATCHDOG_STRICT) || defined(WATCHDOG_RELAXED)

// *****************************************************************************
// ***   Watchdog Task Class   *************************************************
// *****************************************************************************
// WATCHDOG_STRICT: a task with period WATCHDOG_TASK_PERIOD_MS. A task is
// monitored from its first Report() and has to report within the time it
// passes. AppTask reports from IntLoop() on every timer message with
// WATCHDOG_TIMER_PERIODS timer periods, StopTimer() stops monitoring of the
// task. Other tasks call Report() themselves if they should be monitored. The
// watchdog is refreshed only while every monitored task reports in time. It is
// started when the last task finished Setup(). For tasks that never block for
// long: a task that can block should be a state machine.
// WATCHDOG_RELAXED: no task, only a timer. Its first callback starts the
// watchdog, then every callback refreshes it, so only a crash(fault, interrupts
// disabled, scheduler or timer task stop) causes reset.
class WatchdogTask
#if defined(WATCHDOG_STRICT)
  : public AppTask
#endif
{
  public:
#if defined(WATCHDOG_STRICT)
    // Function called once with the task that stopped reporting, before the
    // watchdog stops being refreshed
    typedef void (*StuckCallback)(AppTask* task);
#endif

    // *************************************************************************
    // ***   Public: Get Instance   ********************************************
    // *************************************************************************
    // * This class is singleton. For use this class you must call GetInstance()
    // * to receive reference to Watchdog Task class
    static WatchdogTask& GetInstance(void);

#if defined(WATCHDOG_STRICT)
    // *************************************************************************
    // ***   Public: InitTask from AppTask to prevent warning   ****************
    // *************************************************************************
    using AppTask::InitTask;

    // *************************************************************************
    // ***   Public: Init Watchdog Task   **************************************
    // *************************************************************************
    // Doesn't start the watchdog: it is started when the last task finished
    // Setup()
    Result InitTask(IWatchdog& wdt, StuckCallback callback = nullptr);

    // *************************************************************************
    // ***   Public: Start   ***************************************************
    // *************************************************************************
    // Starts the watchdog. AppTask calls it when the last task finished Setup().
    // Next calls only refresh it: the driver's Start() is called once.
    void Start();

    // *************************************************************************
    // ***   Public: Report   **************************************************
    // *************************************************************************
    // Task is alive and has to report again within timeout_ms. A task reports
    // only for itself.
    void Report(AppTask& task, uint32_t timeout_ms);

    // *************************************************************************
    // ***   Public: Remove   **************************************************
    // *************************************************************************
    // Stop monitoring of the task until its next Report()
    void Remove(AppTask& task);
#else
    // *************************************************************************
    // ***   Public: Init Watchdog Task   **************************************
    // *************************************************************************
    // Creates and starts the timer, can be called before the scheduler starts.
    // The first timer callback starts the watchdog.
    Result InitTask(IWatchdog& wdt);
#endif

  protected:
#if defined(WATCHDOG_STRICT)
    // *************************************************************************
    // ***   Protected: TimerExpired function   ********************************
    // *************************************************************************
    virtual Result TimerExpired(uint32_t missed_cnt);
#endif

  private:
    // Watchdog driver
    IWatchdog* watchdog = nullptr;

#if defined(WATCHDOG_STRICT)
    // Monitored task
    struct Entry
    {
      // Task, nullptr if entry is free
      AppTask* volatile task;
      // Time of the last report
      volatile uint32_t time_ms;
      // Time allowed until the next report
      volatile uint32_t timeout_ms;
    };
    // Monitored tasks
    Entry entries[WATCHDOG_MAX_TASKS] = {};

    // Function to call when a task stopped reporting
    StuckCallback stuck_callback = nullptr;
    // Flag indicates that a task stopped reporting: watchdog isn't refreshed
    // anymore
    bool is_stuck = false;
    // Flag indicates that the watchdog is started
    bool is_started = false;

    // *************************************************************************
    // ** Private constructor: Only GetInstance() allow to access this class ***
    // *************************************************************************
    WatchdogTask() : AppTask(WATCHDOG_TASK_STACK_SIZE, WATCHDOG_TASK_PRIORITY,
                             "Watchdog", 0u, 0u, nullptr, WATCHDOG_TASK_PERIOD_MS) {};
#else
    // Timer: the first callback starts the watchdog, next ones refresh it
    RtosTimer timer;

    // *************************************************************************
    // ***   Private: Timer callbacks   ****************************************
    // *************************************************************************
    static void StartCallback(void* ptr);
    static void RefreshCallback(void* ptr);

    // *************************************************************************
    // ** Private constructor: Only GetInstance() allow to access this class ***
    // *************************************************************************
    WatchdogTask() : timer(WATCHDOG_TASK_PERIOD_MS, RtosTimer::REPEATING, StartCallback, (void*)this) {};
#endif
};

#endif

#endif
