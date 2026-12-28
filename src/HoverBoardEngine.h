#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <condition_variable>
#include "LoggingModule.h"
#include "ILogger.h"
#include "Thread.h"
#include <atomic>

namespace HoverBoard {
	class HoverBoardEngine {
		public:
			enum class ConnectionState 
            { 
                Disconnected, 
                Connecting, 
                Connected, 
                Error 
            };
			explicit HoverBoardEngine(const std::string &i2cPath,
					const std::string &logPath, uint8_t slaveAddress = 0x68,
					std::chrono::milliseconds pollInterval = std::chrono::milliseconds(100));
			~HoverBoardEngine();
			HoverBoardEngine(const HoverBoardEngine &) = delete;
			HoverBoardEngine &operator=(const HoverBoardEngine &) = delete;
			HoverBoardEngine(HoverBoardEngine &&) = delete;
			HoverBoardEngine &operator=(HoverBoardEngine &&) = delete;
			bool xConnectHoverBoard(); // Initializes logging, not the sensor.
			bool xStart(); // Starts asynchronously; check xGetConnectionState().
			bool xStop();
			bool xDisconnectHoverBoard();
			ConnectionState xGetConnectionState() const noexcept;
		private:
			struct Mpu6050Data {
				int16_t accelX; 
                int16_t accelY; 
                int16_t accelZ; 
                int16_t temperature; 
                int16_t gyroX; 
                int16_t gyroY; 
                int16_t gyroZ;
			};
        enum : uint8_t {
	       REG_CONFIG_START = 0x19, REG_ACCEL_OUT = 0x3B,
	       REG_PWR_MGMT_1 = 0x6B, REG_WHO_AM_I = 0x75
       };
       void vI2cWorker();
       bool xReadRegister(int fd, uint8_t reg, uint8_t *data, uint16_t length);
       bool xWriteRegister(int fd, uint8_t reg, uint8_t value);
       static Mpu6050Data xDecodeSensorData(const uint8_t *data);
       const std::string mI2cPath, mLogPath;
       const uint8_t mSlaveAddress;
       const std::chrono::milliseconds mPollInterval;
       std::shared_ptr<ILogger> mLogger;
       std::atomic<ConnectionState> mConnectionState{ConnectionState::Disconnected};
       std::atomic<bool> mStopRequested{false};
       std::mutex mWaitMutex;
       std::condition_variable mWaitCondition;
       // Lifecycle calls must be serialized by the caller.
       Thread mHoverBoardThread;
	};
}
