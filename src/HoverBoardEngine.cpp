#include "HoverBoardEngine.h"
#include "FileLogger.h"
#include "ClockHandler.h"
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/i2c.h>
#include <linux/i2c-dev.h>
#include <sstream>
#include <iomanip>
#include <exception>

namespace HoverBoard {
	namespace {
		struct FdGuard {
			int fd;
			~FdGuard() { if (fd >= 0) close(fd); }
		};
		std::string transferError(int result, int error) {
			return result < 0 ? std::string(std::strerror(error)) : "Incomplete I2C transaction";
		}
	}
	HoverBoardEngine::HoverBoardEngine(const std::string &i2cPath,
			const std::string &logPath, uint8_t slaveAddress,
			std::chrono::milliseconds pollInterval)
		: mI2cPath(i2cPath), mLogPath(logPath), mSlaveAddress(slaveAddress),
		mPollInterval(pollInterval) {}

	HoverBoardEngine::~HoverBoardEngine() {
		// Never destroy worker-owned state while the worker may still access it.
		if (!xDisconnectHoverBoard()) std::terminate();
	}

	bool HoverBoardEngine::xConnectHoverBoard() {
		if (mLogger) return true;
		mLogger = std::make_shared<FileLogger>(mLogPath, 10, 10,
				"HoverBoard.log", mLogLevel::Trace, ClockHandler::xGetClock());
		LoggingModule::xGetInstance().vSetLogger(mLogger);
		HVBOARD_LOG_INFO("HoverBoard Engine Logging Started");
		return true;
	}

	bool HoverBoardEngine::xStart() {
		if (!mLogger || (mSlaveAddress != 0x68 && mSlaveAddress != 0x69) ||
				mPollInterval.count() <= 0) return false;
		if (mHoverBoardThread.xIsValid()) {
			if (mHoverBoardThread.xIsActive() || !mHoverBoardThread.xRelease()) return false;
		}
		mStopRequested.store(false);
		mConnectionState.store(ConnectionState::Connecting);
		if (!mHoverBoardThread.xCreate([](void *context) {
					auto *self = static_cast<HoverBoardEngine *>(context);
					try { self->vI2cWorker(); }
					catch (...) { self->mConnectionState.store(ConnectionState::Error); }
					}, this)) {
			mConnectionState.store(ConnectionState::Error);
			return false;
		}
		mHoverBoardThread.vSetThreadName("hb-i2c-reader");
		return true;
	}

	bool HoverBoardEngine::xStop() {
		{
			std::lock_guard<std::mutex> lock(mWaitMutex);
			mStopRequested.store(true);
		}
		mWaitCondition.notify_all();
		if (mHoverBoardThread.xIsValid() && !mHoverBoardThread.xRelease()) {
			mConnectionState.store(ConnectionState::Error);
			HVBOARD_LOG_ERROR("Failed to stop I2C worker");
			return false;
		}
		mConnectionState.store(ConnectionState::Disconnected);
		return true;
	}
	bool HoverBoardEngine::xDisconnectHoverBoard() { return xStop(); }
	HoverBoardEngine::ConnectionState HoverBoardEngine::xGetConnectionState() const noexcept {
		return mConnectionState.load();
	}

	bool HoverBoardEngine::xReadRegister(int fd, uint8_t reg, uint8_t *data, uint16_t length) {
		if (fd < 0 || !data || !length) return false;
		i2c_msg messages[2]{};
		messages[0].addr = mSlaveAddress;
		messages[0].len = 1;
		messages[0].buf = &reg;
		messages[1].addr = mSlaveAddress;
		messages[1].flags = I2C_M_RD;
		messages[1].len = length;
		messages[1].buf = data;
		i2c_rdwr_ioctl_data transaction{messages, 2};
		const int result = ioctl(fd, I2C_RDWR, &transaction);
		const int error = errno;
		if (result != 2) {
			std::ostringstream msg;
			msg << "I2C read failed at register 0x" << std::hex << unsigned(reg)
				<< ": " << transferError(result, error);
			HVBOARD_LOG_ERROR(msg.str());
			return false;
		}
		return true;
	}

	// Available for isolated-sensor configuration only; not called by the worker.
	bool HoverBoardEngine::xWriteRegister(int fd, uint8_t reg, uint8_t value) {
		if (fd < 0) return false;
		uint8_t data[]{reg, value};
		i2c_msg message{};
		message.addr = mSlaveAddress;
		message.len = sizeof(data);
		message.buf = data;
		i2c_rdwr_ioctl_data transaction{&message, 1};
		const int result = ioctl(fd, I2C_RDWR, &transaction);
		const int error = errno;
		if (result != 1) {
			HVBOARD_LOG_ERROR("I2C write failed: " + transferError(result, error));
			return false;
		}
		return true;
	}

	HoverBoardEngine::Mpu6050Data HoverBoardEngine::xDecodeSensorData(const uint8_t *data) {
		auto decode = [](const uint8_t *p) -> int16_t {
			const uint16_t raw = (uint16_t(p[0]) << 8) | uint16_t(p[1]);
			return static_cast<int16_t>(raw >= 0x8000U ? int32_t(raw) - 65536 : int32_t(raw));
		};
		return {decode(data), decode(data+2), decode(data+4), decode(data+6),
			decode(data+8), decode(data+10), decode(data+12)};
	}

	void HoverBoardEngine::vI2cWorker() {
		auto fail = [this](const std::string &msg) {
			mConnectionState.store(ConnectionState::Error);
			HVBOARD_LOG_ERROR(msg);
		};
		FdGuard device{open(mI2cPath.c_str(), O_RDWR | O_CLOEXEC)};
		if (device.fd < 0) {
			const int error = errno;
			fail("Cannot open " + mI2cPath + ": " + std::strerror(error));
			return;
		}
		unsigned long functionality = 0;
		if (ioctl(device.fd, I2C_FUNCS, &functionality) < 0 || !(functionality & I2C_FUNC_I2C)) {
			fail("Adapter capability check failed or native I2C unsupported"); return;
		}
		uint8_t id = 0, power = 0, config[4]{};
		if (!xReadRegister(device.fd, REG_WHO_AM_I, &id, 1) || id != 0x68) {
			fail("MPU6050 identification failed"); return;
		}
		if (!xReadRegister(device.fd, REG_PWR_MGMT_1, &power, 1) || (power & 0x40)) {
			fail("Cannot read power configuration or sensor is asleep"); return;
		}
		if (!xReadRegister(device.fd, REG_CONFIG_START, config, sizeof(config))) {
			fail("Cannot read sensor configuration"); return;
		}
		const unsigned gyroRange = (config[2] >> 3) & 3;
		const unsigned accelRange = (config[3] >> 3) & 3;
		const float gyroSensitivity[] = {131.0f, 65.5f, 32.8f, 16.4f};
		const float accelSensitivity[] = {16384.f, 8192.f, 4096.f, 2048.f};
		const float gs = gyroSensitivity[gyroRange], as = accelSensitivity[accelRange];
		std::ostringstream settings;
		settings << "MPU6050 detected: address=0x" << std::hex << unsigned(mSlaveAddress)
			<< std::dec << " SMPLRT_DIV=" << unsigned(config[0])
			<< " DLPF_CFG=" << unsigned(config[1] & 7)
			<< " accel_LSB/g=" << as << " gyro_LSB/(deg/s)=" << gs;
		HVBOARD_LOG_INFO(settings.str());
		if (mStopRequested.load()) return;
		mConnectionState.store(ConnectionState::Connected);
		unsigned failures = 0;
		using Clock = std::chrono::steady_clock;
		auto next = Clock::now();
		while (!mStopRequested.load()) {
			uint8_t raw[14]{};
			if (!xReadRegister(device.fd, REG_ACCEL_OUT, raw, sizeof(raw))) {
				if (++failures >= 5) { fail("Five consecutive I2C read failures"); break; }
			} else {
				failures = 0;
				const auto s = xDecodeSensorData(raw);
				std::ostringstream msg;
				msg << "raw_hex=" << std::hex << std::setfill('0');
				for (auto b : raw) msg << std::setw(2) << unsigned(b) << ' ';
				msg << std::dec << " accel_raw=[" << s.accelX << ',' << s.accelY << ',' << s.accelZ
					<< "] gyro_raw=[" << s.gyroX << ',' << s.gyroY << ',' << s.gyroZ
					<< "] temp_raw=" << s.temperature << std::fixed << std::setprecision(3)
					<< " accel_g=[" << s.accelX/as << ',' << s.accelY/as << ',' << s.accelZ/as
					<< "] gyro_deg_s=[" << s.gyroX/gs << ',' << s.gyroY/gs << ',' << s.gyroZ/gs
					<< "] temp_C=" << s.temperature/340.f + 36.53f;
				HVBOARD_LOG_TRACE(msg.str());
			}
			next += mPollInterval;
			const auto now = Clock::now();
			if (next <= now) next = now + mPollInterval;
			std::unique_lock<std::mutex> lock(mWaitMutex);
			mWaitCondition.wait_until(lock, next, [this] { return mStopRequested.load(); });
		}
		if (mConnectionState.load() != ConnectionState::Error)
			mConnectionState.store(ConnectionState::Disconnected);
		HVBOARD_LOG_INFO("I2C worker stopped");
	}
}

