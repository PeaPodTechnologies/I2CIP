#include "mux.h"

#include "debug_i2cip.h"

// #define I2CIP_DEBUG_SERIAL Serial // just this once
#ifndef DEBUG_DELAY
#define DEBUG_DELAY() {delayMicroseconds(2);}
#endif

// It's ok to have this globally bc it's a microcontroller
bool _busses_reset = false;
I2CIP::i2cip_errorlevel_t resetBusses(uint8_t wire) {
  I2CIP::i2cip_errorlevel_t errlev = I2CIP::I2CIP_ERR_NONE;
  for(uint8_t m = 0; m < I2CIP_MUX_COUNT; m++) {
    I2CIP::i2cip_errorlevel_t err = I2CIP::MUX::resetBus(wire, m);
    if(err > errlev) { errlev = err; } 
  }
  _busses_reset = true;
  // return errlev;
  return I2CIP::I2CIP_ERR_NONE; // We don't really care about the result
}

#ifdef I2CIP_MUX_BUS_FAKE
#define FAKEBUS_BREAK(fqa) { if(I2CIP_FQA_SEG_MUXBUS(fqa) == I2CIP_MUX_BUS_FAKE) { return resetBusses(I2CIP_FQA_SEG_I2CBUS(fqa)); } }
#endif

#ifdef I2CIP_MUX_NUM_FAKE
#define FAKEMUX_BREAK(fqa) { if(I2CIP_FQA_SEG_MODULE(fqa) == I2CIP_MUX_NUM_FAKE) { resetBusses(I2CIP_FQA_SEG_I2CBUS(fqa)); } }
#endif

namespace I2CIP {

  namespace MUX {
    bool pingMUX(const uint8_t& wire, const uint8_t& m) {
      if(wire > I2CIP_NUM_WIRES) return false;
      if(m > I2CIP_MUX_COUNT) return false;
      beginWire(wire);

      if(m == I2CIP_MUX_NUM_FAKE) { resetBusses(wire); return false; } // TODO: Bus reset required here?

      #ifdef I2CIP_DEBUG_SERIAL
        String msg = _F("WIRE ");
        msg += String(wire);
        msg += _F(" MUX ");
        msg += String(m);
        msg += _F(" PING");
      #endif
      wires[wire]->beginTransmission(I2CIP_MODULE_TO_MUXADDR(m));
      // return (wires[wire]->endTransmission() == 0);
      bool r = (wires[wire]->endTransmission(true) == 0);
      #ifdef I2CIP_DEBUG_SERIAL
        if(r) {
          msg += _F(" PASS");
          #ifndef I2CIP_DEBUG_USE_BP
            I2CIP_DEBUG_SERIAL.println(msg);
          #endif
        } else {
          msg += _F(" FAIL");
          #ifndef I2CIP_DEBUG_USE_BP
            I2CIP_DEBUG_SERIAL_WARNING.println(msg);
          #endif
        }
        #ifdef I2CIP_DEBUG_USE_BP
          BP_JSON(msg);
        #endif
      #endif
      return r;
    }

    bool pingMUX(const i2cip_fqa_t& fqa) {
      #ifdef I2CIP_MUX_BUS_FAKE
        FAKEBUS_BREAK(fqa);
      #endif
      #ifdef I2CIP_MUX_NUM_FAKE
        FAKEMUX_BREAK(fqa);
      #endif
      return pingMUX(I2CIP_FQA_SEG_I2CBUS(fqa), I2CIP_FQA_SEG_MODULE(fqa));
    }
    
    i2cip_errorlevel_t setBus(const i2cip_fqa_t& fqa) { return setBus(I2CIP_FQA_SEG_I2CBUS(fqa), I2CIP_FQA_SEG_MODULE(fqa), I2CIP_FQA_SEG_MUXBUS(fqa)); }
    
    i2cip_errorlevel_t setBus(const uint8_t& wire, const uint8_t& m, const uint8_t& bus) {
      // Note: no need to ping MUX, we'll see in real time what the result is
      beginWire(wire);

      _busses_reset = false;

      i2cip_fqa_t nofqa = createFQA(wire, m, bus, 0x00);

      #ifdef I2CIP_MUX_BUS_FAKE
        FAKEBUS_BREAK(nofqa);
      #endif

      #ifdef I2CIP_MUX_NUM_FAKE
        FAKEMUX_BREAK(nofqa);
      #endif

      #ifdef I2CIP_DEBUG_SERIAL
        String msg = _F("WIRE ");
        msg += String(wire);
        msg += _F(" MUX ");
        msg += String(m);
        msg += _F(" SET BUS ");
        msg += String(bus);
      #endif

      // Was the bus switched successfully?
      bool success = true;

      // Begin transmission
      I2CIP_WIRES(wire)->beginTransmission(I2CIP_MODULE_TO_MUXADDR(m));

      // Write the bus switch instruction
      uint8_t instruction = I2CIP_MUX_BUS_TO_INSTR(bus);
      if (I2CIP_WIRES(wire)->write(&instruction, 1) != 1) {
        success = false;

        #ifdef I2CIP_DEBUG_SERIAL
          msg += _F(" FAIL");
        #endif
      }

      // End transmission
      if (I2CIP_WIRES(wire)->endTransmission(true) != 0) {
        #ifdef I2CIP_DEBUG_SERIAL
          msg += _F(" EIO");
          #ifdef I2CIP_DEBUG_USE_BP
            BP_JSON(msg);
          #else
            I2CIP_DEBUG_SERIAL_WARNING.println(msg);
          #endif
        #endif
        return I2CIP_ERR_HARD;
      }

      #ifdef I2CIP_DEBUG_SERIAL
        if(success) msg += _F(" PASS");
        #ifdef I2CIP_DEBUG_USE_BP
          BP_JSON(msg);
        #else
          if(success) {
            I2CIP_DEBUG_SERIAL.println(msg);
          } else {
            I2CIP_DEBUG_SERIAL_WARNING.println(msg);
          }
        #endif
      #endif

      return (success ? I2CIP_ERR_NONE : I2CIP_ERR_SOFT);
    }

    i2cip_errorlevel_t resetBus(const i2cip_fqa_t& fqa) { 
      #ifdef I2CIP_MUX_BUS_FAKE
        FAKEBUS_BREAK(fqa);
      #endif
      return resetBus(I2CIP_FQA_SEG_I2CBUS(fqa), I2CIP_FQA_SEG_MODULE(fqa));
    }
    
    i2cip_errorlevel_t resetBus(const uint8_t& wire, const uint8_t& m) {
      // Note: no need to ping MUX, we'll see in real time what the result is
      beginWire(wire);

      // if(I2CIP_FQA_SEG_MUXBUS(fqa) == I2CIP_MUX_BUS_MAX) {
      //   // Fell for the ol fake bus cantrip
      //   #ifdef I2CIP_DEBUG_SERIAL
      //     DEBUG_DELAY();
      //     I2CIP_DEBUG_SERIAL.println(F("FAKE BUS NOP! This device exists independent of any MUX, directly on the I2C bus."));
      //     DEBUG_DELAY();
      //   #endif
      //   return I2CIP_ERR_NONE;
      // }

      i2cip_fqa_t nofqa = createFQA(wire, m, I2CIP_MUX_BUS_DEFAULT, 0x00);

      #ifdef I2CIP_MUX_NUM_FAKE
        if(m == I2CIP_MUX_NUM_FAKE) {
          return I2CIP_ERR_NONE;
        }
      #endif

      #ifdef I2CIP_DEBUG_SERIAL
        String msg = _F("WIRE ");
        msg += String(wire);
        msg += _F(" MUX ");
        msg += String(m, HEX);
        msg += _F(" RESET");
      #endif

      // Begin transmission
      I2CIP_WIRES(wire)->beginTransmission(I2CIP_MODULE_TO_MUXADDR(m));

      bool success = true;
      // Write the "inactive" bus switch instruction
      const uint8_t instruction = I2CIP_MUX_INSTR_RST;
      if (I2CIP_WIRES(wire)->write(&instruction, 1) != 1) {
        #ifdef I2CIP_DEBUG_SERIAL
          msg += _F(" FAIL");
        #endif
        success = false;
      }

      // End transmission
      if (I2CIP_WIRES(wire)->endTransmission(true) != 0) {
        #ifdef I2CIP_DEBUG_SERIAL
          msg += _F(" EIO");
          #ifdef I2CIP_DEBUG_USE_BP
            BP_JSON(msg);
          #else
            I2CIP_DEBUG_SERIAL_WARNING.println(msg);
          #endif
        #endif
        return I2CIP_ERR_HARD;
      }

      #ifdef I2CIP_DEBUG_SERIAL
        if(success) msg += _F(" PASS");
        #ifdef I2CIP_DEBUG_USE_BP
          BP_JSON(msg);
        #else
          if(success) {
            I2CIP_DEBUG_SERIAL.println(msg);
          } else {
            I2CIP_DEBUG_SERIAL_WARNING.println(msg);
          }
        #endif
      #endif

      return (success ? I2CIP_ERR_NONE : I2CIP_ERR_SOFT);
    }
  };
};