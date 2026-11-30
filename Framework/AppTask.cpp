// *****************************************************************************
// @file AppTask.cpp
// @author Nicolai Shlapunov
//
// @details DevCore: Application Task Base Class, implementation
//
// @copyright Copyright (c) 2016, Devtronic & Nicolai Shlapunov
//            All rights reserved.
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
#include "AppTask.h"
#include "WatchdogTask.h"
#include "DevCfgRtos.h"

// *****************************************************************************
// ***   Static variables   ****************************************************
// *****************************************************************************
static RtosMutex startup_mutex;
static uint32_t startup_cnt = 0u;

#if defined(WATCHDOG_STRICT)
// Watchdog task for reports
WatchdogTask& AppTask::watchdog = WatchdogTask::GetInstance();
#endif

// *****************************************************************************
// ***   Callback function   ***************************************************
// *****************************************************************************
Result AppTask::Callback(const CallbackPtr func_ptr, void* obj_ptr, void* ptr)
{
  Result result = Result::ERR_NULL_PTR;

  // If callback call happens in the same task - no need to send it via queue,
  // call it right away. If timer period is zero and task queue doesn't exist, we
  // couldn't send callback via queue, so execute it in current task. Use mutex
  // inside callback in this case.
  if((this == GetCurrent()) || ((timer.GetTimerPeriod() == 0u) && (task_queue.GetQueueLen() == 0u)))
  {
    // If callback function pointer set
    if(func_ptr != nullptr)
    {
      // Call function by pointer
      result = func_ptr(obj_ptr, ptr);
    }
    else
    {
      // Otherwise call virtual function for callback process
      result = ProcessCallback(ptr);
    }
  }
  // To make a callback either func_ptr or ptr should be set
  else if((func_ptr != nullptr) || (ptr != nullptr))
  {
    // Create control timer message
    CtrlQueueMsg callback_msg;
    callback_msg.type = CTRL_CALLBACK_MSG;
    callback_msg.func_ptr = func_ptr;
    callback_msg.obj_ptr = obj_ptr;
    callback_msg.ptr = ptr;

    // Send message to the control queue
    result = SendControlMessage(callback_msg);
  }
  else
  {
    ; // Do nothing - MISRA rule
  }

  // Return result
  return result;
}

// *****************************************************************************
// ***   Create task function   ************************************************
// *****************************************************************************
Result AppTask::CreateTask()
{
  Result result = Result::RESULT_OK;

  // If interval timer period isn't zero or task queue present
  if((timer.GetTimerPeriod() != 0u) || (task_queue.GetQueueLen() != 0u))
  {
    // Set Control Queue name
    ctrl_queue.SetName(task_name, "Ctrl");
    // Create control queue
    result = ctrl_queue.Create();
  }
  // If task queue present
  if(task_queue.GetQueueLen() != 0u)
  {
    // Set Task Queue name
    task_queue.SetName(task_name, "Task");
    // Create task queue
    result |= task_queue.Create();
  }
  // If interval timer period isn't zero
  if(timer.GetTimerPeriod() != 0u)
  {
    // Create timer
    result |= timer.Create();
  }
  // Create task: function - TaskFunctionCallback(), parameter - pointer to "this"
  result |= Rtos::TaskCreate(TaskFunctionCallback, task_name, stack_size, this, task_priority);

  // Check result
  if(result.IsBad())
  {
    // TODO: implement error handling
    Break();
  }

  // Return result
  return result;
}

// *****************************************************************************
// ***   SendTaskMessage function   ********************************************
// *****************************************************************************
Result AppTask::SendTaskMessage(void* task_msg, bool is_task_priority, bool is_ctrl_priority)
{
  Result result = Result::RESULT_OK;

  // Send task message to front or back of task queue
  if(is_task_priority == true)
  {
    result = task_queue.SendToFront(task_msg);
  }
  else
  {
    result = task_queue.SendToBack(task_msg);
  }

  // If successful - send message to the control queue
  if(result.IsGood())
  {
    CtrlQueueMsg ctrl_msg;
    ctrl_msg.type = CTRL_TASK_QUEUE_MSG;
    // Only if both task and control priority set make sense to make send control
    // message as priority. Priority task and non-priority control is very useful
    // if task message can't be processed right away and have to be resend itself
    // to the front of task queue. To allow other control messages(timer, callback)
    // to be processed while task message loops task control message shouldn't be
    // sent as priority message
    result = SendControlMessage(ctrl_msg, is_task_priority && is_ctrl_priority);

    if(result.IsBad())
    {
      // If we got there, it mean that control queue is full and we can't add
      // CTRL_TASK_QUEUE_MSG to it. As result, message we added to task_queue
      // will stuck there. To reduce task_queue by one message we added and
      // prevent it stuck, we can do non blocking read from the task queue.
      // The problem: we can add message to the front and to the back, but we
      // can remove message only from the front. As result, we can lost
      // previously added message and not the one we added just now. We also
      // reading this message into the buffer provided by caller, so caller
      // shouldn't expect that the message will stay intact after
      // SendTaskMessage() call if it returns an error.
      task_queue.Receive(task_msg, 0u);

      // Set specific error to indicate that we lost message, but not the one we
      // just added(ERR_QUEUE_WRITE would indicate that).
      result = Result::ERR_CTRL_QUEUE_WRITE;
    }
  }
  else
  {
    // If we got there, it mean that task_queue is full and we lost that
    // message. The developer should handle that by checking an error.
  }

  // Return result
  return result;
}

// *****************************************************************************
// ***   IntLoop function   ****************************************************
// *****************************************************************************
Result AppTask::IntLoop()
{
  Result result = Result::RESULT_OK;

  while(result.IsGood())
  {
    // Buffer for control message
    CtrlQueueMsg ctrl_msg;
    // Read on the control queue
    result = ctrl_queue.Receive(&ctrl_msg, ctrl_wait_ms);
    // If successful
    if(result.IsGood())
    {
      // Check message type
      switch(ctrl_msg.type)
      {
        case CTRL_TIMER_MSG:
          // Clear flag before the call: a timer tick during TimerExpired() can send the next timer message
          timer_msg_pending = false;
#if defined(WATCHDOG_STRICT)
          // Report to watchdog: timer messages arrive only while timer runs
          watchdog.Report(*this, timer.GetTimerPeriod() * WATCHDOG_TIMER_PERIODS);
#endif
          // Call timer and pass number of skipped ticks
          result = TimerExpired((uint32_t)(uintptr_t)ctrl_msg.ptr);
          break;

        case CTRL_CALLBACK_MSG:
          // If callback function pointer set
          if(ctrl_msg.func_ptr != nullptr)
          {
            // Call function by pointer
            result = ctrl_msg.func_ptr(ctrl_msg.obj_ptr, ctrl_msg.ptr);
          }
          else
          {
            // Otherwise call virtual function for callback process
            result = ProcessCallback(ctrl_msg.ptr);
          }
          break;

         case CTRL_TASK_QUEUE_MSG:
         {
           // Non blocking read from the task queue
           result = task_queue.Receive(task_msg_ptr, 0u);
           // If successful
           if(result.IsGood())
           {
             // Process it!
             result = ProcessMessage();
           }
           else
           {
             // TODO: implement error handling
             Break();
           }
           break;
         }

         default:
           result = Result::ERR_INVALID_ITEM;
           break;
      }
    }
    else
    {
      // TODO: implement error handling
      Break();
    }
  }

  // Return result
  return result;
}

// *****************************************************************************
// ***   TaskFunctionCallback   ************************************************
// *****************************************************************************
void AppTask::TaskFunctionCallback(void* ptr)
{
  Result result = Result::ERR_NULL_PTR;

  if(ptr != nullptr)
  {
    // Set good result
    result = Result::RESULT_OK;
    // Get reference to the task object
    AppTask& app_task = *(static_cast<AppTask*>(ptr));

    // Increment counter before call Setup()
    ChangeCnt(true);
    // Pause for give other tasks chance to run Setup() in order to increment counter
    RtosTick::DelayTicks(1u);
    // Call virtual Setup() function from AppTask class
    result = app_task.Setup();
    // Prevent other task to start if Setup() unsuccessful
    if(result.IsGood())
    {
      // Decrement counter after call Setup()
      uint32_t cnt = ChangeCnt(false);
#if defined(WATCHDOG_STRICT)
      // Last task finished Setup() - start watchdog
      if(cnt == 0u) watchdog.Start();
#else
      (void)cnt; // Used only by strict watchdog
#endif
      // Pause while other tasks run Setup() before executing any Loop()
      while(GetStartupCnt() != 0u) RtosTick::DelayTicks(1u);

      // If no timer or queue - just call Loop() function
      if((app_task.timer.GetTimerPeriod() == 0u) && (app_task.task_queue.GetQueueLen() == 0u))
      {
        // Call virtual Loop() function from AppTask class
        while(app_task.Loop() == Result::RESULT_OK);
      }
      else
      {
        // Start task timer if needed
        if(app_task.timer.GetTimerPeriod() != 0u)
        {
          result = app_task.timer.Start();
          // Timer message has to arrive at least every two timer periods
          app_task.ctrl_wait_ms = app_task.timer.GetTimerPeriod() * 2u;
        }
        // Check result
        if(result.IsGood())
        {
          // Call internal AppTask function
          result = app_task.IntLoop();
        }
        // Stop task timer if needed
        if(app_task.timer.GetTimerPeriod() != 0u)
        {
          result |= app_task.timer.Stop();
        }
      }
    }
  }

  // Check result
  if(result.IsBad())
  {
    // TODO: implement error handling
    Break();
  }

  // Delete task after exit
  Rtos::TaskDelete();
}

// *****************************************************************************
// ***   TimerCallback function   **********************************************
// *****************************************************************************
void AppTask::TimerCallback(void* ptr)
{
  Result result = Result::ERR_NULL_PTR;

  if(ptr != nullptr)
  {
    // Get reference to the task object
    AppTask& task = *((AppTask*)ptr);

    // Send timer message only if previous one is already processed
    if(task.timer_msg_pending == false)
    {
      // Set flag before send: task can receive message only after it is sent,
      // so it can't clear the flag before it is set
      task.timer_msg_pending = true;

      // Create control timer message
      CtrlQueueMsg timer_msg;
      timer_msg.type = CTRL_TIMER_MSG;
      timer_msg.ptr = (void*)(uintptr_t)task.timer_skip_cnt; // Save timer skip counter as pointer

      // Send message to the control queue
      result = task.SendControlMessage(timer_msg, task.timer_priority);

      // Check result and if it good clear skip counter
      if(result.IsGood())
      {
        task.timer_skip_cnt = 0u; // Clear skip counter after successful send
      }
      else
      {
#if defined(APPTASK_TIMER_STRICT)
        // Control queue is full - fatal error
        Break();
#endif
        task.timer_msg_pending = false; // Message isn't in the queue
        task.timer_skip_cnt++; // Increment timer skip counter
      }
    }
    else
    {
#if defined(APPTASK_TIMER_STRICT)
      // Task didn't process previous tick within one period - fatal error
      Break();
#endif
      // Timer message is still in the queue - just count skipped tick
      task.timer_skip_cnt++;
    }
  }
  else
  {
    // Should never happen, but if it does - set error
    Break();
  }
}

// *****************************************************************************
// ***   StartTimer function   *************************************************
// *****************************************************************************
Result AppTask::StartTimer()
{
  Result result = Result::ERR_CANNOT_EXECUTE;

  // Only task itself can start its timer
  if(GetCurrent() == this)
  {
    result = timer.Start();
    // Timer message has to arrive at least every two timer periods
    ctrl_wait_ms = timer.GetTimerPeriod() * 2u;
  }

  // Return result
  return result;
}

// *****************************************************************************
// ***   StopTimer function   **************************************************
// *****************************************************************************
Result AppTask::StopTimer()
{
  Result result = Result::ERR_CANNOT_EXECUTE;

  // Only task itself can stop its timer
  if(GetCurrent() == this)
  {
    result = timer.Stop();
    // Task without timer can wait for a message forever
    ctrl_wait_ms = UINT32_MAX;
#if defined(WATCHDOG_STRICT)
    // Not monitored until next timer message
    watchdog.Remove(*this);
#endif
  }

  // Return result
  return result;
}

// *****************************************************************************
// ***   SendControlMessage function   *****************************************
// *****************************************************************************
Result AppTask::SendControlMessage(const CtrlQueueMsg& ctrl_msg, bool is_priority)
{
  Result result = Result::RESULT_OK;

  if(is_priority == true)
  {
    result = ctrl_queue.SendToFront(&ctrl_msg);
  }
  else
  {
    result = ctrl_queue.SendToBack(&ctrl_msg);
  }

  // Return result
  return result;
}

// *****************************************************************************
// ***   Change counter   ******************************************************
// *****************************************************************************
uint32_t AppTask::ChangeCnt(bool is_up)
{
  // Take semaphore before change counter
  startup_mutex.Lock();
  // Check direction
  if(is_up == true)
  {
    // Increment counter
    startup_cnt++;
  }
  else
  {
    // Decrement counter
    startup_cnt--;
  }
  // Read counter under the mutex: other tasks change it
  uint32_t cnt = startup_cnt;
  // Give semaphore after changes
  startup_mutex.Release();
  // Return new value
  return cnt;
}

// *****************************************************************************
// ***   Get counter   *********************************************************
// *****************************************************************************
uint32_t AppTask::GetStartupCnt(void)
{
  // Take semaphore before read counter: other tasks change it under the mutex
  startup_mutex.Lock();
  // Read counter
  uint32_t cnt = startup_cnt;
  // Give semaphore after read
  startup_mutex.Release();
  // Return result
  return cnt;
}
