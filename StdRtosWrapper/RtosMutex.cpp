// *****************************************************************************
// @file RtosMutex.cpp
// @author Nicolai Shlapunov
//
// @details DevCore: C++ standard library Mutex Wrapper Class, implementation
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
#include "DevCfg.h"

// This wrapper is compiled only when DevCfgUsr.h selects it
#if defined(STD_RTOS_WRAPPER)

#include "RtosMutex.h"

#include <chrono>

// *****************************************************************************
// ***   Lock   ****************************************************************
// *****************************************************************************
Result RtosMutex::Lock(uint32_t ticks_to_wait)
{
  bool res = false;
  if(ticks_to_wait == UINT32_MAX)
  {
    mutex.lock();
    res = true;
  }
  else
  {
    res = mutex.try_lock_for(std::chrono::milliseconds(ticks_to_wait));
  }
  if(res) owner = std::this_thread::get_id();
  return res ? Result::RESULT_OK : Result::ERR_MUTEX_LOCK;
}

// *****************************************************************************
// ***   Release   *************************************************************
// *****************************************************************************
Result RtosMutex::Release()
{
  Result result = Result::ERR_MUTEX_RELEASE;
  // Only the owner can release the mutex, as in FreeRTOS
  if(owner.load() == std::this_thread::get_id())
  {
    owner = std::thread::id();
    mutex.unlock();
    result = Result::RESULT_OK;
  }
  return result;
}

// *****************************************************************************
// ***   IsTakenByCurrentTask   ************************************************
// *****************************************************************************
bool RtosMutex::IsTakenByCurrentTask(void)
{
  return (owner.load() == std::this_thread::get_id());
}

#endif
