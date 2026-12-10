#ifndef RS485MOTOR_H
#define RS485MOTOR_H

#include <Arduino.h>

#define MKS_RS485_ID 0x01
#define MKS_RS485_BAUD 38400
#define STEPS_PER_MM 400.0
#define MKS_MICROSTEP_PER_REV 3200.0   // 200 full steps * 16 microsteps
#define MKS_ENCODER_CPR 16384.0        // 0x4000 counts per revolution

// MKS SERVO57D Configuration Defaults
#define MKS_WORK_MODE_SR_VFOC  0x05
#define MKS_SUBDIVISION_16     0x10
#define MKS_DEFAULT_CURRENT_MA 1600    // Working current in mA (max 3000 mA)
#define MKS_EN_PIN_LOW         0x00
#define MKS_EN_PIN_HIGH        0x01
#define MKS_EN_PIN_HOLD        0x02    // Always enabled (holds Z-axis without external EN wire)
#define MKS_HOME_TRIG_LOW      0x00    // Use 0x00 for NO switch to EGND
#define MKS_HOME_TRIG_HIGH     0x01    // Use 0x01 for NC switch (wire-break safe)
#define MKS_HOME_DIR_CW        0x00
#define MKS_HOME_DIR_CCW       0x01

#define MKS_DEFAULT_HOME_TRIG  MKS_HOME_TRIG_LOW
#define MKS_DEFAULT_HOME_DIR   MKS_HOME_DIR_CW
#define MKS_DEFAULT_HOME_RPM   300

class RS485Motor {
  private:
    int _tx_pin;
    int _rx_pin;
    float _currentPosition;
    bool _isHomed;
    bool _hasEncoderBaseline;
    int64_t _encoderZeroCounts;
    bool _invertMoveDir;
    bool _invertHomeDir;

    uint8_t calcCRC(uint8_t* data, int len);
    void sendPacket(uint8_t* data, int len);
    bool sendConfigCommand(uint8_t* packet, int len, uint8_t expectedCmd);
    bool waitForMoveComplete(unsigned long timeoutMs = 15000);
    bool readRawEncoderCounts(int64_t &countsOut);

  public:
    RS485Motor(int tx_pin = -1, int rx_pin = -1);
    void begin();
    void setDirectionInvert(bool invertMove, bool invertHome);
    void setEnable(bool enable);
    bool configureMotor();
    bool calibrateMotor();
    void home();
    bool isHomed();
    bool isStalled();
    bool releaseProtection();
    void moveRelative(float distance, int speed);
    void moveAbsolute(float distance, int speed);
    void emergencyStop();
    float getPosition();
    void setCurrentPosition(float position);
    bool syncPositionFromEncoder(float fallbackZ);
};

#endif