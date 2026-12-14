#include "device.h"

#include "debug_i2cip.h"

using namespace I2CIP;

// Globals
i2cip_args_io_t I2CIP::_i2cip_args_io_default = { true, nullptr, nullptr, nullptr };

void I2CIP::printDeviceOperationMessage(const Device* device, const i2cip_errorlevel_t& errlev, unsigned long delta, const char* inputMessage, const char* outputMessage, Print& out) {
  if(device == nullptr) return;

  String m = _F("DEVICE OPERATION ");
  m += fqaToString(device->getFQA());
  m += " '"; m += device->getID(); m += "' ";
  switch(errlev){
    case I2CIP_ERR_NONE: m += "PASS"; break;
    case I2CIP_ERR_SOFT: m += "EINVAL"; break;
    case I2CIP_ERR_HARD: m += "EIO"; break;
    default: m += "ERR???"; break;
  }
  m += ' '; m += String(delta / 1000.0, 3); m += "s";
  JsonDocument json;
  if(inputMessage != nullptr) {
    m += " INPGET ";
    m += inputMessage;
    if(errlev == I2CIP_ERR_NONE && device->getInput() != nullptr && device->getInput()->cacheToString() != nullptr) {
      JsonDocument inputJson;
      DeserializationError err = deserializeJson(inputJson, device->getInput()->cacheToString());
      if(!err) json["data"] = inputJson.as<JsonObject>();
    }
  }
  if(outputMessage != nullptr) {
    m += " OUTSET ";
    m += outputMessage;
  }
  json["msg"] = m;
  json["fqa"] = device->getFQA();
  json["id"] = device->getID();
  json["errlev"] = errlev;
  json["delta"] = delta;
  json["type"] = DebugJson::parseType(DebugJson::DEBUG_INFO);
  json["timestamp"] = millis();
  DebugJson::jsonPrintln(json, out);
}

void I2CIP::printDeviceOperationMessage(const i2cip_fqa_t& fqa, const i2cip_id_t& id, const i2cip_errorlevel_t& errlev, unsigned long delta, const char* inputMessage, const char* outputMessage, Print& out) {
  String m = _F("DEVICE OPERATION ");
  m += fqaToString(fqa);
  m += " '"; m += id; m += "' ";
  switch(errlev){
    case I2CIP_ERR_NONE: m += "PASS"; break;
    case I2CIP_ERR_SOFT: m += "EINVAL"; break;
    case I2CIP_ERR_HARD: m += "EIO"; break;
    default: m += "ERR???"; break;
  }
  m += ' '; m += String(delta / 1000.0, 3); m += "s";
  JsonDocument json;
  if(inputMessage != nullptr) {
    m += " INPGET ";
    m += inputMessage;
  }
  if(outputMessage != nullptr) {
    m += " OUTSET ";
    m += outputMessage;
  }
  json["msg"] = m;
  json["fqa"] = fqa;
  json["id"] = id;
  json["errlev"] = errlev;
  json["delta"] = delta;
  json["type"] = DebugJson::parseType(DebugJson::DEBUG_INFO);
  json["timestamp"] = millis();
  DebugJson::jsonPrintln(json, out);
}

i2cip_errorlevel_t Device::requestFromRegister(const i2cip_fqa_t& fqa, size_t& len, const uint8_t& reg, bool sendStop) {
  // send internal address; this mode allows sending a repeated start to access
  // some devices' internal registers. This function is executed by the hardware
  // TWI module on other processors (for example Due's TWI_IADR and TWI_MMR registers)

  if(len < 0) return I2CIP_ERR_SOFT;

  I2CIP_FQA_TO_WIRE(fqa)->beginTransmission(I2CIP_FQA_SEG_DEVADR(fqa));

  // write internal register address - most significant byte first
  if(I2CIP_FQA_TO_WIRE(fqa)->write(reg) != 1) return I2CIP_ERR_SOFT;
  
  if(I2CIP_FQA_TO_WIRE(fqa)->endTransmission(sendStop) != 0) return I2CIP_ERR_HARD;

  if(sendStop) delayMicroseconds(10); // delay for some devices (one frame at standard 100kHz)

  uint8_t r = I2CIP_FQA_TO_WIRE(fqa)->requestFrom(I2CIP_FQA_SEG_DEVADR(fqa), (uint8_t)len, sendStop ? (uint8_t)1 : (uint8_t)0);

  if(r == 0) return I2CIP_ERR_HARD;
  if(r != len) { len = r; return I2CIP_ERR_SOFT; }
  return I2CIP_ERR_NONE;
}

i2cip_errorlevel_t Device::requestFromRegister(const i2cip_fqa_t& fqa, size_t& len, const uint16_t& reg, bool sendStop) {
  // send internal address; this mode allows sending a repeated start to access
  // some devices' internal registers. This function is executed by the hardware
  // TWI module on other processors (for example Due's TWI_IADR and TWI_MMR registers)

  if(len < 0) return I2CIP_ERR_SOFT;

  I2CIP_FQA_TO_WIRE(fqa)->beginTransmission(I2CIP_FQA_SEG_DEVADR(fqa));

  // write internal register address - most significant byte first
  uint8_t b[2] = {(uint8_t)((reg >> 8) & 0xFF), (uint8_t)(reg & 0xFF)};
  if(I2CIP_FQA_TO_WIRE(fqa)->write(b, 2) != 2) return I2CIP_ERR_SOFT;
  
  if(I2CIP_FQA_TO_WIRE(fqa)->endTransmission(sendStop) != 0) return I2CIP_ERR_HARD;

  if(sendStop) delayMicroseconds(10); // delay for some devices (one frame at standard 100kHz)

  // return I2CIP_FQA_TO_WIRE(fqa)->requestFrom(I2CIP_FQA_SEG_DEVADR(fqa), (uint8_t)len, sendStop ? (uint8_t)1 : (uint8_t)0);
  uint8_t r = I2CIP_FQA_TO_WIRE(fqa)->requestFrom(I2CIP_FQA_SEG_DEVADR(fqa), (uint8_t)len, sendStop ? (uint8_t)1 : (uint8_t)0);

  if(r == 0) return I2CIP_ERR_HARD;
  if(r != len) { len = r; return I2CIP_ERR_SOFT; }
  return I2CIP_ERR_NONE;
}

// CONSTRUCTORs AND PROPERTY GETTERS/SETTERS

Device::Device(i2cip_fqa_t fqa, i2cip_id_t id, unsigned int timeout) : fqa(fqa), id(id), timeout(timeout) { }

Device::~Device() { 
  // #ifdef I2CIP_DEBUG_SERIAL
  //   DEBUG_DELAY();
  //   I2CIP_DEBUG_SERIAL.print(F("~Device\n"));
  //   DEBUG_DELAY();
  // #endif
}

void Device::setInput(InputGetter* input) { this->input = input; }
void Device::setOutput(OutputSetter* output) { this->output = output; }

void Device::removeInput(void) { this->input = nullptr; }
void Device::removeOutput(void) { this->output = nullptr; }

InputGetter* Device::getInput(void) const { return this->input; }
OutputSetter* Device::getOutput(void) const { return this->output; }

const char InputGetter::failptr_get;
const char OutputSetter::failptr_set;

InputGetter::~InputGetter() { 
  // #ifdef I2CIP_DEBUG_SERIAL
  //   DEBUG_DELAY();
  //   I2CIP_DEBUG_SERIAL.print(F("~InputGetter"));
  //   DEBUG_DELAY();
  // #endif
}
OutputSetter::~OutputSetter() {
  // #ifdef I2CIP_DEBUG_SERIAL
  //   DEBUG_DELAY();
  //   I2CIP_DEBUG_SERIAL.print(F("~OutputSetter"));
  //   DEBUG_DELAY();
  // #endif
}

// i2cip_errorlevel_t Device::get(const void* args) { return (this->getInput() == nullptr) ? I2CIP_ERR_SOFT : this->input->get(args); }
// i2cip_errorlevel_t Device::set(const void* value, const void* args) { return (this->output == nullptr) ? I2CIP_ERR_SOFT : this->output->set(value, args); }

bool Device::_begin(bool setbus) { 
  // #ifdef I2CIP_DEBUG_SERIAL
  //   I2CIP_DEBUG_SERIAL.print("BEGIN ");
  // #endif
  this->ready = (this->begin(setbus) == I2CIP_ERR_NONE);
  return this->ready;
}

i2cip_errorlevel_t Device::get(const void* args) { 
  if (this->input == nullptr) { 
    return I2CIP_ERR_SOFT; // TODO: Should this be NOP/NONE? or are you clearly doing something wrong
  } 
  #ifdef I2CIP_DEBUG_SERIAL
  
    String m = _F("DEVICE ");
    m += fqaToString(fqa);
    m += _F(" '");
    m += this->getStaticID();
    m += _F("' GET");
    #ifdef I2CIP_DEBUG_USE_BP
      BP_JSON(m);
    #else
      I2CIP_DEBUG_SERIAL.println(m);
    #endif
  #endif
  if(!this->ready && !this->_begin(true)) { return I2CIP_ERR_SOFT; }
  i2cip_errorlevel_t errlev = (args == nullptr) ? this->input->failGet() : this->input->get(args);
  if(errlev != I2CIP_ERR_NONE) {
    this->ready = false;
    MUX::resetBus(this->fqa); // Attempt; might be lost
  } else {
    errlev = this->pingTimeout();
  }
  return errlev;
}

i2cip_errorlevel_t Device::set(const void* value, const void* args) { 
  if (this->output == nullptr) { 
    return I2CIP_ERR_SOFT; // TODO: Should this be NOP/NONE? or are you clearly doing something wrong
  } 
  #ifdef I2CIP_DEBUG_SERIAL
    String m = _F("DEVICE ");
    m += fqaToString(fqa);
    m += _F(" '");
    m += this->getStaticID();
    m += _F("' SET");
    #ifdef I2CIP_DEBUG_USE_BP
      BP_JSON(m);
    #else
      I2CIP_DEBUG_SERIAL.println(m);
    #endif
  #endif
  if(!this->ready && !this->_begin(true)) { return I2CIP_ERR_SOFT; }
  i2cip_errorlevel_t errlev = (value == nullptr) ? this->output->reset(args) : ((args == nullptr) ? this->output->failSet(value) : this->output->set(value, args));
  if(errlev != I2CIP_ERR_NONE) {
    this->ready = false;
    MUX::resetBus(this->fqa); // Attempt; might be lost
  } else {
    errlev = this->pingTimeout();
  }
  return errlev;
}

const i2cip_fqa_t& Device::getFQA(void) const { return this->fqa; }

// i2cip_id_t Device::getID(void) const { return this->id; }
const i2cip_id_t& Device::getID(void) const { return this->id; }

// STATIC CLASS-MEMBER FUNCTIONS (PRIVATE INTERNAL API)

i2cip_errorlevel_t Device::ping(const i2cip_fqa_t& fqa, bool resetbus, bool setbus) {
  // Switch MUX bus
  i2cip_errorlevel_t errlev;
  if(setbus) {
    errlev = MUX::setBus(fqa);
    I2CIP_ERR_BREAK(errlev);
  }

  // Begin transmission
  #ifdef I2CIP_DEBUG_SERIAL
    String m = _F("DEVICE ");
    m += fqaToString(fqa);
    m += _F(" PING");
  #endif

  I2CIP_FQA_TO_WIRE(fqa)->beginTransmission(I2CIP_FQA_SEG_DEVADR(fqa));

  // End transmission, check state
  if(I2CIP_FQA_TO_WIRE(fqa)->endTransmission(true) != 0) {
    #ifdef I2CIP_DEBUG_SERIAL
      m += _F(" FAIL");
      #ifdef I2CIP_DEBUG_USE_BP
        BP_JSON(m);
      #else
        I2CIP_DEBUG_SERIAL_WARNING.println(m);
      #endif
    #endif
    return I2CIP_ERR_HARD;
  }

  #ifdef I2CIP_DEBUG_SERIAL
    m += _F(" PASS");
    #ifdef I2CIP_DEBUG_USE_BP
      BP_JSON(m);
    #else
      I2CIP_DEBUG_SERIAL.println(m);
    #endif
  #endif
  
  // If we made it this far, no errors occurred.
  return resetbus ? I2CIP_ERR_NONE : MUX::resetBus(fqa);
}

i2cip_errorlevel_t Device::pingTimeout(const i2cip_fqa_t& fqa, bool setbus, bool resetbus, unsigned int timeout) {

  i2cip_errorlevel_t errlev = setbus ? MUX::setBus(fqa) : I2CIP_ERR_NONE;
  I2CIP_ERR_BREAK(errlev);

  // Check if it's actually lost

  #ifdef I2CIP_DEBUG_SERIAL
    String m = _F("DEVICE ");
    m += fqaToString(fqa);
    m += _F(" PING");
  #endif
  
  I2CIP_FQA_TO_WIRE(fqa)->beginTransmission(I2CIP_FQA_SEG_DEVADR(fqa));
  errlev = (I2CIP_FQA_TO_WIRE(fqa)->endTransmission(true) == 0 ? I2CIP_ERR_NONE : I2CIP_ERR_HARD);
  if(errlev == I2CIP_ERR_NONE) {
    #ifdef I2CIP_DEBUG_SERIAL
      m += _F(" PASS");
      #ifdef I2CIP_DEBUG_USE_BP
        BP_JSON(m);
      #else
        I2CIP_DEBUG_SERIAL.println(m);
      #endif
    #endif
    return resetbus ? MUX::resetBus(fqa) : I2CIP_ERR_NONE;
  }
  #ifdef I2CIP_DEBUG_SERIAL
    m += _F(" FAIL");
  #endif

  unsigned long start = millis();
  unsigned long count = 1;

  // Count down until out of time of found
  while (errlev != I2CIP_ERR_NONE) {
    if (millis() - start > timeout) {
      errlev = I2CIP_ERR_HARD;
      break;
    }
    // Delta 0.1ms
    delayMicroseconds(100);

    // Begin transmission
    I2CIP_FQA_TO_WIRE(fqa)->beginTransmission(I2CIP_FQA_SEG_DEVADR(fqa));

    // End transmission, check state
    errlev = (I2CIP_FQA_TO_WIRE(fqa)->endTransmission(true) == 0 ? I2CIP_ERR_NONE : I2CIP_ERR_HARD);

    if (errlev == I2CIP_ERR_NONE) {
      // Default case/quick-break
      break;
    }
  }
  
  // Double check MUX before attempting to switch
  if(errlev == I2CIP_ERR_SOFT && !MUX::pingMUX(fqa)) {
    errlev = I2CIP_ERR_HARD;
  }

  #ifdef I2CIP_DEBUG_SERIAL
    if(errlev == I2CIP_ERR_HARD) {
      m += _F(" TIMED OUT");
    } else if (errlev == I2CIP_ERR_SOFT) {
      m += _F(" TIMED OUT SOFT");
    } else {
      m += _F(" PASS AFTER ");
      m += String(count);
    }
    m += _F(", ");
    m += String(millis()-start);
    m += _F("ms");
    #ifdef I2CIP_DEBUG_USE_BP
      BP_JSON(m);
    #else
      if(errlev == I2CIP_ERR_NONE) {
        I2CIP_DEBUG_SERIAL.println(m);
      } else {
        I2CIP_DEBUG_SERIAL_WARNING.println(m);
      }
    #endif
  #endif

  // Switch MUX bus back
  if (resetbus) {
    if(errlev == I2CIP_ERR_NONE) {
      // Default case
      return MUX::resetBus(fqa);
    } else if(MUX::resetBus(fqa) == I2CIP_ERR_NONE) {
      return errlev;
    } else {
      return I2CIP_ERR_HARD;
    }
  }
  
  return errlev;
}

i2cip_errorlevel_t Device::writeByte(const i2cip_fqa_t& fqa, const uint8_t& value, bool setbus, bool resetbus) {
  i2cip_errorlevel_t errlev;
  if (setbus == true) {
    // Switch MUX bus
    i2cip_errorlevel_t errlev = MUX::setBus(fqa);
    I2CIP_ERR_BREAK(errlev);
  }

  // Was the write performed successfully?
  bool success = true;

  #ifdef I2CIP_DEBUG_SERIAL
    String m = _F("DEVICE ");
    m += fqaToString(fqa);
    m += _F(" WRITE BYTE 0x");
    m += String(value, HEX);
  #endif

  // Begin transmission
  I2CIP_FQA_TO_WIRE(fqa)->beginTransmission(I2CIP_FQA_SEG_DEVADR(fqa));

  // Write the buffer
  if (I2CIP_FQA_TO_WIRE(fqa)->write(value) != 1) {
    success = false;
  }

  // End transmission
  if (I2CIP_FQA_TO_WIRE(fqa)->endTransmission(true) != 0) {
    #ifdef I2CIP_DEBUG_SERIAL
      m += _F(" FAIL");
      #ifdef I2CIP_DEBUG_USE_BP
        BP_JSON(m);
      #else
        I2CIP_DEBUG_SERIAL_WARNING.println(m);
      #endif
    #endif
    return I2CIP_ERR_HARD;
  }
  #ifdef I2CIP_DEBUG_SERIAL
    else if(success) {
      m += _F(" PASS");
      #ifdef I2CIP_DEBUG_USE_BP
        BP_JSON(m);
      #else
        I2CIP_DEBUG_SERIAL.println(m);
      #endif
    }
  #endif

  // Reset MUX bus if `reset` == true
  if (resetbus == true) {
    errlev = MUX::resetBus(fqa);
    I2CIP_ERR_BREAK(errlev);
  }

  return (success ? I2CIP_ERR_NONE : I2CIP_ERR_SOFT);
}

i2cip_errorlevel_t Device::write(const i2cip_fqa_t& fqa, const uint8_t* buffer, size_t len, bool setbus, bool resetbus) {
  i2cip_errorlevel_t errlev = I2CIP_ERR_NONE;
  if (setbus == true) {
    errlev = MUX::setBus(fqa);
    I2CIP_ERR_BREAK(errlev);
  }

  // Was the write performed successfully?
  bool success = true;

  #ifdef I2CIP_DEBUG_SERIAL
    String m = _F("DEVICE ");
    m += fqaToString(fqa);
    m += _F(" WRITE ");
    m += String(len);
    m += _F(" BYTES");
  #endif

  // Begin transmission
  I2CIP_FQA_TO_WIRE(fqa)->beginTransmission(I2CIP_FQA_SEG_DEVADR(fqa));

  // Write the buffer
  size_t sent = I2CIP_FQA_TO_WIRE(fqa)->write(buffer, len);
  if (sent != len) {
    success = false;
    #ifdef I2CIP_DEBUG_SERIAL
      m += _F(" FAIL (");
      m += String(sent);
      m += _F("/");
      m += String(len);
      m += _F(")");
    #endif
  }
  if(sent > len) sent = len;

  // End transmission
  if (I2CIP_FQA_TO_WIRE(fqa)->endTransmission(true) != 0) {
    #ifdef I2CIP_DEBUG_SERIAL
      m += _F(" FAIL NO ACK");
      #ifdef I2CIP_DEBUG_USE_BP
        BP_JSON(m);
      #else
        I2CIP_DEBUG_SERIAL_WARNING.println(m);
      #endif
    #endif
    return I2CIP_ERR_HARD;
  }
  #ifdef I2CIP_DEBUG_SERIAL
    else if (success) {
      m += _F(" PASS");
    }
    m += _F(" TX[");
    m += String(len);
    m += _F("]: ");
    for (size_t i = 0; i < sent; i++) {
      m += _F("0x");
      m += String(buffer[i], HEX);
      if(i < sent - 1) m += ' ';
    }
    #ifdef I2CIP_DEBUG_USE_BP
      BP_JSON(m);
    #else
      if(!success) {
        I2CIP_DEBUG_SERIAL_WARNING.println(m);
      } else {
        I2CIP_DEBUG_SERIAL.println(m);
      }
    #endif
  #endif


  // Reset MUX bus if `reset` == true
  if (resetbus == true) {
    errlev = MUX::resetBus(fqa);
  }

  return ((success || errlev > I2CIP_ERR_NONE) ? errlev : I2CIP_ERR_SOFT);
}

i2cip_errorlevel_t Device::writeRegister(const i2cip_fqa_t& fqa, const uint8_t& reg, const uint8_t& value, bool setbus, bool resetbus) {
  const uint8_t buf[2] = { reg, value };
  return write(fqa, buf, 2, setbus, resetbus);
}

i2cip_errorlevel_t Device::writeRegister(const i2cip_fqa_t& fqa, const uint16_t& reg, const uint8_t& value, bool setbus, bool resetbus) {
  const uint8_t buf[3] = { (uint8_t)(reg >> 8), (uint8_t)(reg & 0xFF), value };
  return write(fqa, buf, 3, setbus, resetbus);
}

i2cip_errorlevel_t Device::writeRegister(const i2cip_fqa_t& fqa, const uint8_t& reg, uint8_t* buffer, size_t len, bool setbus, bool resetbus) {
  if(len < 0) return I2CIP_ERR_SOFT;
  uint8_t buff[len + 1] = { reg };
  for(size_t i = 0; i < len; i++) {
    buff[i + 1] = buffer[i];
  }
  return write(fqa, buff, len + 1, setbus, resetbus);
}

i2cip_errorlevel_t Device::writeRegister(const i2cip_fqa_t& fqa, const uint16_t& reg, uint8_t* buffer, size_t len, bool setbus, bool resetbus) {
  if(len < 0) return I2CIP_ERR_SOFT;
  uint8_t buff[len + 2] = { (uint8_t)(reg >> 8), (uint8_t)(reg & 0xFF) };
  for(size_t i = 0; i < len; i++) {
    buff[i + 2] = buffer[i];
  }
  return write(fqa, buff, len + 2, setbus, resetbus);
}

i2cip_errorlevel_t Device::read(const i2cip_fqa_t& fqa, uint8_t* dest, size_t& len, bool nullterminate, bool resetbus, bool setbus) {
  // Device alive?
  i2cip_errorlevel_t errlev;
  if (setbus) {
    errlev = MUX::setBus(fqa);
    I2CIP_ERR_BREAK(errlev);
  }

  #ifdef I2CIP_DEBUG_SERIAL
    String m = _F("DEVICE ");
    m += fqaToString(fqa);
    m += _F(" READ ");
    m += len;
    m += _F(" BYTES");
  #endif

  // Read in chunks (buffer size limitation)
  size_t pos = 0;
  bool success = true;
  while (pos < len) {
    // Read whichever is greater: number of bytes remaining, or buffer size
    uint8_t read_len = ((len - pos) > I2CIP_MAXBUFFER) ? I2CIP_MAXBUFFER : (len - pos);

    // Don't stop the bus unless we've read everything
    bool read_stop = (pos + read_len >= len);

    // Request bytes; How many have we received?
    size_t recv = I2CIP_FQA_TO_WIRE(fqa)->requestFrom(I2CIP_FQA_SEG_DEVADR(fqa), read_len, (uint8_t)read_stop);
    
    // We didn't get all the bytes we expected
    // if (recv != read_len) {
    //   success = false;
    //   len = pos;
    //   break;
    // }
    if (recv != read_len) {
      success = false;
    }
    if(recv == 0) {
      break;
    }

    delayMicroseconds(100);

    // Read in all the bytes
    for (uint16_t i = 0; i < recv; i++) {
      char c = I2CIP_FQA_TO_WIRE(fqa)->read();
      dest[pos+i] = c;
      if(nullterminate && c == '\0') {
        read_stop = true;
        recv = i; // Trim
        break;
      }
    }
    
    // Advance the index by the amount of bytes read
    pos += recv;
    if(read_stop) {
      len = pos;
      break;
    }
  }

  #ifdef I2CIP_DEBUG_SERIAL
    if(success) {
      m += _F(" PASS");
    }
    m += _F(" RX[");
    m += len;
    m += _F("]");
    for (size_t i = 0; i < len; i++) {
      m += _F(" 0x");
      m += String(dest[i], HEX);
      if (i < len - 1) m += ' ';
    }
    #ifdef I2CIP_DEBUG_USE_BP
      BP_JSON(m);
    #else
      if(!success) {
        I2CIP_DEBUG_SERIAL_WARNING.println(m);
      } else {
        I2CIP_DEBUG_SERIAL.println(m);
      }
    #endif
  #endif

  // Reset MUX bus if `reset` == true
  if (resetbus) {
    errlev = MUX::resetBus(fqa);
    I2CIP_ERR_BREAK(errlev);
  }

  // Did we read all the bytes we hoped to?
  return (success ? I2CIP_ERR_NONE : I2CIP_ERR_SOFT);
}

i2cip_errorlevel_t Device::readByte(const i2cip_fqa_t& fqa, uint8_t& dest, bool resetbus, bool setbus) {
  size_t len = 1;
  i2cip_errorlevel_t errlev = read(fqa, &dest, len, resetbus, setbus);
  return errlev == I2CIP_ERR_NONE ? (len == 2 ? I2CIP_ERR_NONE : I2CIP_ERR_SOFT) : errlev;
}

i2cip_errorlevel_t Device::readWord(const i2cip_fqa_t& fqa, uint16_t& dest, bool resetbus, bool setbus) {
  size_t len = 2;
  uint8_t buff[2];
  i2cip_errorlevel_t errlev = read(fqa, buff, len, resetbus, setbus);
  I2CIP_ERR_BREAK(errlev);
  dest = ((uint16_t)buff[1] << 8) | (uint16_t)buff[0];
  return errlev == I2CIP_ERR_NONE ? (len == 2 ? I2CIP_ERR_NONE : I2CIP_ERR_SOFT) : errlev;
}

i2cip_errorlevel_t Device::readRegisterByte(const i2cip_fqa_t& fqa, const uint8_t& reg, uint8_t& dest, bool resetbus, bool setbus) {
  size_t len = 1;
  i2cip_errorlevel_t errlev = readRegister(fqa, reg, &dest, len, false, resetbus, setbus);
  return errlev == I2CIP_ERR_NONE ? (len == 1 ? I2CIP_ERR_NONE : I2CIP_ERR_SOFT) : errlev;
}

i2cip_errorlevel_t Device::readRegisterByte(const i2cip_fqa_t& fqa, const uint16_t& reg, uint8_t& dest, bool resetbus, bool setbus) {
  size_t len = 1;
  i2cip_errorlevel_t errlev = readRegister(fqa, reg, &dest, len, false, resetbus, setbus);
  return errlev == I2CIP_ERR_NONE ? (len == 1 ? I2CIP_ERR_NONE : I2CIP_ERR_SOFT) : errlev;
}

i2cip_errorlevel_t Device::readRegisterWord(const i2cip_fqa_t& fqa, const uint8_t& reg, uint16_t& dest, bool resetbus, bool setbus) {
  size_t len = 2;
  uint8_t buff[2];
  i2cip_errorlevel_t errlev = readRegister(fqa, reg, buff, len, false, resetbus, setbus);
  I2CIP_ERR_BREAK(errlev);
  dest = ((uint16_t)buff[1] << 8) | (uint16_t)buff[0];
  return errlev == I2CIP_ERR_NONE ? (len == 2 ? I2CIP_ERR_NONE : I2CIP_ERR_SOFT) : errlev;
}

i2cip_errorlevel_t Device::readRegisterWord(const i2cip_fqa_t& fqa, const uint16_t& reg, uint16_t& dest, bool resetbus, bool setbus) {
  size_t len = 2;
  uint8_t buff[2];
  i2cip_errorlevel_t errlev = readRegister(fqa, reg, buff, len, false, resetbus, setbus);
  I2CIP_ERR_BREAK(errlev);
  dest = ((uint16_t)buff[1] << 8) | (uint16_t)buff[0];
  return errlev == I2CIP_ERR_NONE ? (len == 2 ? I2CIP_ERR_NONE : I2CIP_ERR_SOFT) : errlev;
}

i2cip_errorlevel_t Device::readRegister(const i2cip_fqa_t& fqa, const uint8_t& _reg, uint8_t* dest, size_t& len, bool nullterminate, bool resetbus, bool setbus) {
  // Device alive?
  i2cip_errorlevel_t errlev;
  if (setbus) {
    errlev = MUX::setBus(fqa);
    I2CIP_ERR_BREAK(errlev);
  }

  // requestFromRegister handles I2CIP_DEBUG_SERIAL

  // Read in chunks (buffer size limitation)
  size_t pos = 0;
  bool success = true;
  while (pos < len) {
    uint8_t reg = _reg + pos; // If it takes more than 32 bytes, we need to increment the address

    // Read whichever is greater: number of bytes remaining, or buffer size
    uint8_t read_len = ((len - pos) > I2CIP_MAXBUFFER) ? I2CIP_MAXBUFFER : (len - pos);

    // Don't stop the bus unless we've read everything
    bool read_stop = (pos + read_len >= len);

    #ifdef I2CIP_DEBUG_SERIAL
      String m = _F("DEVICE ");
      m += fqaToString(fqa);
      m += _F(" REQUEST ");
      m += len;
      m += _F(" BYTES REG(1) 0x");
      m += String(reg, HEX);
    #endif

    // Request bytes; How many have we received?
    size_t recv = read_len;
    errlev = requestFromRegister(fqa, recv, reg); //, read_stop);
    // size_t recv = I2CIP_FQA_TO_WIRE(fqa)->requestFrom(I2CIP_FQA_SEG_DEVADR(fqa), read_len));
    
    // We didn't get all the bytes we expected
    // if (recv != read_len) {
    //   success = false;
    //   len = pos;
    //   break;
    // }

    if(errlev == I2CIP_ERR_HARD) {
      #ifdef I2CIP_DEBUG_SERIAL
        m += _F(" FAIL");
        #ifdef I2CIP_DEBUG_USE_BP
          BP_JSON(m);
        #else
          I2CIP_DEBUG_SERIAL_WARNING.println(m);
        #endif
      #endif
      return I2CIP_ERR_HARD;
    } // Don't break on a softie, just increment by recv

    #ifdef I2CIP_DEBUG_SERIAL
      if(recv == 0) {
        m += _F(" FAIL");
      } else {
        m += _F(" PASS RX[");
        m += recv;
        m += _F("]");
      }
    #endif

    if (recv != read_len) {
      success = false;
    }
    if(recv == 0) {
      break;
    }

    delayMicroseconds(100);

    // Read in all the bytes
    for (uint8_t i = 0; i < recv; i++) {
      char c = I2CIP_FQA_TO_WIRE(fqa)->read();
      dest[pos+i] = c;

      #ifdef I2CIP_DEBUG_SERIAL
        m += _F("0x");
        m += String((uint8_t)c, HEX);
        m += ' ';
      #endif

      if(nullterminate && c == '\0') {
        read_stop = true;
        recv = i; // Trim
        break;
      }
    }

    #ifdef I2CIP_DEBUG_SERIAL
      #ifdef I2CIP_DEBUG_USE_BP
        BP_JSON(m);
      #else
        if(success) {
          I2CIP_DEBUG_SERIAL.println(m);
        } else {
          I2CIP_DEBUG_SERIAL_WARNING.println(m);
        }
      #endif
    #endif
    
    // Advance the index by the amount of bytes read
    pos += recv;
    if(read_stop) {
      len = pos;
      break;
    }
  }


  // Reset MUX bus if `reset` == true
  if (resetbus) {
    errlev = MUX::resetBus(fqa);
    I2CIP_ERR_BREAK(errlev);
  } else if(!success && !MUX::pingMUX(fqa)) {
    return I2CIP_ERR_HARD;
  }

  // Did we read all the bytes we hoped to?
  return (success ? I2CIP_ERR_NONE : I2CIP_ERR_SOFT);
}

i2cip_errorlevel_t Device::readRegister(const i2cip_fqa_t& fqa, const uint16_t& _reg, uint8_t* dest, size_t& len, bool nullterminate, bool resetbus, bool setbus) {
  // Device alive?
  i2cip_errorlevel_t errlev;
  if (setbus) {
    errlev = MUX::setBus(fqa);
    I2CIP_ERR_BREAK(errlev);
  }

  // requestFromRegister handles I2CIP_DEBUG_SERIAL

  // Read in chunks (buffer size limitation)
  size_t pos = 0;
  bool success = true;
  while (pos < len) {

    uint16_t reg = _reg + pos; // If it takes more than 32 bytes, we need to increment the address
    // Read whichever is greater: number of bytes remaining, or buffer size
    uint8_t read_len = min((int)(len - pos), I2CIP_MAXBUFFER);

    // Don't stop the bus unless we've read everything
    bool read_stop = (pos + read_len >= len);

    // #ifdef I2CIP_DEBUG_SERIAL
    //   DEBUG_DELAY();
    //   I2CIP_DEBUG_SERIAL.print(F("Reading bytes "));
    //   I2CIP_DEBUG_SERIAL.print(pos);
    //   I2CIP_DEBUG_SERIAL.print(F(" - "));
    //   I2CIP_DEBUG_SERIAL.print(pos+read_len);
    //   I2CIP_DEBUG_SERIAL.print(F(": '"));
    //   DEBUG_DELAY();
    // #endif

    #ifdef I2CIP_DEBUG_SERIAL
      String m = _F("DEVICE ");
      m += fqaToString(fqa);
      m += _F(" REQUEST ");
      m += len;
      m += _F(" BYTES REG(2) 0x");
      m += String(reg, HEX);
    #endif

    // Request bytes; How many have we received?
    size_t recv = read_len;
    errlev = requestFromRegister(fqa, recv, reg); //, read_stop);
    // size_t recv = I2CIP_FQA_TO_WIRE(fqa)->requestFrom(I2CIP_FQA_SEG_DEVADR(fqa), read_len, reg, 2, (uint8_t)read_stop);
    
    if(errlev == I2CIP_ERR_HARD) {
      #ifdef I2CIP_DEBUG_SERIAL
        m += _F(" FAIL");
        #ifdef I2CIP_DEBUG_USE_BP
          BP_JSON(m);
        #else
          I2CIP_DEBUG_SERIAL_WARNING.println(m);
        #endif
      #endif
      return I2CIP_ERR_HARD;
    } // Don't break on a softie, just increment by recv

    #ifdef I2CIP_DEBUG_SERIAL
      if(recv == 0) {
        m += _F(" FAIL");
      } else {
        m += _F(" PASS RX[");
        m += recv;
        m += _F("]");
      }
    #endif

    // We didn't get all the bytes we expected
    if (recv != read_len) {
      success = false;
    }

    if(recv == 0) {
      break;
    }

    #ifdef I2CIP_DEBUG_SERIAL
      m += _F(": ");
    #endif

    delayMicroseconds(100);

    // Read in all the bytes received
    for (uint8_t i = 0; i < recv; i++) {
      char c = I2CIP_FQA_TO_WIRE(fqa)->read();
      dest[pos+i] = c;

      #ifdef I2CIP_DEBUG_SERIAL
        m += _F("0x");
        m += String((uint8_t)c, HEX);
        m += ' ';
      #endif

      if(nullterminate && c == '\0') {
        recv = i; // Trim
        read_stop = true;
        break;
      }
    }

    #ifdef I2CIP_DEBUG_SERIAL
      #ifdef I2CIP_DEBUG_USE_BP
        BP_JSON(m);
      #else
        if(success) {
          I2CIP_DEBUG_SERIAL.println(m);
        } else {
          I2CIP_DEBUG_SERIAL_WARNING.println(m);
        }
      #endif
    #endif
    
    // Advance the index by the amount of bytes received
    pos += recv;
    if(read_stop) {
      len = pos;
      break;
    }
  }

  // Reset MUX bus if `reset` == true
  if (resetbus) {
    errlev = MUX::resetBus(fqa);
    I2CIP_ERR_BREAK(errlev);
  } else if(!success && !MUX::pingMUX(fqa)) {
    return I2CIP_ERR_HARD;
  }

  // Did we read all the bytes we hoped to?
  return (success ? I2CIP_ERR_NONE : I2CIP_ERR_SOFT);
}

// NON-STATIC OBJECT-MEMBER FUNCTIONS (PUBLIC EXTERNAL API)

i2cip_errorlevel_t Device::ping(bool resetbus, bool setbus) { i2cip_errorlevel_t errlev = Device::ping(this->fqa, resetbus, setbus); if(errlev == I2CIP_ERR_HARD) { this->unready(); } return errlev; }
i2cip_errorlevel_t Device::pingTimeout(bool setbus, bool resetbus) { i2cip_errorlevel_t errlev = Device::pingTimeout(this->fqa, setbus, resetbus, this->timeout); if(errlev == I2CIP_ERR_HARD) { this->unready(); } return errlev; }
i2cip_errorlevel_t Device::writeByte(const uint8_t& value, bool setbus, bool resetbus) const { return Device::writeByte(this->fqa, value, setbus, resetbus); }
i2cip_errorlevel_t Device::write(const uint8_t* buffer, size_t len, bool setbus, bool resetbus) const { return Device::write(this->fqa, buffer, len, setbus, resetbus); }
i2cip_errorlevel_t Device::writeRegister(const uint8_t& reg, const uint8_t& value, bool setbus, bool resetbus) const { return Device::writeRegister(this->fqa, reg, value, setbus, resetbus); }
i2cip_errorlevel_t Device::writeRegister(const uint16_t& reg, const uint8_t& value, bool setbus, bool resetbus) const { return Device::writeRegister(this->fqa, reg, value, setbus, resetbus); }
i2cip_errorlevel_t Device::writeRegister(const uint8_t& reg, uint8_t* buffer, size_t len, bool setbus, bool resetbus) const { return Device::writeRegister(this->fqa, reg, buffer, len, setbus, resetbus); }
i2cip_errorlevel_t Device::writeRegister(const uint16_t& reg, uint8_t* buffer, size_t len, bool setbus, bool resetbus) const { return Device::writeRegister(this->fqa, reg, buffer, len, setbus, resetbus); }
i2cip_errorlevel_t Device::read(uint8_t* dest, size_t& len, bool nullterminate, bool resetbus, bool setbus) const { return Device::read(this->fqa, dest, len, nullterminate, resetbus, setbus); }
i2cip_errorlevel_t Device::readByte(uint8_t& dest, bool resetbus, bool setbus) const { return Device::readByte(this->fqa, dest, resetbus, setbus); }
i2cip_errorlevel_t Device::readWord(uint16_t& dest, bool resetbus, bool setbus) const { return Device::readWord(this->fqa, dest, resetbus, setbus); }
i2cip_errorlevel_t Device::readRegister(const uint8_t& reg, uint8_t* dest, size_t& len, bool nullterminate, bool resetbus, bool setbus) const { return Device::readRegister(this->fqa, reg, dest, len, nullterminate, resetbus, setbus); }
i2cip_errorlevel_t Device::readRegister(const uint16_t& reg, uint8_t* dest, size_t& len, bool nullterminate, bool resetbus, bool setbus) const { return Device::readRegister(this->fqa, reg, dest, len, nullterminate, resetbus, setbus); }
i2cip_errorlevel_t Device::readRegisterByte(const uint8_t& reg, uint8_t& dest, bool resetbus, bool setbus) const { return Device::readRegisterByte(this->fqa, reg, dest, resetbus, setbus); }
i2cip_errorlevel_t Device::readRegisterByte(const uint16_t& reg, uint8_t& dest, bool resetbus, bool setbus) const { return Device::readRegisterByte(this->fqa, reg, dest, resetbus, setbus); }
i2cip_errorlevel_t Device::readRegisterWord(const uint8_t& reg, uint16_t& dest, bool resetbus, bool setbus) const { return Device::readRegisterWord(this->fqa, reg, dest, resetbus, setbus);  }
i2cip_errorlevel_t Device::readRegisterWord(const uint16_t& reg, uint16_t& dest, bool resetbus, bool setbus) const { return Device::readRegisterWord(this->fqa, reg, dest, resetbus, setbus); }