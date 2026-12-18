#include "RS485Motor.h"
#include "Pins.h"

RS485Motor::RS485Motor(int tx_pin, int rx_pin) {
    // Fall back to Pins.h definitions if pins are not explicitly passed to constructor
    _tx_pin = (tx_pin >= 0) ? tx_pin : PIN_RS485_TX;
    _rx_pin = (rx_pin >= 0) ? rx_pin : PIN_RS485_RX;
    _currentPosition = 0.0;
    _isHomed = false;
    _hasEncoderBaseline = false;
    _encoderZeroCounts = 0;
    _invertMoveDir = false;
    _invertHomeDir = false;
}

void RS485Motor::setDirectionInvert(bool invertMove, bool invertHome) {
    _invertMoveDir = invertMove;
    _invertHomeDir = invertHome;
}

uint8_t RS485Motor::calcCRC(uint8_t* data, int len) {
    uint16_t sum = 0;
    for (int i = 0; i < len; i++) {
        sum += data[i];
    }
    return (uint8_t)(sum & 0xFF);
}

void RS485Motor::sendPacket(uint8_t* data, int len) {
    // Flush any stale bytes from RX buffer before transmitting
    while (Serial2.available() > 0) {
        Serial2.read();
    }

    #ifdef PIN_RS485_DE
      digitalWrite(PIN_RS485_DE, HIGH);
      delayMicroseconds(50);
    #endif

    Serial2.write(data, len);
    Serial2.flush(); // Wait until all bytes have physically left the UART TX buffer

    #ifdef PIN_RS485_DE
      delayMicroseconds(50);
      digitalWrite(PIN_RS485_DE, LOW);
    #endif
}

// Helper: sends a configuration packet and verifies MKS response [0xFB, ID, cmd, 0x01, CRC]
bool RS485Motor::sendConfigCommand(uint8_t* packet, int len, uint8_t expectedCmd) {
    sendPacket(packet, len);

    unsigned long startTime = millis();
    uint8_t rxBuf[8];
    int idx = 0;

    while (millis() - startTime < 500) {
        while (Serial2.available() > 0) {
            uint8_t b = Serial2.read();
            if (idx == 0 && b != 0xFB) {
                continue;
            }
            rxBuf[idx++] = b;

            if (idx >= 5) {
                if (rxBuf[1] == MKS_RS485_ID && rxBuf[2] == expectedCmd) {
                    if (calcCRC(rxBuf, 4) == rxBuf[4]) {
                        return (rxBuf[3] == 0x01); // 0x01 = Config success
                    }
                }
                idx = 0;
            }
        }
        delay(2);
    }
    return false;
}

bool RS485Motor::waitForMoveComplete(unsigned long timeoutMs) {
    unsigned long startTime = millis();
    unsigned long lastPollTime = millis();
    uint8_t rxBuf[8];
    int idx = 0;

    while (millis() - startTime < timeoutMs) {
        // Poll Locked-Rotor Protection status (0x3E) every 400 ms without flushing RX
        if (millis() - lastPollTime >= 400 && idx == 0 && Serial2.available() == 0) {
            lastPollTime = millis();
            uint8_t pollCmd[4] = {0xFA, MKS_RS485_ID, 0x3E, 0x00};
            pollCmd[3] = calcCRC(pollCmd, 3);

            #ifdef PIN_RS485_DE
              digitalWrite(PIN_RS485_DE, HIGH);
              delayMicroseconds(50);
            #endif
            Serial2.write(pollCmd, 4);
            Serial2.flush();
            #ifdef PIN_RS485_DE
              delayMicroseconds(50);
              digitalWrite(PIN_RS485_DE, LOW);
            #endif
        }

        while (Serial2.available() > 0) {
            uint8_t b = Serial2.read();

            // Synchronize on MKS response header (0xFB)
            if (idx == 0 && b != 0xFB) {
                continue;
            }

            rxBuf[idx++] = b;

            // Standard 5-byte response frame: [0xFB, ID, cmd, status, CRC]
            if (idx >= 5) {
                if (rxBuf[1] == MKS_RS485_ID && calcCRC(rxBuf, 4) == rxBuf[4]) {
                    uint8_t cmd = rxBuf[2];
                    uint8_t status = rxBuf[3];

                    if (cmd == 0xFD) {
                        if (status == 0x02) {
                            return true;  // Move completed normally
                        } else if (status == 0x00) {
                            if (isStalled()) {
                                releaseProtection();
                            }
                            return false; // Move failed
                        }
                    } else if (cmd == 0x3E && status == 0x01) {
                        // Motor entered Locked-Rotor Protection -> release immediately and abort wait
                        releaseProtection();
                        return false;
                    }
                }
                idx = 0;
            }
        }
        delay(2);
    }

    // Timeout fallback: check if motor stalled without reporting
    if (isStalled()) {
        releaseProtection();
    }
    return false;
}

// Reads 48-bit accumulated encoder position (Command 0x31) from MKS SERVO57D
// Frame format: [FA] [ID] [31] [CRC] -> Response: [FB] [ID] [31] [6 bytes int48 MSB..LSB] [CRC]
bool RS485Motor::readRawEncoderCounts(int64_t &countsOut) {
    uint8_t cmd[4] = {0xFA, MKS_RS485_ID, 0x31, 0x00};
    cmd[3] = calcCRC(cmd, 3);
    sendPacket(cmd, 4);

    uint8_t resp[10];
    int idx = 0;
    unsigned long start = millis();

    while (millis() - start < 150 && idx < 10) {
        while (Serial2.available() > 0 && idx < 10) {
            uint8_t b = Serial2.read();
            if (idx == 0 && b != 0xFB) {
                continue; // Synchronize on response header 0xFB
            }
            resp[idx++] = b;
        }
        if (idx < 10) delay(1);
    }

    if (idx < 10 || resp[1] != MKS_RS485_ID || resp[2] != 0x31) {
        return false;
    }

    if (calcCRC(resp, 9) != resp[9]) {
        return false;
    }

    // Reconstruct 48-bit signed integer (big-endian) with sign extension to 64-bit
    uint64_t raw = ((uint64_t)resp[3] << 40) |
                   ((uint64_t)resp[4] << 32) |
                   ((uint64_t)resp[5] << 24) |
                   ((uint64_t)resp[6] << 16) |
                   ((uint64_t)resp[7] << 8)  |
                   ((uint64_t)resp[8]);

    if (raw & 0x0000800000000000ULL) {
        raw |= 0xFFFF000000000000ULL; // Sign-extend negative 48-bit value
    }

    countsOut = (int64_t)raw;
    return true;
}

void RS485Motor::begin() {
    #ifdef PIN_RS485_DE
      pinMode(PIN_RS485_DE, OUTPUT);
      digitalWrite(PIN_RS485_DE, LOW); // Default to receive mode
    #endif

    // ESP32 Serial2.begin signature: (baud, config, rxPin, txPin)
    Serial2.begin(MKS_RS485_BAUD, SERIAL_8N1, _rx_pin, _tx_pin);
    delay(100);
    setEnable(true);
}

void RS485Motor::setEnable(bool enable) {
    uint8_t packet[5];
    packet[0] = 0xFA;
    packet[1] = MKS_RS485_ID;
    packet[2] = 0xF3;
    packet[3] = enable ? 0x01 : 0x00;
    packet[4] = calcCRC(packet, 4);

    sendPacket(packet, 5);
    delay(20);
}

// Writes Work Mode (SR_vFOC), Current (1600 mA), Microstep (16), EN=Hold, Stall Protect, and Home/EndLimit params
bool RS485Motor::configureMotor() {
    // 1. Set Work Mode = SR_vFOC (0x05) -> [FA, ID, 82, 05, CRC]
    uint8_t modePkt[5] = {0xFA, MKS_RS485_ID, 0x82, MKS_WORK_MODE_SR_VFOC, 0x00};
    modePkt[4] = calcCRC(modePkt, 4);
    if (!sendConfigCommand(modePkt, 5, 0x82)) return false;
    delay(30);

    // 2. Set Working Current = 1600 mA -> [FA, ID, 83, MaH, MaL, CRC]
    uint16_t currentMa = MKS_DEFAULT_CURRENT_MA;
    uint8_t currPkt[6] = {
        0xFA,
        MKS_RS485_ID,
        0x83,
        (uint8_t)((currentMa >> 8) & 0xFF),
        (uint8_t)(currentMa & 0xFF),
        0x00
    };
    currPkt[5] = calcCRC(currPkt, 5);
    if (!sendConfigCommand(currPkt, 6, 0x83)) return false;
    delay(30);

    // 3. Set Subdivision = 16 microsteps (0x10) -> [FA, ID, 84, 10, CRC]
    uint8_t stepPkt[5] = {0xFA, MKS_RS485_ID, 0x84, MKS_SUBDIVISION_16, 0x00};
    stepPkt[4] = calcCRC(stepPkt, 4);
    if (!sendConfigCommand(stepPkt, 5, 0x84)) return false;
    delay(30);

    // 4. Set EN Pin Active Mode = Hold (0x02) -> [FA, ID, 85, 02, CRC]
    uint8_t enPkt[5] = {0xFA, MKS_RS485_ID, 0x85, MKS_EN_PIN_HOLD, 0x00};
    enPkt[4] = calcCRC(enPkt, 4);
    if (!sendConfigCommand(enPkt, 5, 0x85)) return false;
    delay(30);

    // 5. Enable Locked-Rotor / Stall Protection -> [FA, ID, 88, 01, CRC]
    uint8_t protPkt[5] = {0xFA, MKS_RS485_ID, 0x88, 0x01, 0x00};
    protPkt[4] = calcCRC(protPkt, 4);
    if (!sendConfigCommand(protPkt, 5, 0x88)) return false;
    delay(30);

    // 6. Set Home & EndLimit Parameters (0x90) -> [FA, ID, 90, Trig, Dir, SpdH, SpdL, EndLimit, CRC]
    uint8_t homeDir = _invertHomeDir
        ? ((MKS_DEFAULT_HOME_DIR == MKS_HOME_DIR_CW) ? MKS_HOME_DIR_CCW : MKS_HOME_DIR_CW)
        : MKS_DEFAULT_HOME_DIR;
    uint16_t homeSpeed = MKS_DEFAULT_HOME_RPM;
    uint8_t homePkt[9] = {
        0xFA,
        MKS_RS485_ID,
        0x90,
        MKS_DEFAULT_HOME_TRIG,
        homeDir,
        (uint8_t)((homeSpeed >> 8) & 0xFF),
        (uint8_t)(homeSpeed & 0xFF),
        0x01, // 0x01 = Enable hardware end-limit protection
        0x00
    };
    homePkt[8] = calcCRC(homePkt, 8);
    if (!sendConfigCommand(homePkt, 9, 0x90)) return false;
    delay(30);

    return true;
}

bool RS485Motor::calibrateMotor() {
    uint8_t packet[5];
    packet[0] = 0xFA;
    packet[1] = MKS_RS485_ID;
    packet[2] = 0x80;
    packet[3] = 0x00;
    packet[4] = calcCRC(packet, 4);

    sendPacket(packet, 5);

    // Calibration rotates 360 degrees slowly and takes ~10-15 seconds
    unsigned long startTime = millis();
    uint8_t rxBuf[8];
    int idx = 0;

    while (millis() - startTime < 25000) {
        while (Serial2.available() > 0) {
            uint8_t b = Serial2.read();

            if (idx == 0 && b != 0xFB) {
                continue;
            }

            rxBuf[idx++] = b;

            // MKS 0x80 response frame: [0xFB, ID, 0x80, status, CRC]
            if (idx >= 5) {
                if (rxBuf[1] == MKS_RS485_ID && rxBuf[2] == 0x80) {
                    if (calcCRC(rxBuf, 4) == rxBuf[4]) {
                        uint8_t status = rxBuf[3];
                        if (status == 0x01) {
                            // Give MKS SERVO57D time to finish writing calibration table to flash
                            delay(500);
                            return true;
                        } else if (status == 0x02) {
                            return false;
                        }
                        // Status 0x00 = calibration started; continue waiting for final status
                    }
                }
                idx = 0;
            }
        }
        delay(5);
    }
    return false;
}

void RS485Motor::moveRelative(float distance, int speed) {
    int32_t pulses = (int32_t)lroundf(distance * STEPS_PER_MM);
    if (pulses == 0) return;

    // Direction bit: 1 = CCW (UP), 0 = CW (DOWN) — inverted if PIN_JMP_DIR is jumpered to GND
    uint8_t dir = (pulses < 0) ? 0 : 1;
    if (_invertMoveDir) {
        dir = (dir == 0) ? 1 : 0;
    }
    uint16_t clampedSpeed = (uint16_t)constrain(speed, 1, 3000);
    uint8_t acc = 20;
    uint32_t absPulses = abs(pulses);

    uint8_t packet[11];
    packet[0] = 0xFA;
    packet[1] = MKS_RS485_ID;
    packet[2] = 0xFD;
    packet[3] = (dir << 7) | ((clampedSpeed >> 8) & 0x0F);
    packet[4] = clampedSpeed & 0xFF;
    packet[5] = acc;
    packet[6] = (absPulses >> 24) & 0xFF;
    packet[7] = (absPulses >> 16) & 0xFF;
    packet[8] = (absPulses >> 8) & 0xFF;
    packet[9] = absPulses & 0xFF;
    packet[10] = calcCRC(packet, 10);

    sendPacket(packet, 11);

    // Use 64-bit math to prevent 32-bit overflow on long moves at 800+ steps/mm
    uint64_t travelMs = ((uint64_t)absPulses * 60000ULL) / (3200ULL * (uint64_t)clampedSpeed);
    unsigned long estimatedMs = (unsigned long)travelMs + 5000UL;
    bool completed = waitForMoveComplete(estimatedMs);

    if (completed) {
        _currentPosition += distance;
    } else {
        // Move was aborted/stalled: read actual stopped position from 48-bit encoder
        syncPositionFromEncoder(_currentPosition);
    }
}

void RS485Motor::moveAbsolute(float distance, int speed) {
    float relative_distance = distance - _currentPosition;
    moveRelative(relative_distance, speed);
}

void RS485Motor::emergencyStop() {
    uint8_t packet[4];
    packet[0] = 0xFA;
    packet[1] = MKS_RS485_ID;
    packet[2] = 0xF7;
    packet[3] = calcCRC(packet, 3);

    sendPacket(packet, 4);
}

void RS485Motor::home() {
    uint8_t packet[4];
    packet[0] = 0xFA;
    packet[1] = MKS_RS485_ID;
    packet[2] = 0x91; // Built-in Go Home command using IN_1 on MKS SERVO57D
    packet[3] = calcCRC(packet, 3);

    sendPacket(packet, 4);

    // Wait up to 60 seconds for MKS SERVO57D to complete its built-in homing sequence
    unsigned long startTime = millis();
    unsigned long lastPollTime = millis();
    uint8_t rxBuf[8];
    int idx = 0;

    while (millis() - startTime < 60000) {
        // Poll stall status (0x3E) every 400 ms so a blocked Z-axis exits immediately
        if (millis() - lastPollTime >= 400 && idx == 0 && Serial2.available() == 0) {
            lastPollTime = millis();
            uint8_t pollCmd[4] = {0xFA, MKS_RS485_ID, 0x3E, 0x00};
            pollCmd[3] = calcCRC(pollCmd, 3);

            #ifdef PIN_RS485_DE
              digitalWrite(PIN_RS485_DE, HIGH);
              delayMicroseconds(50);
            #endif
            Serial2.write(pollCmd, 4);
            Serial2.flush();
            #ifdef PIN_RS485_DE
              delayMicroseconds(50);
              digitalWrite(PIN_RS485_DE, LOW);
            #endif
        }

        while (Serial2.available() > 0) {
            uint8_t b = Serial2.read();

            if (idx == 0 && b != 0xFB) {
                continue;
            }

            rxBuf[idx++] = b;

            // Standard 5-byte response frame: [0xFB, ID, cmd, status, CRC]
            if (idx >= 5) {
                if (rxBuf[1] == MKS_RS485_ID && calcCRC(rxBuf, 4) == rxBuf[4]) {
                    uint8_t cmd = rxBuf[2];
                    uint8_t status = rxBuf[3];

                    if (cmd == 0x91) {
                        if (status == 0x02) {
                            _currentPosition = 0.0;
                            _isHomed = true;
                            return;
                        } else if (status == 0x00) {
                            _isHomed = false;
                            return;
                        }
                    } else if (cmd == 0x3E && status == 0x01) {
                        // Stalled during homing -> exit immediately so main.cpp can alert & clear
                        _isHomed = false;
                        return;
                    }
                }
                idx = 0;
            }
        }
        delay(2);
    }

    _isHomed = false;
}

bool RS485Motor::isHomed() {
    return _isHomed;
}

// Reads Locked-Rotor Protection status (Command 0x3E): returns true if stalled/protected
bool RS485Motor::isStalled() {
    uint8_t cmd[4] = {0xFA, MKS_RS485_ID, 0x3E, 0x00};
    cmd[3] = calcCRC(cmd, 3);
    sendPacket(cmd, 4);

    uint8_t resp[5];
    int idx = 0;
    unsigned long start = millis();

    while (millis() - start < 150 && idx < 5) {
        while (Serial2.available() > 0 && idx < 5) {
            uint8_t b = Serial2.read();
            if (idx == 0 && b != 0xFB) continue;
            resp[idx++] = b;
        }
        if (idx < 5) delay(1);
    }

    if (idx == 5 && resp[1] == MKS_RS485_ID && resp[2] == 0x3E && calcCRC(resp, 4) == resp[4]) {
        return (resp[3] == 0x01); // 0x01 = Protected/Stalled
    }
    return false;
}

// Releases Locked-Rotor Protection state (Command 0x3D)
bool RS485Motor::releaseProtection() {
    uint8_t cmd[4] = {0xFA, MKS_RS485_ID, 0x3D, 0x00};
    cmd[3] = calcCRC(cmd, 3);
    return sendConfigCommand(cmd, 4, 0x3D);
}

float RS485Motor::getPosition() {
    return _currentPosition;
}

// Updates internal position AND anchors the hardware encoder offset to 'position'
void RS485Motor::setCurrentPosition(float position) {
    _currentPosition = position;

    int64_t currentCounts = 0;
    if (readRawEncoderCounts(currentCounts)) {
        int64_t effectiveCounts = _invertMoveDir ? -currentCounts : currentCounts;
        double mmPerRev = MKS_MICROSTEP_PER_REV / STEPS_PER_MM;
        double countsPerMM = MKS_ENCODER_CPR / mmPerRev;
        _encoderZeroCounts = effectiveCounts - (int64_t)llround((double)position * countsPerMM);
        _hasEncoderBaseline = true;
    }
}

// Called on boot: reads live encoder from MKS SERVO57D, falls back to NVRAM 'fallbackZ'
bool RS485Motor::syncPositionFromEncoder(float fallbackZ) {
    int64_t currentCounts = 0;
    if (!readRawEncoderCounts(currentCounts)) {
        _currentPosition = fallbackZ;
        return false;
    }

    int64_t effectiveCounts = _invertMoveDir ? -currentCounts : currentCounts;
    double mmPerRev = MKS_MICROSTEP_PER_REV / STEPS_PER_MM;
    double countsPerMM = MKS_ENCODER_CPR / mmPerRev;

    if (!_hasEncoderBaseline) {
        // First sync after ESP32 reboot: anchor encoder zero-point to saved NVRAM position
        _encoderZeroCounts = effectiveCounts - (int64_t)llround((double)fallbackZ * countsPerMM);
        _hasEncoderBaseline = true;
        _currentPosition = fallbackZ;
    } else {
        _currentPosition = (float)((double)(effectiveCounts - _encoderZeroCounts) / countsPerMM);
    }

    return true;
}