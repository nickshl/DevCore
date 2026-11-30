// *****************************************************************************
// @file StHalIwdg.cpp
// @author Nicolai Shlapunov
//
// @details DevCore: STM32 HAL independent watchdog driver, implementation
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
#include "StHalIwdg.h"

// *****************************************************************************
// ***   This driver can be compiled only if IWDG configured in CubeMX   *******
// *****************************************************************************
#ifdef HAL_IWDG_MODULE_ENABLED

// *****************************************************************************
// ***   Public: Init   ********************************************************
// *****************************************************************************
Result StHalIwdg::Init()
{
#if defined(__HAL_DBGMCU_FREEZE_IWDG)
  // Stop watchdog while the core is halted by the debugger
  __HAL_DBGMCU_FREEZE_IWDG();
#endif
  // Always good
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: Start   *******************************************************
// *****************************************************************************
Result StHalIwdg::Start()
{
  Result result = Result::ERR_NULL_PTR;
  // Call CubeMX init function: it configures and starts the watchdog
  if(init != nullptr)
  {
    init();
    result = Result::RESULT_OK;
  }
  // Return result
  return result;
}

// *****************************************************************************
// ***   Public: Refresh   *****************************************************
// *****************************************************************************
Result StHalIwdg::Refresh()
{
  return (HAL_IWDG_Refresh(&iwdg) == HAL_OK) ? Result::RESULT_OK : Result::ERR_CANNOT_EXECUTE;
}

// *****************************************************************************
// ***   Public: IsResetCause   ************************************************
// *****************************************************************************
bool StHalIwdg::IsResetCause()
{
#if defined(RCC_FLAG_IWDGRST)
  return (__HAL_RCC_GET_FLAG(RCC_FLAG_IWDGRST) != 0u);
#else
  return false;
#endif
}

#endif
