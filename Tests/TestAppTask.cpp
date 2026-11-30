// *****************************************************************************
// @file TestAppTask.cpp
// @author Nicolai Shlapunov
//
// @details DevCore: AppTask timer test (PC test)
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

// Compiled only by the PC tests (Tests/CMakeLists.txt), never in firmware
#if defined(DEVCORE_TESTS)

// *****************************************************************************
// The task's TimerExpired() blocks for 300 ms, 30 timer periods, like a long
// SD card operation. While it is blocked, another task sends messages to it.
// With APPTASK_TIMER_STRICT the next tick during the block calls Break().
// Expected otherwise:
//  - every message is accepted and processed: timer ticks don't fill the
//    control queue,
//  - TimerExpired() gets the number of skipped ticks: the message waiting in
//    the queue was sent at the first skipped tick, so the count comes with
//    the call after it,
//  - there is no burst of TimerExpired() calls after the block.
// *****************************************************************************

#include "Framework/AppTask.h"

#include <atomic>
#include <csignal>
#include <cstdio>
#include <cstdlib>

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
// ***   Worker   **************************************************************
// *****************************************************************************
// An application task with a timer and a task queue
class Worker : public AppTask
{
  public:
    static Worker& GetInstance() {static Worker w; return w;}
    // Send message from another task
    Result Send(uint32_t value) {uint32_t msg = value; return SendTaskMessage(&msg);}
    static const uint32_t PERIOD_MS = 10u;
    static const uint32_t BLOCK_MS = 300u;
    std::atomic<bool> block_request{false};
    std::atomic<bool> blocked{false};
    std::atomic<uint32_t> ticks{0u};
    std::atomic<uint32_t> messages{0u};
    std::atomic<uint32_t> unblock_ms{0u};
    std::atomic<uint32_t> missed_after_block{0u};
    std::atomic<uint32_t> ticks_after_block{0u};
  protected:
    virtual Result TimerExpired(uint32_t missed_cnt)
    {
      ticks++;
      // Calls in the first 30 ms after the block and ticks they report as skipped
      if((unblock_ms != 0u) && (RtosTick::GetTimeMs() - unblock_ms < 30u))
      {
        ticks_after_block++;
        missed_after_block += missed_cnt;
      }
      // Long operation
      if(block_request)
      {
        block_request = false;
        blocked = true;
        RtosTick::DelayMs(BLOCK_MS);
        blocked = false;
        unblock_ms = RtosTick::GetTimeMs();
      }
      return Result::RESULT_OK;
    }
    virtual Result ProcessMessage()
    {
      messages++;
      return Result::RESULT_OK;
    }
  private:
    uint32_t rcv_msg = 0u;
    Worker() : AppTask(RTOS_MINIMAL_STACK_SIZE, RTOS_IDLE_TASK_PRIORITY + 1u, "Worker",
                       4u, sizeof(uint32_t), &rcv_msg, PERIOD_MS) {}
};

#if defined(APPTASK_TIMER_STRICT)
// *****************************************************************************
// ***   Abort handler: Break() prints where it was called and aborts   ********
// *****************************************************************************
static std::atomic<bool> break_expected{false};
static void AbortHandler(int sig)
{
  (void)sig;
  // Break() is expected only after the task is blocked
  printf("%s strict timer: skipped tick calls Break()\n", break_expected ? "ok  " : "FAIL");
  fflush(stdout);
  _Exit(break_expected ? 0 : 1);
}
#endif

// *****************************************************************************
// ***   main   ****************************************************************
// *****************************************************************************
int main()
{
#if defined(APPTASK_TIMER_STRICT)
  // Break() before the block is an error: ticks have to be processed in time
  signal(SIGABRT, AbortHandler);
#endif
  Worker& worker = Worker::GetInstance();
  worker.InitTask();
  Rtos::StartScheduler();

  // Wait for the timer to run
  uint32_t t0 = RtosTick::GetTimeMs();
  while((worker.ticks < 3u) && (RtosTick::GetTimeMs() - t0 < 2000u)) RtosTick::DelayMs(2u);

#if defined(APPTASK_TIMER_STRICT)
  // Strict timer: the next tick during the block has to call Break(). It
  // prints "Break() at ...AppTask.cpp" and aborts, the handler exits with 0.
  printf("Strict timer: blocking the task, Break() expected\n");
  fflush(stdout);
  break_expected = true;
#endif
  // Block the task and wait until the control queue would be full without
  // the pending flag: 4 + 2 slots, 6 periods
  worker.block_request = true;
  t0 = RtosTick::GetTimeMs();
  while((worker.blocked == false) && (RtosTick::GetTimeMs() - t0 < 2000u)) RtosTick::DelayMs(1u);
  RtosTick::DelayMs(100u);

#if defined(APPTASK_TIMER_STRICT)
  // Break() didn't stop the test
  Expect(false, "strict timer: skipped tick calls Break()", "no Break()");
  _Exit(1);
#endif
  // Send messages while the task is blocked
  uint32_t sent = 0u;
  for(uint32_t i = 0u; i < 4u; i++)
  {
    if(worker.Send(i).IsGood()) sent++;
  }
  char buf[64];
  snprintf(buf, sizeof(buf), "%u of 4 accepted", (unsigned)sent);
  Expect(sent == 4u, "messages sent to a blocked task are accepted", buf);

  // Wait for the block to end and messages to be processed
  t0 = RtosTick::GetTimeMs();
  while(((worker.unblock_ms == 0u) || (worker.messages < sent)) && (RtosTick::GetTimeMs() - t0 < 2000u)) RtosTick::DelayMs(2u);
  RtosTick::DelayMs(50u);

  snprintf(buf, sizeof(buf), "%u of %u processed", (unsigned)worker.messages.load(), (unsigned)sent);
  Expect(worker.messages == sent, "messages are processed after the block", buf);

  // 30 periods passed: one tick was sent as the waiting message, the rest
  // are skipped
  uint32_t missed = worker.missed_after_block;
  snprintf(buf, sizeof(buf), "missed_cnt %u", (unsigned)missed);
  Expect((missed >= 20u) && (missed <= 30u), "TimerExpired() after the block gets the skipped ticks", buf);

  // 30 ms after the block: the call with the pending message and up to 3
  // regular ticks, not a burst
  uint32_t after = worker.ticks_after_block;
  snprintf(buf, sizeof(buf), "%u calls", (unsigned)after);
  Expect(after <= 5u, "no burst of TimerExpired() calls after the block", buf);

  printf("\n%d of %d checks passed\n%s\n", checks - failures, checks, failures ? "FAILED" : "ALL OK");
  fflush(stdout);
  // Tasks run forever: leave without destructors
  _Exit(failures ? 1 : 0);
}

#endif
