#ifndef RS485MOTOR_H
#define RS485MOTOR_H

#include <Arduino.h>

#define MKS_RS485_ID 0x01
#define MKS_RS485_BAUD 38400
#define STEPS_PER_MM 400.0
#define MKS_MICROSTEP_PER_REV 3200.0   // 200 full steps * 16 microsteps
#define MKS_ENCODER_CPR 16384.0        // 0x4000 counts per revolution

class RS485Motor {
  private:
    int _tx_pin;
    int _rx_pin;
    float _currentPosition;
    bool _isHomed;
    bool _hasEncoderBaseline;
    int64_t _encoderZeroCounts;

    uint8_t calcCRC(uint8_t* data, int len);
    void sendPacket(uint8_t* data, int len);
    bool waitForMoveComplete(unsigned long timeoutMs = 15000);
    bool readRawEncoderCounts(int64_t &countsOut);

  public:
    RS485Motor(int tx_pin = -1, int rx_pin = -1);
    void begin();
    void setEnable(bool enable);
    bool calibrateMotor();
    void home();
    bool isHomed();
    void moveRelative(float distance, int speed);
    void moveAbsolute(float distance, int speed);
    void emergencyStop();
    float getPosition();
    void setCurrentPosition(float position);
    bool syncPositionFromEncoder(float fallbackZ);
};

#endif