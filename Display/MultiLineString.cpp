// *****************************************************************************
// @file MultiLineString.cpp
// @author Nicolai Shlapunov
//
// @details DevCore: MultiLineString Visual Object Class, implementation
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
#include "MultiLineString.h"

#include <cstring> // for strlen()
#include <cstring>
#include <stdarg.h>
#include <stdio.h>

// *****************************************************************************
// ***   Constructor   *********************************************************
// *****************************************************************************
MultiLineString::MultiLineString(const char* str, int32_t x, int32_t y, color_t tc, Font& font)
{
  SetParams(str, x, y, tc, font);
}

// *****************************************************************************
// ***   Constructor   *********************************************************
// *****************************************************************************
MultiLineString::MultiLineString(const char* str, int32_t x, int32_t y, color_t tc, color_t bgc, Font& font)
{
  SetParams(str, x, y, tc, bgc, font);
}

// *****************************************************************************
// ***   SetParams   ***********************************************************
// *****************************************************************************
void MultiLineString::SetParams(const char* str, int32_t x, int32_t y, color_t tc, Font& font)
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
  line_height = font.GetCharH() * scale + spacing;
  width = font.GetCharW() * GetLongestLineLength(str) * scale;
  height = (line_height * GetStringCount(str)) - spacing;
  x_end = x + width - 1;
  y_end = y + height - 1;
  // Clear current line to set new pointer inside draw function.
  str_line = -1;
  // Invalidate area for new string(needed if new string longer than old)
  InvalidateObjArea();
  // Unlock object after changes
  UnlockVisObject();
}

// *****************************************************************************
// ***   SetParams   ***********************************************************
// *****************************************************************************
void MultiLineString::SetParams(const char* str, int32_t x, int32_t y, color_t tc, color_t bgc, Font& font)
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
  line_height = font.GetCharH() * scale + spacing;
  width = font.GetCharW() * GetLongestLineLength(str) * scale;
  height = (line_height * GetStringCount(str)) - spacing;
  x_end = x + width - 1;
  y_end = y + height - 1;
  // Clear current line to set new pointer inside draw function.
  str_line = -1;
  // Invalidate area for new string(needed if new string longer than old)
  InvalidateObjArea();
  // Unlock object after changes
  UnlockVisObject();
}

// *****************************************************************************
// ***   SetColor   ************************************************************
// *****************************************************************************
void MultiLineString::SetColor(color_t tc, color_t bgc, bool is_trnsp)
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
void MultiLineString::SetFont(Font& font)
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
    line_height = font.GetCharH() * scale + spacing;
    width = font.GetCharW() * GetLongestLineLength(string) * scale;
    height = (line_height * GetStringCount(string)) - spacing;
    x_end = x_start + width - 1;
    y_end = y_start + height - 1;
    // Invalidate area for new string(needed if new string font bigger than old one)
    InvalidateObjArea();
    // Unlock object after changes
    UnlockVisObject();
  }
}

// *****************************************************************************
// ***   SetParams   ***********************************************************
// *****************************************************************************
void MultiLineString::SetScale(uint8_t s)
{
  // Scale have to be positive number
  if((s != scale) && (s > 0u))
  {
    // Lock object for changes
    LockVisObject();
    // Invalidate area for old string(needed if old string scale bigger than new one)
    InvalidateObjArea();
    // Do changes
    scale = s;
    line_height = GetFontH() * scale + spacing;
    width = GetFontW() * GetLongestLineLength(string) * scale;
    height = (line_height * GetStringCount(string)) - spacing;
    x_end = x_start + width - 1;
    y_end = y_start + height - 1;
    // Invalidate area for new string(needed if new string scale bigger than old one)
    InvalidateObjArea();
    // Unlock object after changes
    UnlockVisObject();
  }
}

// *****************************************************************************
// ***   SetParams   ***********************************************************
// *****************************************************************************
void MultiLineString::SetSpacing(uint8_t s)
{
  if(s != spacing)
  {
    // Lock object for changes
    LockVisObject();
    // Invalidate area for old string(needed if old string scale bigger than new one)
    InvalidateObjArea();
    // Do changes
    spacing = s;
    line_height = GetFontH() * scale + spacing;
    height = (line_height * GetStringCount(string)) - spacing;
    y_end = y_start + height - 1;
    // Invalidate area for new string(needed if new string scale bigger than old one)
    InvalidateObjArea();
    // Unlock object after changes
    UnlockVisObject();
  }
}

// *****************************************************************************
// ***   SetString   ***********************************************************
// *****************************************************************************
void MultiLineString::SetString(const char* str, bool force)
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
    // Clear current line to set new pointer inside draw function.
    str_line = -1;
    // Recalculate line height
    line_height = scale * GetFontH() + spacing;
    // Recalculate width
    width = GetFontW() * GetLongestLineLength(string) * scale;
    // Recalculate height. Spacing exist between lines only, so there one less spacing than lines.
    height = (line_height * GetStringCount(string)) - spacing;
    // Recalculate y_end
    y_end = y_start + height - 1;
    // Update string X end coordinate
    x_end = x_start + width - 1;
    // Invalidate area for new string(needed if new string longer than old)
    InvalidateObjArea();
  }
  // Unlock object after changes
  UnlockVisObject();
}

// *****************************************************************************
// ***   SetString   ***********************************************************
// *****************************************************************************
void MultiLineString::SetString(char* buf, uint32_t len, const char* format, ...)
{
  // Lock object for changes
  LockVisObject();
  // Invalidate area for old string(needed if old string longer than new)
  InvalidateObjArea();
  // Argument list
  va_list arglist;
  // Create string
  va_start(arglist, format);
  vsnprintf(buf, len, format, arglist);
  va_end(arglist);
  // Set new pointer to string
  string = buf;
  // Clear current line to set new pointer inside draw function.
  str_line = -1;
  // Recalculate line height
  line_height = scale * GetFontH() + spacing;
  // Recalculate width
  width = GetFontW() * GetLongestLineLength(string) * scale;
  // Recalculate height. Spacing exist between lines only, so there one less spacing than lines.
  height = (line_height * GetStringCount(string)) - spacing;
  // Recalculate y_end
  y_end = y_start + height - 1;
  // Calculate new x_end
  x_end = x_start + width - 1;
  // Invalidate area for new string(needed if new string longer than old)
  InvalidateObjArea();
  // Unlock object after changes
  UnlockVisObject();
}

// *****************************************************************************
// ***   Public: SetAlignment   ************************************************
// *****************************************************************************
void MultiLineString::SetAlignment(alignment_t a)
{
  // If align changed
  if(a != alignment)
  {
    // Update align
    alignment = a;
    // Invalidate area for update
    InvalidateObjArea();
  }
}

// *****************************************************************************
// ***   Put line in buffer   **************************************************
// *****************************************************************************
#if defined(USE_UPDATE_TOP_BOTTOM)
void MultiLineString::DrawInBufW(color_t* buf, int32_t n, int32_t line, int32_t start_x)
{
  // Draw only if needed
  if((line >= y_start) && (line <= y_end) && (string != nullptr) && (font_ptr != nullptr))
  {
    int32_t txt_line = ((line - y_start)) / line_height;
    // Current symbol X position
    int32_t x = x_start - start_x;
    // Calculate font line to figure out spacing
    uint32_t font_line = ((line - y_start - line_height * txt_line) / scale);
    // Font parameters: read once
    const uint32_t font_h = font_ptr->GetCharH();
    const uint32_t bytes_per_char = font_ptr->GetBytesPerChar();
    // Number of bytes need skipped for draw line
    uint32_t skip_bytes = font_line * bytes_per_char / font_h;
    // Pointer to string. Will increment for get characters.
    const char* str = str_ptr;

    // Optimization: instead do it all the time, we done it once per text line.
    if(txt_line != str_line)
    {
      // Store current line
      str_line = txt_line;
      // Set pointer to the beginning of text
      str = string;
      // Find line
      while(txt_line && (*str != '\0'))
      {
        if(*str == '\n')
        {
          txt_line--;
        }
        str++;
      }
      // Store line pointer
      str_ptr = str;
      // Find string length
      str_len = GetStringLength(str);
    }

    // Calculate alignment
    if(alignment == CENTER)
    {
      int32_t len = str_len * GetFontW() * scale;
      x += (width - len) / 2;
    }
    else if(alignment == RIGHT)
    {
      int32_t len = str_len * GetFontW() * scale;
      x += width - len;
    }
    else
    {
      ; // Do nothing
    }

    // Background fills whole object: every line of it, spacing rows too,
    // and full object width, not only the text
    if(transpatent_bg == false)
    {
      int32_t from = x_start - start_x;
      int32_t to = x_end - start_x;
      if(from < 0) from = 0;
      if(to >= n) to = n - 1;
      for(int32_t i = from; i <= to; i++) buf[i] = bg_color;
    }

    // Spacing rows have no symbol data
    if(font_line < font_h)
    {
      // Font parameters and color: read once, not for every pixel
      const uint32_t font_w = font_ptr->GetCharW();
      const uint32_t bytes_per_line = bytes_per_char / font_h;
      const uint32_t symbol_scale = scale;
      const int32_t symbol_w = font_w * symbol_scale;
      const color_t txt = txt_color;
      // While we have symbols and they are in the buffer
      while((*str != '\0') && (*str != '\n') && (x < n))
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
            // Background is already there, so only set pixels are written
            if((b & 1u) == 1u)
            {
              for(uint32_t i = 0u; i < symbol_scale; i++)
              {
                // Put color in buffer only if visible
                if((x >= 0) && (x < n)) buf[x] = txt;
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
}
#endif

// *****************************************************************************
// ***   Put line in buffer   **************************************************
// *****************************************************************************
#if defined(USE_UPDATE_LEFT_RIGHT)
void MultiLineString::DrawInBufH(color_t* buf, int32_t n, int32_t column, int32_t start_y)
{
  // Draw only if needed
  if((column >= x_start) && (column <= x_end) && (string != nullptr) && (font_ptr != nullptr))
  {
    // Background fills whole object: every line of it, spacing rows too,
    // and full object width, not only the text
    if(transpatent_bg == false)
    {
      int32_t from = y_start - start_y;
      int32_t to = y_end - start_y;
      if(from < 0) from = 0;
      if(to >= n) to = n - 1;
      for(int32_t i = from; i <= to; i++) buf[i] = bg_color;
    }
    // Width of one symbol in pixels
    int32_t char_w = GetFontW() * scale;
    // Bytes per one symbol line
    uint32_t bytes_per_line = GetFontBytePerChar() / GetFontH();
    // Pointer to the current text line. This function doesn't use the line
    // cache of DrawInBufW(): text lines are walked for each column.
    const char* str = string;
    // Y position of the current text line in buffer
    int32_t line_y = y_start - start_y;
    // For each text line
    while(true)
    {
      // Text line length in symbols
      int32_t len = GetStringLength(str);
      // Column inside the text line: the same alignment as in DrawInBufW()
      int32_t col = column - x_start;
      if(alignment == CENTER)
      {
        col -= (width - len * char_w) / 2;
      }
      else if(alignment == RIGHT)
      {
        col -= width - len * char_w;
      }
      else
      {
        ; // Do nothing
      }
      // Draw only if this column has a symbol of this line
      if((col >= 0) && (col < len * char_w))
      {
        // Get pointer to character data
        const uint8_t* char_ptr = font_ptr->GetCharGataPtr(str[col / char_w]);
        // Column inside the symbol
        uint32_t cx = (col % char_w) / scale;
        // Current Y position in buffer
        int32_t y = line_y;
        // Get symbols lines
        for(uint32_t i = 0u; i < GetFontH(); i++)
        {
          // Find bit of this column in the symbol line
          bool dot = ((char_ptr[i * bytes_per_line + cx / 8u] >> (cx % 8u)) & 1u) != 0u;
          for(uint8_t k = 0u; k < scale; k++)
          {
            // Put color in buffer only if visible
            if(dot && (y >= 0) && (y < n)) buf[y] = txt_color;
            y++;
          }
        }
      }
      // Go to the next text line, if any
      str += len;
      if(*str == '\0') break;
      str++;
      line_y += line_height;
    }
  }
}
#endif

// *****************************************************************************
// ***   Private: GetStringCount   *********************************************
// *****************************************************************************
uint32_t MultiLineString::GetStringCount(const char* str)
{
  uint32_t cnt = 1u;

  if(str != nullptr)
  {
    while((*str != '\0'))
    {
      if(*str == '\n') cnt++;
      str++;
    }
  }

  return cnt;
}

// *****************************************************************************
// ***   Private: GetStringLength   ********************************************
// *****************************************************************************
uint32_t MultiLineString::GetStringLength(const char* str)
{
  uint32_t cnt = 0u;

  if(str != nullptr)
  {
    while((str[cnt] != '\0') && (str[cnt] != '\n'))
    {
      cnt++;
    }
  }

  return cnt;
}

// *****************************************************************************
// ***   Private: GetLongestLineLength   ***************************************
// *****************************************************************************
uint32_t MultiLineString::GetLongestLineLength(const char* str)
{
  uint32_t cnt = 0u;

  if(str != nullptr)
  {
    while(*str != '\0')
    {
      while(*str == '\n') str++;
      uint32_t len = GetStringLength(str);
      if(len > cnt) cnt = len;
      str += len;
    }
  }

  return cnt;
}
