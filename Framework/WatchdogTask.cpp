// *****************************************************************************
// @file WatchdogTask.cpp
// @author Nicolai Shlapunov
//
// @details DevCore: Watchdog task, implementation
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

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "WatchdogTask.h"

// *****************************************************************************
// ***   Compiled only if watchdog is enabled   ********************************
// *****************************************************************************
#if defined(WATCHDOG_STRICT) || defined(WATCHDOG_RELAXED)

// *****************************************************************************
// ***   Get Instance   ********************************************************
// *****************************************************************************
WatchdogTask& WatchdogTask::GetInstance(void)
{
  static WatchdogTask watchdog_task;
  return watchdog_task;
}

#if defined(WATCHDOG_STRICT)

// *****************************************************************************
// ***   Init Watchdog Task   **************************************************
// *****************************************************************************
Result WatchdogTask::InitTask(IWatchdog& wdt, StuckCallback callback)
{
  // Save driver and callback
  watchdog = &wdt;
  stuck_callback = callback;
  // Init driver
  Result result = watchdog->Init();
  // Create task
  result |= AppTask::InitTask();
  // Return result
  return result;
}

// *****************************************************************************
// ***   Start   ***************************************************************
// *****************************************************************************
void WatchdogTask::Start()
{
  // Check and set flag together: two tasks can call it at the same time
  Rtos::EnterCriticalSection();
  bool is_first = (is_started == false);
  is_started = true;
  Rtos::ExitCriticalSection();

  // Start outside the critical section: driver can wait for the hardware
  if(watchdog != nullptr)
  {
    if(is_first)
    {
      watchdog->Start();
    }
    else
    {
      // Already started - just restart its countdown, as start would do
      watchdog->Refresh();
    }
  }
}

// *****************************************************************************
// ***   Report   **************************************************************
// *****************************************************************************
void WatchdogTask::Report(AppTask& task, uint32_t timeout_ms)
{
  // Flag indicates that the task is found
  bool is_found = false;
  // Update time if task is already monitored. Only the task itself reports,
  // so its entry can't be changed by another task.
  for(uint32_t i = 0u; i < NumberOf(entries); i++)
  {
    if(entries[i].task == &task)
    {
      entries[i].timeout_ms = timeout_ms;
      entries[i].time_ms = RtosTick::GetTimeMs();
      is_found = true;
      break;
    }
  }
  // First report - add task
  if(is_found == false)
  {
    // Other tasks can add themselves at the same time
    Rtos::EnterCriticalSection();
    for(uint32_t i = 0u; i < NumberOf(entries); i++)
    {
      if(entries[i].task == nullptr)
      {
        // Time and timeout first: checking task never sees the new task with
        // old values
        entries[i].timeout_ms = timeout_ms;
        entries[i].time_ms = RtosTick::GetTimeMs();
        entries[i].task = &task;
        is_found = true;
        break;
      }
    }
    Rtos::ExitCriticalSection();
    // No free entry - increase WATCHDOG_MAX_TASKS
    if(is_found == false) Break();
  }
}

// *****************************************************************************
// ***   Remove   **************************************************************
// *****************************************************************************
void WatchdogTask::Remove(AppTask& task)
{
  for(uint32_t i = 0u; i < NumberOf(entries); i++)
  {
    if(entries[i].task == &task)
    {
      entries[i].task = nullptr;
    }
  }
}

// *****************************************************************************
// ***   Timer Expired function   **********************************************
// *****************************************************************************
Result WatchdogTask::TimerExpired(uint32_t missed_cnt)
{
  // Check tasks only until one is stuck
  if(is_stuck == false)
  {
    for(uint32_t i = 0u; i < NumberOf(entries); i++)
    {
      AppTask* task = entries[i].task;
      if(task != nullptr)
      {
        // Time of report first: report after it would be later than current
        // time and the difference would overflow
        uint32_t time_ms = entries[i].time_ms;
        uint32_t timeout_ms = entries[i].timeout_ms;
        if(RtosTick::GetTimeMs() - time_ms > timeout_ms)
        {
          is_stuck = true;
          if(stuck_callback != nullptr) stuck_callback(task);
          break;
        }
      }
    }
    // Refresh watchdog if every task reported in time
    if((is_stuck == false) && (watchdog != nullptr))
    {
      watchdog->Refresh();
    }
  }
  // Always good
  return Result::RESULT_OK;
}

#else

// *****************************************************************************
// ***   Init Watchdog Task   **************************************************
// *****************************************************************************
Result WatchdogTask::InitTask(IWatchdog& wdt)
{
  // Save driver
  watchdog = &wdt;
  // Init driver
  Result result = watchdog->Init();
  // Create and start timer: it runs when the scheduler starts
  result |= timer.Create();
  result |= timer.Start();
  // Return result
  return result;
}

// *****************************************************************************
// ***   Start callback   ******************************************************
// *****************************************************************************
void WatchdogTask::StartCallback(void* ptr)
{
  WatchdogTask& wdt_task = *((WatchdogTask*)ptr);
  // Start watchdog
  wdt_task.watchdog->Start();
  // Next callbacks only refresh it
  wdt_task.timer.SetCallback(RefreshCallback);
}

// *****************************************************************************
// ***   Refresh callback   ****************************************************
// *****************************************************************************
void WatchdogTask::RefreshCallback(void* ptr)
{
  WatchdogTask& wdt_task = *((WatchdogTask*)ptr);
  // Refresh watchdog
  wdt_task.watchdog->Refresh();
}

#endif

#endif
