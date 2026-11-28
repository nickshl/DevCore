// *****************************************************************************
// @file DisplayDrv.cpp
// @author Nicolai Shlapunov
//
// @details DevCore: Display Driver Class, implementation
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
#include "DisplayDrv.h"

// *****************************************************************************
// ***   Public: Get Instance   ************************************************
// *****************************************************************************
DisplayDrv& DisplayDrv::GetInstance(void)
{
  // Static declaration of display driver
  static DisplayDrv display_drv;
  // Return display driver
  return display_drv;
}

// *****************************************************************************
// ***   Public: Init Display Driver Task   ************************************
// *****************************************************************************
Result DisplayDrv::InitTask(IDisplay& in_display)
{
  // Save display driver pointer
  display = &in_display;
  // Set width and height variables for screen
  width = display->GetWidth();
  height = display->GetHeight();
  // Check if we have enough buffer size to draw display line in any orientation
  if((display->GetPixelDataCnt(width) > (int32_t)sizeof(scr_buf[0u])) || display->GetPixelDataCnt(height) > (int32_t)sizeof(scr_buf[0u]))
  {
    Break();
  }
  // No touch driver - set pointer to nullptr, it is ok, since we  check this
  // condition everywhere where we using this pointer
  touch = nullptr;
  // Create task
  return AppTask::InitTask();
}

// *****************************************************************************
// ***   Public: Init Display Driver Task   ************************************
// *****************************************************************************
Result DisplayDrv::InitTask(IDisplay& in_display, ITouchscreen& in_touch)
{
  // Save display driver pointer
  display = &in_display;
  // Set width and height variables for screen
  width = display->GetWidth();
  height = display->GetHeight();
  // Check if we have enough buffer size to draw display line in any orientation
  if((display->GetPixelDataCnt(width) > (int32_t)sizeof(scr_buf[0u])) || display->GetPixelDataCnt(height) > (int32_t)sizeof(scr_buf[0u]))
  {
    Break();
  }
  // Store touch driver pointer
  touch = &in_touch;
  // Create task
  return AppTask::InitTask();
}

// *****************************************************************************
// ***   Public: Display Driver Setup   ****************************************
// *****************************************************************************
Result DisplayDrv::Setup()
{
  // Task can't be initialized without display driver
  Result result = Result::ERR_NULL_PTR;

  // If pointer to display present
  if(display != nullptr)
  {
    // Init display driver
    display->Init();
    // Set inversion
    InvertDisplay(inversion);
    // Update rotation. It also prepares display for the update mode, which can
    // be set earlier than Display initialization.
    SetRotation(rotation);

    // Main list always full screen
    list.SetParams(0, 0, width, height);

    // If pointer to touchscreen present
    if(touch != nullptr)
    {
      // Init touchscreen driver
      touch->Init();
    }

#if defined(DISPLAY_DEBUG_INFO)
    // Set string parameters
    fps_str.SetParams(str, DISPLAY_DEBUG_INFO_X, DISPLAY_DEBUG_INFO_Y, DISPLAY_DEBUG_INFO_COLOR, DISPLAY_DEBUG_INFO_FONT::GetInstance());
    // Max Z
    fps_str.Show(0xFFFFFFFFU);
#endif

#if defined(DISPLAY_DEBUG_TOUCH)
    // Set circle parameters
    touch_cir.SetParams(0, 0, 3, COLOR_YELLOW, true);
    // Max Z
    touch_cir.Show(0xFFFFFFFFU);
#endif

    // Set result
    result = Result::RESULT_OK;
  }

  // Return result
  return result;
}

// *****************************************************************************
// ***   Public: Display Driver Loop   *****************************************
// *****************************************************************************
Result DisplayDrv::Loop()
{
#if defined(DISPLAY_DEBUG_INFO)
  // Variable for find FPS
  uint32_t time_ms = RtosTick::GetTimeMs();
#endif

  // If semaphore doesn't exist or taken within 50 ms - skip draw screen
  // This is need for update touchscreen state every 50 ms(20 times per second)
  // even if display is not updated
  if(screen_update.Take(50U) == Result::RESULT_OK)
  {
    // Lock frame only: line mutex is taken for each line, so other tasks can
    // change objects between lines
    if(frame_mutex.Lock() == Result::RESULT_OK)
    {
#if defined(UPDATE_AREA_ENABLED) && defined(MULTIPLE_UPDATE_AREAS)
      // Get current number of update areas
      uint32_t n = areas.GetItemsCnt();
      // To process touch we should not sit there forever if areas constantly adding
      for(uint32_t i = 0u; (i < n) && !areas.IsEmpty(); i++)
#endif
      {
        // Take line semaphore to copy area
        line_mutex.Lock();
#if defined(UPDATE_AREA_ENABLED)
        // Get update ares
  #if defined(MULTIPLE_UPDATE_AREAS)
        areas.Pop(area);
  #else
        // Draw only if area was invalidated since last draw
        bool is_area_dirty = is_dirty;
        // Clear flag to allow invalidate smaller area
        is_dirty = false;
  #endif
        // Copy area
        uint16_t start_x = area.start_x;
        uint16_t start_y = area.start_y;
        uint16_t end_x = area.end_x;
        uint16_t end_y = area.end_y;
#else
        // No update area - update whole display. In Left to Right mode the
        // display is rotated: its lines are screen columns.
        uint16_t start_x = 0u;
        uint16_t start_y = 0u;
        uint16_t end_x = (IsLeftRight() ? height : width) - 1u;
        uint16_t end_y = (IsLeftRight() ? width : height) - 1u;
#endif

        // Give semaphore after changes
        line_mutex.Release();

#if defined(UPDATE_AREA_ENABLED) && !defined(MULTIPLE_UPDATE_AREAS)
        // Area wasn't invalidated since last draw - nothing to draw
        if(is_area_dirty)
#endif
        {
          // Set flag if data need preparation - call virtual function once per frame
          bool is_data_need_preparation = display->IsDataNeedPreparation();
          // Set address window for all screen
          display->SetAddrWindow(start_x, start_y, end_x, end_y);
          // Find number of pixels for given area
          uint16_t pixels_cnt = end_x - start_x + 1u;
          // For each line/row
          for(int32_t i = start_y; i <= end_y; i++)
          {
            // Find current line in buffer
            scr_line_idx = i % 2;
            // Clear part of buffer used by the line
            for(uint32_t i = 0u; i < pixels_cnt; i++) scr_buf[scr_line_idx][i] = bkg_color;
            // Take semaphore before draw line
            line_mutex.Lock();
            // Draw list to buf. In Left to Right mode line i of the rotated
            // display is screen column (width - 1 - i), and pixels of the
            // line go from top to bottom of the screen (see InvalidateArea()).
#if defined(USE_UPDATE_TOP_BOTTOM) && defined(USE_UPDATE_LEFT_RIGHT)
            if(IsLeftRight()) list.DrawInBufH(scr_buf[scr_line_idx], pixels_cnt, (width - 1) - i, start_x);
            else              list.DrawInBufW(scr_buf[scr_line_idx], pixels_cnt, i, start_x);
#elif defined(USE_UPDATE_LEFT_RIGHT)
            list.DrawInBufH(scr_buf[scr_line_idx], pixels_cnt, (width - 1) - i, start_x);
#else
            list.DrawInBufW(scr_buf[scr_line_idx], pixels_cnt, i, start_x);
#endif
            // Give semaphore after changes
            line_mutex.Release();
#if defined(DISPLAY_DEBUG_AREA) // Show display area as needed. Allow to debug unnecessary display updates.
            // Sequential colors will help to see updated area.
            static color_t colors[] = {COLOR_WHITE, COLOR_RED, COLOR_GREEN, COLOR_BLUE, COLOR_YELLOW, COLOR_CYAN, COLOR_MAGENTA};
            static uint32_t cidx = 0;
            // Change color only at first line
            if(i == start_y)
            {
              cidx++;
              if(cidx >= NumberOf(colors)) cidx = 0u;
            }

            if((i == start_y) || (i == end_y))
            {
              for(uint32_t i = 0; i < pixels_cnt; i++)
              {
                scr_buf[scr_line_idx][i] = colors[cidx];
              }
            }
            else
            {
              scr_buf[scr_line_idx][0] = colors[cidx];
              scr_buf[scr_line_idx][pixels_cnt - 1] = colors[cidx];
            }
#endif
            // Check display bits per color
            if(is_data_need_preparation)
            {
              display->PrepareData(scr_buf[scr_line_idx], pixels_cnt);
            }
            // Wait until previous transfer complete
            while(display->IsTransferComplete() == false) RtosTick::Yield();
            // Write stream to LCD
            display->WriteDataStream((uint8_t*)scr_buf[scr_line_idx], display->GetPixelDataCnt(pixels_cnt));
            // DO NOT TRY "OPTIMIZE" CODE !!!
            // Two "while" cycles used for generate next line when previous line
            // transfer via SPI to display.
          }
          // Wait until last transfer complete
          while(display->IsTransferComplete() == false) RtosTick::Yield();
          // Pull up CS
          display->StopTransfer();
        }
      }
      // Give semaphore after draw frame
      frame_mutex.Release();
#if defined(DISPLAY_DEBUG_INFO)
      // Calculate FPS in format XX.X
      fps_x10 = (1000 * 10) / (RtosTick::GetTimeMs() - time_ms);
#endif
    }
  }

  // If pointer to touchscreen present
  if(touch != nullptr)
  {
    bool tmp_is_touch = false;
    int32_t tmp_tx = tx;
    int32_t tmp_ty = ty;

    // Get touch coordinates
    tmp_is_touch = touch->GetXY(tmp_tx, tmp_ty);

    // If touch state changed (move)
    if(is_touch && tmp_is_touch)
    {
      // Take semaphore before draw line
      line_mutex.Lock();
      if((tx != tmp_tx) || (ty != tmp_ty))
      {
        // Call action for parent list
        list.Action(VisObject::ACT_MOVE, tmp_tx, tmp_ty, tx, ty);
      }
      else
      {
        // Call action for parent list
        list.Action(VisObject::ACT_HOLD, tmp_tx, tmp_ty, tx, ty);
      }
      // Give semaphore after changes
      line_mutex.Release();
    }
    // If touch state changed (touch & release)
    if(is_touch != tmp_is_touch)
    {
      // Go thru VisObject list and call Active() function for active object
      // Take semaphore before draw line
      line_mutex.Lock();
      // Call action for parent list
      list.Action(tmp_is_touch ? VisObject::ACT_TOUCH : VisObject::ACT_UNTOUCH, tmp_tx, tmp_ty, tx, ty);
      // Give semaphore after changes
      line_mutex.Release();
    }

#if defined(DISPLAY_DEBUG_TOUCH)
    // Debug code. Can be enabled at compilation time to show touch position.
    if((tx != tmp_tx) || (ty != tmp_ty)) touch_cir.Move(tmp_tx, tmp_ty);
#endif

    // Try to take mutex. 1 ms should be enough.
    if(touchscreen_mutex.Lock(1u) == Result::RESULT_OK)
    {
      // Save new touch state
      is_touch = tmp_is_touch;
      tx = tmp_tx;
      ty = tmp_ty;
      // Give semaphore for drawing frame - we can enter in this "if" statement
      // only if mutex taken
      touchscreen_mutex.Release();
    }
  }

#if defined(DISPLAY_DEBUG_INFO)
  // Debug code. Can be enabled at compilation time.
  if(is_touch) fps_str.SetString(str, sizeof(str), "X: %4ld, Y: %4ld", tx, ty);
  else fps_str.SetString(str, sizeof(str), "FPS: %2lu.%1lu, time: %lu", fps_x10/10, fps_x10%10, RtosTick::GetTimeMs()/1000UL);
#endif

  // Always run
  return Result::RESULT_OK;
}

// *****************************************************************************
// ***   Public: Set display driver   ******************************************
// *****************************************************************************
Result DisplayDrv::SetDisplayDrv(IDisplay& in_display)
{
  Result result = Result::ERR_INVALID_ITEM;
  // Display driver should be set before scheduler started
  if(Rtos::IsSchedulerNotRunning())
  {
    // Save display driver pointer
    display = &in_display;
    // Set width and height variables for screen
    width = display->GetWidth();
    height = display->GetHeight();
    // Set result
    result = Result::RESULT_OK;
  }
  // Return result
  return result;
}

// *****************************************************************************
// ***   Public: Lock display   ************************************************
// *****************************************************************************
Result DisplayDrv::LockDisplay(uint32_t wait_ms)
{
  // Lock frame: Loop() doesn't draw
  Result result = frame_mutex.Lock(wait_ms);
  // If frame locked
  if(result.IsGood())
  {
    // Lock line: other tasks don't change objects and update areas
    result = line_mutex.Lock(wait_ms);
    // If line isn't locked - unlock frame
    if(result.IsBad()) frame_mutex.Release();
  }
  // Return result
  return result;
}

// *****************************************************************************
// ***   Public: Unlock display   **********************************************
// *****************************************************************************
Result DisplayDrv::UnlockDisplay(void)
{
  // Unlock in reverse order
  Result result = line_mutex.Release();
  result |= frame_mutex.Release();
  // Return result
  return result;
}

// *****************************************************************************
// ***   Public: Invalidate Area   *********************************************
// *****************************************************************************
Result DisplayDrv::InvalidateArea(int16_t start_x, int16_t start_y, int16_t end_x, int16_t end_y)
{
  Result result = Result::ERR_BAD_PARAMETER;

#if defined(UPDATE_AREA_ENABLED)
  // Lock display line
  line_mutex.Lock();
#if defined(COLOR_3BIT)
  // In 3 bit mode each byte contains 2 pixels, so we
  // can't start or end at any odd number of pixels.
  if(start_x % 2) start_x--;
  if(start_y % 2) start_y--;
  if(end_x % 2) end_x++;
  if(end_y % 2) end_y++;
#endif
  // Check end points - it can't be greater than screen size
  if(start_x < 0) start_x = 0;
  if(start_y < 0) start_y = 0;
  if(end_x >= width) end_x = width - 1;
  if(end_y >= height) end_y = height - 1;
  // Set area only if it is valid
  if((start_x <= end_x) && (start_y <= end_y))
  {
    if(IsLeftRight())
    {
      // In mode left to right the display is rotated: its X is screen Y and
      // its Y is screen X counted from the right side of the screen. Screen
      // column x is display line (width - 1 - x), so area columns
      // start_x..end_x are display lines (width - 1 - end_x)..(width - 1 - start_x).
      int16_t line_first = (width - 1) - end_x;
      int16_t line_last  = (width - 1) - start_x;
      start_x = start_y;
      end_x = end_y;
      start_y = line_first;
      end_y = line_last;
    }

#if defined(MULTIPLE_UPDATE_AREAS)
    // Add new area to existing one
    area.start_x = start_x;
    area.start_y = start_y;
    area.end_x = end_x;
    area.end_y = end_y;
    areas.Push(area);
#else
    // If display is "dirty"
    if(is_dirty)
    {
      // Add new area to existing one
      if(start_x < area.start_x) area.start_x = start_x;
      if(start_y < area.start_y) area.start_y = start_y;
      if(end_x > area.end_x) area.end_x = end_x;
      if(end_y > area.end_y) area.end_y = end_y;
    }
    else
    {
      // Set area
      area.start_x = start_x;
      area.end_x = end_x;
      area.start_y = start_y;
      area.end_y = end_y;
      is_dirty = true;
    }
#endif

    // All checks passed - result good
    result = Result::RESULT_OK;
  }
  // Unlock display line
  line_mutex.Release();
#else
  // Update area isn't enabled - always good
  result = Result::RESULT_OK;
#endif

  // Return result
  return result;
}

// *****************************************************************************
// ***   Private: Clear Update Areas   *****************************************
// *****************************************************************************
void DisplayDrv::ClearUpdateAreas(void)
{
#if defined(UPDATE_AREA_ENABLED)
  // Lock display line
  line_mutex.Lock();
#if defined(MULTIPLE_UPDATE_AREAS)
  // Remove all queued areas
  areas.Clear();
#else
  // Next InvalidateArea() sets the area instead of adding to it
  is_dirty = false;
#endif
  // Unlock display line
  line_mutex.Release();
#endif
}

// *****************************************************************************
// ***   Public: Invert Display   **********************************************
// *****************************************************************************
void DisplayDrv::InvertDisplay(bool invert)
{
  // Lock display
  LockDisplay();
  // Wait while transfer complete before change settings
  while(display->IsTransferComplete() == false);
  // Set rotation
  display->InvertDisplay(invert);
  // Save inversion
  inversion = invert;
  // Unlock display
  UnlockDisplay();
}

// *****************************************************************************
// ***   Public: Set Rotation   ************************************************
// *****************************************************************************
void DisplayDrv::SetRotation(IDisplay::Rotation rot)
{
  // Lock display
  LockDisplay();
  // Wait while transfer complete before change settings
  while(display->IsTransferComplete() == false);
  // Set rotation
  display->SetRotation(rot);
  // Set width and height variables: they are always the screen size, in
  // both update modes
  width = display->GetWidth();
  height = display->GetHeight();
  // Save rotation
  rotation = rot;
  // In Left to Right update mode the display is rotated one step back: its
  // lines are screen columns
#if defined(USE_UPDATE_LEFT_RIGHT)
  if(IsLeftRight()) display->SetRotation(LeftRightRotation());
#endif
  // Update main list to match full screen
  list.SetParams(0, 0, width, height);
  // Areas queued so far are in the coordinates of the old rotation: drop them
  // and update full screen. Done before display unlocked, so Loop() can't draw
  // an old area in between.
  ClearUpdateAreas();
  InvalidateArea(0, 0, width, height);
  // Unlock display
  UnlockDisplay();
  // If pointer to touchscreen present
  if(touch != nullptr)
  {
    // Get touch coordinates
    touch->SetRotation((ITouchscreen::Rotation)rot);
  }
}

// *****************************************************************************
// ***   Public: Set Update Mode   *********************************************
// *****************************************************************************
// Left to Right update mode exists for drawing like an oscilloscope trace on a
// grid: in Top to Bottom mode every screen line has to run through all data
// array to find what to draw; in Left to Right mode a screen column takes the
// data by its index. Exists only when both modes are compiled in (DevCfgUsr.h).
#if defined(USE_UPDATE_TOP_BOTTOM) && defined(USE_UPDATE_LEFT_RIGHT)
void DisplayDrv::SetUpdateMode(UpdateMode mode)
{
  // Lock display
  LockDisplay();
  // Wait while transfer complete before change settings
  while(display->IsTransferComplete() == false);
  // Save Update mode
  update_mode = mode;
  // Rotate display for the mode
  display->SetRotation(IsLeftRight() ? LeftRightRotation() : rotation);
  // Areas queued so far are in the coordinates of the old mode: drop them and
  // update full screen. Done before display unlocked, so Loop() can't draw an
  // old area in between.
  ClearUpdateAreas();
  InvalidateArea(0, 0, width, height);
  // Unlock display
  UnlockDisplay();
}
#endif

// *****************************************************************************
// ***   Public: Set touchscreen driver(or clear if nullptr passed)   **********
// *****************************************************************************
Result DisplayDrv::SetTouchDrv(ITouchscreen* in_touch)
{
  Result result = Result::ERR_INVALID_ITEM;
  // Touchscreen driver should be set before scheduler started
  if(Rtos::IsSchedulerNotRunning())
  {
    // Store new touch pointer
    touch = in_touch;
    // Set good result
    result = Result::RESULT_OK;
  }
  // Return result
  return result;
}

// *****************************************************************************
// ***   Public: Get Touch X and Y coordinate   ********************************
// *****************************************************************************
bool DisplayDrv::GetTouchXY(int32_t& x, int32_t& y)
{
  // Result variable
  bool result = false;

  // Only if touch present
  if(touch != nullptr)
  {
    // Try to take mutex. 1 ms should be enough.
    if(touchscreen_mutex.Lock(RtosTick::MsToTicks(1u)) == Result::RESULT_OK)
    {
      // If display driver gets touch coordinates and touch still present
      if(is_touch && touch->IsTouched())
      {
        // Return last values
        x = tx;
        y = ty;
        // Set result
        result = true;
      }
      else
      {
        // If no touch - clear flag for prevent return wrong coordinates if
        // display will touched without reads new coordinates
        is_touch = false;
      }
      // Give semaphore for drawing frame - we can enter in this "if" statement
      // only if mutex taken
      touchscreen_mutex.Release();
    }
  }
  // Return result
  return result;
}

// *************************************************************************
// ***   Public: Check touch   *********************************************
// *************************************************************************
bool DisplayDrv::IsTouched()
{
  // Not touched by default
  bool touched = false;
  // If pointer to touchscreen is present
  if(touch != nullptr)
  {
    // Try to take mutex. 1 ms should be enough.
    if(touchscreen_mutex.Lock(1u) == Result::RESULT_OK)
    {
      // Get status
      touched = touch->IsTouched();
      // Give semaphore for drawing frame - we can enter in this "if" statement
      // only if mutex taken
      touchscreen_mutex.Release();
    }
  }
  // Return status
  return touched;
}

// *****************************************************************************
// ***   Public: Calibrate Touchscreen   ***************************************
// *****************************************************************************
void DisplayDrv::TouchCalibrate()
{
  // If pointer to touchscreen present
  if(touch != nullptr)
  {
    // Box for calibration
    Box background(0, 0, width, height, COLOR_BLACK, true);
    Box box(0, 0, 2, 2, COLOR_WHITE, true);
    int32_t tx;
    int32_t ty;
    int32_t x1, x2;
    int32_t y1, y2;

    // Reset calibration
    touch->SetCalibrationConsts(ITouchscreen::COEF, ITouchscreen::COEF, 0, 0);

    // Show background box
    background.Show(0xFFFFFFFFU-1U);
    // Show box
    box.Show(0xFFFFFFFFU);

    // Move box to position
    box.Move(10-1, 10-1);
    // Wait press for get initial coordinates
    while(!GetTouchXY(x1, y1))
    {
      // Update Display
      UpdateDisplay();
      // Delay
      RtosTick::DelayMs(100U);
    }
    // Wait unpress and measure coordinates continuously for averaging
    while(GetTouchXY(tx, ty))
    {
      x1 = (x1 + tx) / 2;
      y1 = (y1 + ty) / 2;
      // Update Display - for update touch coordinates
      UpdateDisplay();
      // Delay
      RtosTick::DelayMs(100U);
    }

    // Move box to position
    box.Move(width - 10 - 1, height - 10 - 1);
    // Wait press for get initial coordinates
    while(!GetTouchXY(x2, y2))
    {
      // Update Display
      UpdateDisplay();
      // Delay
      RtosTick::DelayMs(100U);
    }
    // Wait unpress and measure coordinates continuously for averaging
    while(GetTouchXY(tx, ty))
    {
      x2 = (x2 + tx) / 2;
      y2 = (y2 + ty) / 2;
      // Update Display
      UpdateDisplay();
      // Delay
      RtosTick::DelayMs(100U);
    }

    // Calc coefs
    int32_t kx = ((x2 - x1) * ITouchscreen::COEF) / (width  - 2*10);
    int32_t ky = ((y2 - y1) * ITouchscreen::COEF) / (height - 2*10);
    // kx and ky can't be zero, otherwise divide by zero occurs
    if((kx != 0) && (ky != 0))
    {
      int32_t bx = 10 - (x1 * ITouchscreen::COEF) / kx;
      int32_t by = 10 - (y1 * ITouchscreen::COEF) / ky;
      // Save calibration
      touch->SetCalibrationConsts(kx, ky, bx, by);
    }

    // Hide box
    box.Hide();
  }
}
