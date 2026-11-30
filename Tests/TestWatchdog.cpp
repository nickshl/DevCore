// *****************************************************************************
// @file TestWatchdog.cpp
// @author Nicolai Shlapunov
//
// @details DevCore: WatchdogTask test (PC test)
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
// Built twice: with WATCHDOG_ENABLED and with WATCHDOG_RELAXED. A fake driver
// counts watchdog starts and refreshes. Tasks:
//  - Fast: timer task, always reports in time,
//  - Slow: timer task, its TimerExpired() blocks on request,
//  - Stopper: timer task that stops its timer on request,
//  - Idle: task with a queue and no timer, waits for messages forever.
// The watchdog is started once, when the tasks finished Setup().
// WATCHDOG_ENABLED: refreshes continue while the tasks report, a stopped timer
// and a task without timer don't stop them, a blocked task stops them and its
// name is passed to the callback.
// WATCHDOG_RELAXED: refreshes come from timer callbacks and continue even
// while a task is blocked.
// *****************************************************************************
// Compiled only by the PC tests (Tests/CMakeLists.txt), never in firmware
#if defined(DEVCORE_TESTS)

// *****************************************************************************
// Built with WATCHDOG_STRICT and with WATCHDOG_RELAXED. A fake driver counts
// watchdog starts and refreshes. The driver is started once, after the
// scheduler, and never refreshed before it is started.
// WATCHDOG_STRICT, tasks:
//  - Fast: timer task, always reports in time,
//  - Slow: timer task, its TimerExpired() blocks on request,
//  - Stopper: timer task that stops its timer on request,
//  - Idle: task with a queue and no timer, waits for messages forever,
//  - Looper: loop task that reports itself and stops on request.
// Refreshes continue while the tasks report, a stopped timer and a task
// without timer don't stop them. Run with argument "slow" or "loop": the
// blocked or silent task stops them and is passed to the callback.
// WATCHDOG_RELAXED: refreshes come from the watchdog timer and continue while
// a task is blocked.
// *****************************************************************************

#include "Framework/WatchdogTask.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static int checks = 0;
static int failures = 0;

// *****************************************************************************
// ***   Check result   ********************************************************
// *****************************************************************************
static void Expect(bool ok, const char* what, const char* details)
{
  checks++;
  if(!ok) failures++;
  printf("%s %-60s %s\n", ok ? "ok  " : "FAIL", what, details);
  fflush(stdout);
}

// *****************************************************************************
// ***   Fake watchdog driver   ************************************************
// *****************************************************************************
class FakeWatchdog : public IWatchdog
{
  public:
    std::atomic<uint32_t> starts{0u};
    std::atomic<uint32_t> refreshes{0u};
    std::atomic<uint32_t> refreshes_before_start{0u};
    virtual Result Init() {return Result::RESULT_OK;}
    virtual Result Start() {starts++; return Result::RESULT_OK;}
    virtual Result Refresh()
    {
      if(starts == 0u) refreshes_before_start++;
      refreshes++;
      return Result::RESULT_OK;
    }
};
static FakeWatchdog fake_wdt;

// *****************************************************************************
// ***   Worker   **************************************************************
// *****************************************************************************
class Worker : public AppTask
{
  public:
    Worker(const char* name, uint32_t period_ms) :
      AppTask(RTOS_MINIMAL_STACK_SIZE, RTOS_IDLE_TASK_PRIORITY + 2u, name,
              2u, sizeof(uint32_t), &rcv_msg, period_ms) {}
    std::atomic<uint32_t> block_ms{0u};
    std::atomic<bool> stop_request{false};
  protected:
    virtual Result TimerExpired(uint32_t missed_cnt)
    {
      (void)missed_cnt;
      if(stop_request)
      {
        stop_request = false;
        StopTimer();
      }
      uint32_t ms = block_ms.exchange(0u);
      if(ms != 0u) RtosTick::DelayMs(ms);
      return Result::RESULT_OK;
    }
  private:
    uint32_t rcv_msg = 0u;
};

// 50 ms: a task exits with Break() if no control message arrives in two timer
// periods, and on a loaded PC the timer thread can be late
static Worker fast("Fast", 50u);
static Worker slow("Slow", 50u);

#if defined(WATCHDOG_STRICT)
static Worker stopper("Stopper", 50u);
static Worker idle("Idle", 0u);

// *****************************************************************************
// ***   Looper: loop task that reports itself   *******************************
// *****************************************************************************
class Looper : public AppTask
{
  public:
    Looper() : AppTask(RTOS_MINIMAL_STACK_SIZE, RTOS_IDLE_TASK_PRIORITY + 2u, "Looper") {}
    static const uint32_t TIMEOUT_MS = 300u;
    std::atomic<bool> silent{false};
  protected:
    virtual Result Loop()
    {
      if(silent == false) watchdog.Report(*this, TIMEOUT_MS);
      RtosTick::DelayMs(20u);
      return Result::RESULT_OK;
    }
};
static Looper looper;

// *****************************************************************************
// ***   Stuck callback   ******************************************************
// *****************************************************************************
static std::atomic<int> stuck_calls{0};
static std::atomic<AppTask*> stuck_task{nullptr};
static void Stuck(AppTask* task)
{
  stuck_task = task;
  stuck_calls++;
}
#endif

// *****************************************************************************
// ***   Refreshes during time   ***********************************************
// *****************************************************************************
static uint32_t RefreshesDuring(uint32_t ms)
{
  uint32_t before = fake_wdt.refreshes;
  RtosTick::DelayMs(ms);
  return fake_wdt.refreshes - before;
}

// *****************************************************************************
// ***   main   ****************************************************************
// *****************************************************************************
int main(int argc, char* argv[])
{
  const char* scenario = (argc > 1) ? argv[1] : "";
  char buf[96];

#if defined(WATCHDOG_STRICT)
  WatchdogTask::GetInstance().InitTask(fake_wdt, Stuck);
  stopper.InitTask();
  idle.InitTask();
  looper.InitTask();
#else
  (void)scenario;
  WatchdogTask::GetInstance().InitTask(fake_wdt);
#endif
  fast.InitTask();
  slow.InitTask();
  uint32_t starts_before = fake_wdt.starts;
  Rtos::StartScheduler();
  // First check or refresh comes after WATCHDOG_TASK_PERIOD_MS
  RtosTick::DelayMs(2u * WATCHDOG_TASK_PERIOD_MS + 50u);

  // StdRtosWrapper runs tasks as real threads in parallel: on a loaded PC a
  // task can finish Setup() before another one counted itself, then
  // WatchdogTask::Start() is called twice. The driver is still started once.
  snprintf(buf, sizeof(buf), "%u starts before scheduler, %u after, %u refreshes before start", (unsigned)starts_before, (unsigned)fake_wdt.starts.load(), (unsigned)fake_wdt.refreshes_before_start.load());
  Expect((starts_before == 0u) && (fake_wdt.starts == 1u) && (fake_wdt.refreshes_before_start == 0u), "watchdog is started once, after the scheduler", buf);

  uint32_t n = RefreshesDuring(1000u);
#if defined(WATCHDOG_STRICT)
  snprintf(buf, sizeof(buf), "%u refreshes in 1 s, %d stuck calls", (unsigned)n, stuck_calls.load());
  Expect((n >= 5u) && (stuck_calls == 0), "tasks report: watchdog is refreshed", buf);

  // Stopped timer and task without timer aren't monitored
  stopper.stop_request = true;
  RtosTick::DelayMs(100u);
  n = RefreshesDuring(1000u);
  snprintf(buf, sizeof(buf), "%u refreshes in 1 s, %d stuck calls", (unsigned)n, stuck_calls.load());
  Expect((n >= 5u) && (stuck_calls == 0), "stopped timer and task without timer aren't monitored", buf);

  // A task stops reporting
  AppTask* expected = nullptr;
  if(strcmp(scenario, "slow") == 0)
  {
    // Blocked longer than WATCHDOG_TIMER_PERIODS timer periods
    slow.block_ms = 2000u;
    expected = &slow;
  }
  else if(strcmp(scenario, "loop") == 0)
  {
    // Loop task stops reporting
    looper.silent = true;
    expected = &looper;
  }
  if(expected != nullptr)
  {
    RtosTick::DelayMs(1000u);
    n = RefreshesDuring(500u);
    snprintf(buf, sizeof(buf), "%u refreshes after, %d stuck calls, task \"%s\"", (unsigned)n, stuck_calls.load(),
             (stuck_task.load() != nullptr) ? stuck_task.load()->GetName() : "");
    Expect((n == 0u) && (stuck_calls == 1) && (stuck_task == expected), "silent task stops refresh, callback gets it", buf);
  }
#else
  snprintf(buf, sizeof(buf), "%u refreshes in 1 s", (unsigned)n);
  Expect((n >= 5u) && (n <= 1000u / WATCHDOG_TASK_PERIOD_MS + 1u), "watchdog is refreshed once per period", buf);

  // Blocked task
  slow.block_ms = 2000u;
  RtosTick::DelayMs(500u);
  n = RefreshesDuring(1000u);
  snprintf(buf, sizeof(buf), "%u refreshes in 1 s", (unsigned)n);
  Expect(n >= 5u, "blocked task doesn't stop refresh", buf);
#endif

  snprintf(buf, sizeof(buf), "%u starts", (unsigned)fake_wdt.starts.load());
  Expect(fake_wdt.starts == 1u, "watchdog isn't started again later", buf);

  printf("\n%d of %d checks passed\n%s\n", checks - failures, checks, failures ? "FAILED" : "ALL OK");
  fflush(stdout);
  // Tasks run forever: leave without destructors
  _Exit(failures ? 1 : 0);
}

#endif
