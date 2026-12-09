#include "fqa.h"

#include "debug_i2cip.h"

// Has wire N been wires[N].begin() yet?
bool wiresBegun[I2CIP_NUM_WIRES] = { false };

i2cip_fqa_t I2CIP::createFQA(uint8_t wire, uint8_t mux, uint8_t bus, uint8_t addr) {
  if (( wire <= I2CIP_FQA_I2CBUS_MAX && wire < I2CIP_NUM_WIRES ) &&
      ( mux  <= I2CIP_FQA_MODULE_MAX ) &&
      ( bus  <= I2CIP_FQA_MUXBUS_MAX ) &&
      ( addr <= I2CIP_FQA_DEVADR_MAX )
  ) {
    return I2CIP_FQA_CREATE(wire, mux, bus, addr);
  }
  return (i2cip_fqa_t)(~0);
}

bool I2CIP::beginWire(uint8_t wire) {
  if(wire > I2CIP_FQA_I2CBUS_MAX || wire >= I2CIP_NUM_WIRES) return false;

  #ifndef I2CIP_BEGIN_WIRE_EVERY_TIME
    if(!wiresBegun[wire]) {
  #endif
  bool r = wires[wire]->begin();

  #ifdef I2CIP_FASTMODE
    if (r) wires[wire]->setClock(400000); // Set to 400kHz for fast mode
  #endif

  wiresBegun[wire] = r;
  #ifdef I2CIP_DEBUG_SERIAL
    if(r) {
      String m = _F("I2C WIRE ");
      m += String(wire);
      m += _F(" BEGIN");
      #ifdef I2CIP_DEBUG_USE_BP
        BP_JSON(m);
      #else
        I2CIP_DEBUG_SERIAL.println(m);
      #endif
    }
  #endif
  #ifndef I2CIP_BEGIN_WIRE_EVERY_TIME
    }
    return wiresBegun[wire];
  #else
    return r;
  #endif
}

String I2CIP::fqaToString(const i2cip_fqa_t& fqa) {
  String s = F("I2C[");
  s += String(I2CIP_FQA_SEG_I2CBUS(fqa), HEX);
  s += F("]:");
  if(I2CIP_FQA_SEG_MODULE(fqa) == I2CIP_MUX_NUM_FAKE || I2CIP_FQA_SEG_MUXBUS(fqa) == I2CIP_MUX_BUS_FAKE) {
    // s += F(" NOMUX ");
  } else {
    // s += F(" Subnet ");
    s += String(I2CIP_FQA_SEG_MODULE(fqa), HEX);
    s += ':';
    s += String(I2CIP_FQA_SEG_MUXBUS(fqa), HEX);
    s += ':';
  }
  s += F("0x");
  if(I2CIP_FQA_SEG_DEVADR(fqa) < 0x10) s += '0';
  s += String(I2CIP_FQA_SEG_DEVADR(fqa) & 0x7F, HEX);
  return s;
}