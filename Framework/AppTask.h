// *****************************************************************************
// @file AppTask.h
// @author Nicolai Shlapunov
//
// @details DevCore: Application Task Base Class, header
//
// @section COPYRIGHT
//
//  Copyright (c) 2016-2026, Devtronic & Nicolai Shlapunov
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

#ifndef AppTask_h
#define AppTask_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "DevCfg.h"

// Type for callback function pointer. Input parameters:
// pointer to object(to use ad this) and pointer to object that called callback
// or other data(not more than pointer size), in last case separate callback
// function should be used
typedef Result (*CallbackPtr)(void* obj_ptr, void* ptr);

#if defined(WATCHDOG_STRICT)
// Forward declaration: WatchdogTask.h includes AppTask.h
class WatchdogTask;
#endif

// *****************************************************************************
// * AppTask class. This class is wrapper for call C++ function from class. ****
// *****************************************************************************
class AppTask
{
  public:
    // *************************************************************************
    // ***   Init Task   *******************************************************
    // *************************************************************************
    virtual Result InitTask(void) {return CreateTask();}

    // *************************************************************************
    // ***   Callback   ********************************************************
    // *************************************************************************
    Result Callback(CallbackPtr func_ptr, void* obj_ptr, void* ptr);

    // *************************************************************************
    // ***   GetCurrent   ******************************************************
    // *************************************************************************
    static inline AppTask* GetCurrent(void) {return reinterpret_cast<AppTask*>(Rtos::GetCurrentTaskParam());}

    // *************************************************************************
    // ***   StartTimer function   *********************************************
    // *************************************************************************
    Result StartTimer();

    // *************************************************************************
    // ***   StopTimer function   **********************************************
    // *************************************************************************
    // With WATCHDOG_STRICT task isn't monitored until timer is started again
    Result StopTimer();

    // *************************************************************************
    // ***   GetName function   ************************************************
    // *************************************************************************
    const char* GetName() const {return task_name;}

  protected:
#if defined(WATCHDOG_STRICT)
    // Watchdog task for reports: watchdog.Report(*this, timeout_ms). Bound
    // before main(), so it can't be used by constructors of static objects.
    static WatchdogTask& watchdog;
#endif

    // *************************************************************************
    // ***   Constructor   *****************************************************
    // *************************************************************************
    AppTask(uint16_t stk_size, uint8_t task_prio, const char name[],
            uint16_t queue_len = 0u, uint16_t queue_msg_size = 0u,
            void* task_msg_p = nullptr, uint32_t task_interval_ms = 0u,
            bool tmr_priority = false) :
      ctrl_queue((queue_len + 2u), sizeof(CtrlQueueMsg)),
      task_queue(queue_len, queue_msg_size), task_msg_ptr(task_msg_p),
      timer(task_interval_ms, RtosTimer::REPEATING, TimerCallback, (void*)this),
      timer_priority(tmr_priority), stack_size(stk_size),
      task_priority(task_prio), task_name(name) {};

    // *************************************************************************
    // ***   Virtual destructor - prevent warning   ****************************
    // *************************************************************************
    virtual ~AppTask() {};

    // *************************************************************************
    // ***   Create task function   ********************************************
    // *************************************************************************
    // * This function creates new task in FreeRTOS, provide pointer to function
    // * and pointer to class as parameter. When TaskFunctionCallback() called
    // * from FreeRTOS, it use pointer to class from parameter to call virtual
    // * functions.
    Result CreateTask();

    // *************************************************************************
    // ***   Setup function   **************************************************
    // *************************************************************************
    // * * virtual function - some tasks may not have Setup() actions
    virtual Result Setup() {return Result::RESULT_OK;}

    // *************************************************************************
    // ***   IntervalTimerExpired function   ***********************************
    // *************************************************************************
    // * Empty virtual function - some tasks may not have TimerExpired() actions
    virtual Result TimerExpired(uint32_t missed_cnt) {return Result::RESULT_OK;}

    // *************************************************************************
    // ***   ProcessMessage function   *****************************************
    // *************************************************************************
    // * Empty virtual function - some tasks may not have ProcessMessage() actions
    virtual Result ProcessMessage() {return Result::RESULT_OK;}

    // *************************************************************************
    // ***   ProcessCallback function   ****************************************
    // *************************************************************************
    // * Empty virtual function - some tasks may not have ProcessCallback() actions
    virtual Result ProcessCallback(const void* ptr) {return Result::RESULT_OK;}

    // *************************************************************************
    // ***   Loop function   ***************************************************
    // *************************************************************************
    // * Empty virtual function - some tasks may not have Loop() actions
    virtual Result Loop() {return Result::RESULT_OK;}

    // *************************************************************************
    // ***   SendTaskMessage function   ****************************************
    // *************************************************************************
    Result SendTaskMessage(void* task_msg, bool is_task_priority = false, bool is_ctrl_priority = false);

  private:
    // Task control queue message types
    enum CtrlQueueMsgType
    {
       CTRL_TIMER_MSG,
       CTRL_CALLBACK_MSG,
       CTRL_TASK_QUEUE_MSG
    };
    // Task control queue message struct
    struct CtrlQueueMsg
    {
      CtrlQueueMsgType type;
      CallbackPtr func_ptr;
      void* obj_ptr;
      void* ptr;
    };
    // Task control queue
    RtosQueue ctrl_queue;

    // Task queue
    RtosQueue task_queue;
    // Pointer to receive message buffer
    void* task_msg_ptr;

    // Timer object
    RtosTimer timer;
    // Flag indicates that timer control message have to be priority
    bool timer_priority = false;
    // Flag indicates that timer control message is in the control queue. Only
    // one timer message can be there: timer ticks while it waits are counted
    // in timer_skip_cnt instead of filling the queue.
    bool timer_msg_pending = false;
    // How many timer ticks were skipped since last timer message was sent
    uint32_t timer_skip_cnt = 0u;
    // How long IntLoop() waits for a control message: two timer periods while
    // the timer runs, forever while it is stopped. Changed only by the task.
    uint32_t ctrl_wait_ms = UINT32_MAX;

    // Task stack size
    uint16_t stack_size;
    // Task priority
    uint8_t task_priority;
    // Pointer to the task name
    const char* task_name;

    // *************************************************************************
    // ***   IntLoop function   ************************************************
    // *************************************************************************
    Result IntLoop();

    // *************************************************************************
    // ***   TaskFunctionCallback   ********************************************
    // *************************************************************************
    static void TaskFunctionCallback(void* ptr);

    // *************************************************************************
    // ***   IntervalTimerCallback function   **********************************
    // *************************************************************************
    static void TimerCallback(void* ptr);

    // *************************************************************************
    // ***   SendControlMessage function   *************************************
    // *************************************************************************
    Result SendControlMessage(const CtrlQueueMsg& ctrl_msg, bool is_priority = false);

    // *************************************************************************
    // ***   Change counter   **************************************************
    // *************************************************************************
    // Returns new counter value
    static uint32_t ChangeCnt(bool is_up);

    // *************************************************************************
    // ***   Get counter   *****************************************************
    // *************************************************************************
    static uint32_t GetStartupCnt(void);

    // *************************************************************************
    // ***   Private constructor and assign operator - prevent copying   *******
    // *************************************************************************
    AppTask();
    AppTask(const AppTask&);
    AppTask& operator=(const AppTask&);
};

#endif
