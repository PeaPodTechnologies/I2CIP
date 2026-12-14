#include <Arduino.h>

#include <DebugJson.h>

#define I2CIP_DEBUG_SERIAL DebugJsonBreakpoints // Uncomment to enable debug

#ifdef I2CIP_DEBUG_SERIAL
  #define I2CIP_DEBUG_SERIAL_WARNING DebugJsonWarning
  #define I2CIP_DEBUG_SERIAL_ERROR DebugJsonError
#endif

// #define I2CIP_DEBUG_USE_BP 1 // Uncomment to enable breakpoints (file path, line number) in debug output

// #define DEBUG_DISABLE_FSTRINGS 1 // Uncomment to use regular strings instead of F() macro

#ifdef DEBUG_DISABLE_FSTRINGS
#if DEBUG_DISABLE_FSTRINGS == 1
#define _F(x) x
#endif
#endif
#ifndef _F
  #define _F(x) F(x)
#endif