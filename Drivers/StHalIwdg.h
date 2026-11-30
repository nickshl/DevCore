// *****************************************************************************
// @file StHalIwdg.h
// @author Nicolai Shlapunov
//
// @details DevCore: STM32 HAL independent watchdog driver, header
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

#ifndef StHalIwdg_h
#define StHalIwdg_h

// *****************************************************************************
// ***   Includes   ************************************************************
// *****************************************************************************
#include "DevCfg.h"
#include "Interfaces/IWatchdog.h"

// *****************************************************************************
// ***   This driver can be compiled only if IWDG configured in CubeMX   *******
// *****************************************************************************
#ifdef HAL_IWDG_MODULE_ENABLED
#include "iwdg.h"
#else
typedef uint32_t IWDG_HandleTypeDef; // Dummy IWDG handle for compilation
#endif

// *****************************************************************************
// ***   STM32 HAL Independent Watchdog Driver Class   *************************
// *****************************************************************************
// The watchdog timeout(prescaler and reload) is configured in STM32CubeMX. The
// CubeMX init function(MX_IWDG_Init) configures and starts the watchdog, and
// once started it can't be stopped. So the driver gets it as a parameter and
// calls it in Start(). To keep CubeMX from calling it in main(), check "Do Not
// Generate Function Call" for MX_IWDG_Init in Project Manager -> Advanced
// Settings.
class StHalIwdg : public IWatchdog
{
  public:
    // *************************************************************************
    // ***   Public: Constructor   *********************************************
    // *************************************************************************
    // hiwdg - CubeMX watchdog handle, init_function - CubeMX init function
    explicit StHalIwdg(IWDG_HandleTypeDef& hiwdg, void (*init_function)(void)) :
      iwdg(hiwdg), init(init_function) {};

    // *************************************************************************
    // ***   Public: Init   ****************************************************
    // *************************************************************************
    // Stops the watchdog while the debugger halts the core
    virtual Result Init();

    // *************************************************************************
    // ***   Public: Start   ***************************************************
    // *************************************************************************
    // Calls the CubeMX init function: it configures and starts the watchdog
    virtual Result Start();

    // *************************************************************************
    // ***   Public: Refresh   *************************************************
    // *************************************************************************
    virtual Result Refresh();

    // *************************************************************************
    // ***   Public: IsResetCause   ********************************************
    // *************************************************************************
    // Reads the reset flag. Flags are kept until the application clears them
    // with __HAL_RCC_CLEAR_RESET_FLAGS().
    virtual bool IsResetCause();

  private:
    // Watchdog handle
    IWDG_HandleTypeDef& iwdg;
    // CubeMX init function
    void (*init)(void);
};

#endif
