// *****************************************************************************
// @file Strng.cpp
// @author Nicolai Shlapunov
//
// @details DevCore: String Visual Object Class, implementation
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
#include "Strng.h"

#include <cstring>
#include <stdio.h>

// *****************************************************************************
// ***   Constructor   *********************************************************
// *****************************************************************************
String::String(const char* str, int32_t x, int32_t y, color_t tc, Font& font)
{
  SetParams(str, x, y, tc, font);
}

// *****************************************************************************
// ***   Constructor   *********************************************************
// *****************************************************************************
String::String(const char* str, int32_t x, int32_t y, color_t tc, color_t bgc, Font& font)
{
  SetParams(str, x, y, tc, bgc, font);
}

// *****************************************************************************
// ***   SetParams   ***********************************************************
// *****************************************************************************
void String::SetParams(const char* str, int32_t x, int32_t y, color_t tc, Font& font)
{
  // Lock object for changes
  LockVisObject();
  // Invalidate area for old string(needed if old string longer than new)
  InvalidateObjArea();
  // Do changes
  string = str;
  x_start = x;
  y_start = y;
  txt_color = tc;
  bg_color = 0;
  font_ptr = &font;
  transpatent_bg = true;
  // Recalculate size based on string length, font and scale
  RecalculateSize();
  // Invalidate area for new string(needed if new string longer than old)
  InvalidateObjArea();
  // Unlock object after changes
  UnlockVisObject();
}

// *****************************************************************************
// ***   SetParams   ***********************************************************
// *****************************************************************************
void String::SetParams(const char* str, int32_t x, int32_t y, color_t tc, color_t bgc, Font& font)
{
  // Lock object for changes
  LockVisObject();
  // Invalidate area for old string(needed if old string longer than new)
  InvalidateObjArea();
  // Do changes
  string = str;
  x_start = x;
  y_start = y;
  txt_color = tc;
  bg_color = bgc;
  font_ptr = &font;
  transpatent_bg = false;
  // Recalculate size based on string length, font and scale
  RecalculateSize();
  // Invalidate area for new string(needed if new string longer than old)
  InvalidateObjArea();
  // Unlock object after changes
  UnlockVisObject();
}

// *****************************************************************************
// ***   SetColor   ************************************************************
// *****************************************************************************
void String::SetColor(color_t tc, color_t bgc, bool is_trnsp)
{
  // Check if parameters changed
  if((tc != txt_color) || (bgc != bg_color) || (is_trnsp != transpatent_bg))
  {
    // No Lock/Unlock since it will not break anything
    txt_color = tc;
    bg_color = bgc;
    transpatent_bg = is_trnsp;
    // Invalidate area
    InvalidateObjArea();
  }
}

// *****************************************************************************
// ***   Public: SetFont   *****************************************************
// *****************************************************************************
void String::SetFont(Font& font)
{
  // Check if font changed
  if(&font != font_ptr)
  {
    // Lock object for changes
    LockVisObject();
    // Invalidate area for old string(needed if old string font bigger than new one)
    InvalidateObjArea();
    // Do changes
    font_ptr = &font;
    // Recalculate size based on string length, font and scale
    RecalculateSize();
    // Invalidate area for new string(needed if new string font bigger than old one)
    InvalidateObjArea();
    // Unlock object after changes
    UnlockVisObject();
  }
}

// *****************************************************************************
// ***   SetParams   ***********************************************************
// *****************************************************************************
void String::SetScale(uint8_t s)
{
  // Scale have to be positive number
  if(s > 0u)
  {
    // Lock object for changes
    LockVisObject();
    // Invalidate area for old string(needed if old string scale bigger than new one)
    InvalidateObjArea();
    // Do changes
    scale = s;
    // Recalculate size based on string length, font and scale
    RecalculateSize();
    // Invalidate area for new string(needed if new string scale bigger than old one)
    InvalidateObjArea();
    // Unlock object after changes
    UnlockVisObject();
  }
}

// *****************************************************************************
// ***   SetString   ***********************************************************
// *****************************************************************************
void String::SetString(const char* str, bool force)
{
  // Lock object for changes
  LockVisObject();
  // Ignore if same string set again
  if((string != str) || force)
  {
    // Invalidate area for old string(needed if old string longer than new)
    InvalidateObjArea();
    // Set new pointer to string
    string = str;
    // Since this function accept only pointer to constant string - clear length
    length = 0u;
    // Recalculate size based on string length, font and scale
    RecalculateSize();
    // Invalidate area for new string(needed if new string longer than old)
    InvalidateObjArea();
  }
  // Unlock object after changes
  UnlockVisObject();
}

// *****************************************************************************
// ***   SetString   ***********************************************************
// *****************************************************************************
void String::SetString(char* buf, uint32_t len, const char* format, ...)
{
  // Argument list
  va_list arglist;
  va_start(arglist, format);
  // Lock object for changes
  LockVisObject();
  // Create string
  SetString((char*)buf, len, format, arglist);
  // Unlock object after changes
  UnlockVisObject();
  // End argument list
  va_end(arglist);
}

// *****************************************************************************
// ***   Printf   **************************************************************
// *****************************************************************************
void String::Printf(const char* format, ...)
{
  // If we don't have valid buffer - don't do anything
  if((string != nullptr) && (length != 0u))
  {
    // Argument list
    va_list arglist;
    va_start(arglist, format);
    // Lock object for changes
    LockVisObject();
    // Create string
    SetString((char*)string, length, format, arglist);
    // Unlock object after changes
    UnlockVisObject();
    // End argument list
    va_end(arglist);
  }
}

// *****************************************************************************
// ***   Put line in buffer   **************************************************
// *****************************************************************************
#if defined(USE_UPDATE_TOP_BOTTOM)
void String::DrawInBufW(color_t* buf, int32_t n, int32_t line, int32_t start_x)
{
  // Pointer to string. Will increment for get characters. Placed there because
  // of SetStringPtr() function existence.
  const char* str = string;

  // Draw only if needed
  if((line >= y_start) && (line <= y_end) && (str != nullptr) && (font_ptr != nullptr))
  {
    // Font parameters and colors: read once, not for every pixel
    const uint32_t font_w = font_ptr->GetCharW();
    const uint32_t font_h = font_ptr->GetCharH();
    const uint32_t bytes_per_char = font_ptr->GetBytesPerChar();
    const uint32_t bytes_per_line = bytes_per_char / font_h;
    const uint32_t symbol_scale = scale;
    const int32_t symbol_w = font_w * symbol_scale;
    const color_t txt = txt_color;
    const color_t bg = bg_color;
    const bool transparent = transpatent_bg;
    // Current symbol X position
    int32_t x = x_start - start_x;
    // Number of bytes need skipped for draw line
    uint32_t skip_bytes = ((line - y_start) / scale) * bytes_per_char / font_h;

    // While we have symbols and they are in the buffer
    while((*str != '\0') && (x < n))
    {
      // Symbol is completely before the buffer - skip it
      if(x + symbol_w <= 0)
      {
        x += symbol_w;
      }
      else
      {
        uint32_t b = 0u;
        // Get pointer to character data
        const uint8_t* char_ptr = font_ptr->GetCharGataPtr(*str);
        // Get all symbol line
        for(uint32_t i = 0u; i < bytes_per_line; i++)
        {
          b |= char_ptr[skip_bytes + i] << (i*8);
        }
        // Output symbol line
        for(uint32_t w = 0u; w < font_w; w++)
        {
          bool is_set = ((b & 1u) == 1u);
          // Transparent background pixels aren't written
          if(is_set || (transparent == false))
          {
            color_t color = is_set ? txt : bg;
            for(uint32_t i = 0u; i < symbol_scale; i++)
            {
              // Put color in buffer only if visible
              if((x >= 0) && (x < n)) buf[x] = color;
              x++;
            }
          }
          else
          {
            x += symbol_scale;
          }
          b >>= 1;
        }
      }
      str++;
    }
  }
}
#endif

// *****************************************************************************
// ***   Put line in buffer   **************************************************
// *****************************************************************************
#if defined(USE_UPDATE_LEFT_RIGHT)
void String::DrawInBufH(color_t* buf, int32_t n, int32_t column, int32_t start_y)
{
  // Pointer to string
  const char* str = string;

  // Draw only if needed
  if((column >= x_start) && (column <= x_end) && (str != nullptr) && (font_ptr != nullptr))
  {
    // Width of one symbol in pixels
    int32_t char_w = GetFontW() * scale;
    // Column inside the string
    int32_t col = column - x_start;
    // Find symbol, but don't go after the end of string
    for(int32_t i = col / char_w; (i > 0) && (*str != '\0'); i--) str++;
    // Draw only if symbol exist
    if(*str != '\0')
    {
      // Get pointer to character data
      const uint8_t* char_ptr = font_ptr->GetCharGataPtr(*str);
      // Column inside the symbol
      uint32_t cx = (col % char_w) / scale;
      // Bytes per one symbol line
      uint32_t bytes_per_line = GetFontBytePerChar() / GetFontH();
      // Current Y position in buffer
      int32_t y = y_start - start_y;
      // Get symbols lines
      for(uint32_t i = 0u; i < GetFontH(); i++)
      {
        // Find bit of this column in the symbol line
        bool dot = ((char_ptr[i * bytes_per_line + cx / 8u] >> (cx % 8u)) & 1u) != 0u;
        for(uint8_t k = 0u; k < scale; k++)
        {
          // Put color in buffer only if visible
          if((y >= 0) && (y < n))
          {
            if(dot)
            {
              buf[y] = txt_color;
            }
            else if(transpatent_bg == false)
            {
              buf[y] = bg_color;
            }
            else
            {
              // Empty statement
            }
          }
          y++;
        }
      }
    }
  }
}
#endif

// *****************************************************************************
// ***   Private:  SetString   *************************************************
// *****************************************************************************
void String::SetString(char* buf, uint32_t len, const char* format, va_list& arglist)
{
  if((buf != nullptr) && (len != 0u))
  {
    // Invalidate area for old string(needed if old string longer than new)
    InvalidateObjArea();
    // Create string
    vsnprintf(buf, len, format, arglist);
    // Set new pointer to string
    string = buf;
    // Set length to use PrintString() function later
    length = len;
    // Recalculate size based on string length, font and scale
    RecalculateSize();
    // Invalidate area for new string(needed if new string longer than old)
    InvalidateObjArea();
  }
}

// *****************************************************************************
// ***   Private: RecalculateSize   ********************************************
// *****************************************************************************
void String::RecalculateSize()
{
  width = GetFontW() * ((string == nullptr) ? 0 : strlen(string)) * scale;
  height = GetFontH() * scale;
  x_end = x_start + width - 1;
  y_end = y_start + height - 1;
}
