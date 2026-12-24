#pragma once

#include "LogLevel.h"
#include "ILogger.h"
#include <cstdint>
#include <string>
#include <vector>
#include <memory>

namespace HoverBoard
{
	static constexpr const char *
		xExtractFileName(const char *path, const char *lastFolder)
		{
			if (*path == '\0')
			{
				return lastFolder;
			}
			else if (*path == '/')
			{
				return xExtractFileName(path + 1, path + 1);
			}
			else
			{
				return xExtractFileName(path + 1, lastFolder);
			}
		}

	static constexpr const char* xGetShortFileName(const char *path)
	{
		return xExtractFileName(path, path);
	}

	class LoggingModule
	{
		public:
			static const uint64_t LOG_AGGREGATION_TIME_MS = 100;

			static void vLog(mLogLevel level,
					const std::string &fileName,
					const uint32_t lineNumber,
					const std::string &function,
					const std::string &logEntry);

			static void vFlush();

			static LoggingModule& xGetInstance();

			/**
			 * @brief Wires the bridge to the logger instance owned by
			 * PlatformContext. Call exactly once, from product main(), e.g.:
			 *
			 *   FileLogger logger(path, maxFiles, rotationMb, name, level);
			 *   PlatformContext platform{ipc, logger};
			 *   LoggingModule::xGetInstance().vSetLogger(
			 *       std::shared_ptr<ILogger>(&logger, [](ILogger*){}));
			 *   // no-op deleter: platform.logger owns the object's lifetime,
			 *   // this bridge only observes it.
			 */
			void vSetLogger(std::shared_ptr<ILogger> logger);
			void vResetLogger();
		private:
			void vMLog(mLogLevel level,
					const std::string &fileName,
					const uint32_t lineNumber,
					const std::string &function,
					const std::string &logEntry);
			void vMFlush();
			LoggingModule() {}
			std::shared_ptr<ILogger> mLogger;
	};

	std::string xGetStringFromBytes(const std::vector<uint8_t> &inputBytes);
	std::string xGetErrnoString();
}

#define HVBOARD_LOG_INFO(logEntry) \
	do { \
		constexpr const char* shortFileName = HoverBoard::xGetShortFileName(__FILE__); \
		HoverBoard::LoggingModule::vLog( \
				HoverBoard::mLogLevel::Info, \
				shortFileName, \
				static_cast<uint32_t>(__LINE__), \
				__FUNCTION__, \
				(logEntry) ); \
	} while(0)

#define HVBOARD_LOG__WARN(logEntry) \
	do { \
		constexpr const char* shortFileName = HoverBoard::xGetShortFileName(__FILE__); \
		HoverBoard::LoggingModule::vLog( \
				HoverBoard::mLogLevel::Warning, \
				shortFileName, \
				static_cast<uint32_t>(__LINE__), \
				__FUNCTION__, \
				(logEntry) ); \
	} while(0)

#define HVBOARD_LOG__ERROR(logEntry) \
	do { \
		constexpr const char* shortFileName = HoverBoard::xGetShortFileName(__FILE__); \
		HoverBoard::LoggingModule::vLog( \
				HoverBoard::mLogLevel::Error, \
				shortFileName, \
				static_cast<uint32_t>(__LINE__), \
				__FUNCTION__, \
				(logEntry) ); \
	} while(0)

#define HVBOARD_LOG__TRACE(logEntry) \
	do { \
		constexpr const char* shortFileName = HoverBoard::xGetShortFileName(__FILE__); \
		HoverBoard::LoggingModule::vLog( \
				HoverBoard::mLogLevel::Trace, \
				shortFileName, \
				static_cast<uint32_t>(__LINE__), \
				__FUNCTION__, \
				(logEntry) ); \
	} while(0)

#define HVBOARD_LOG__DEBUG(logEntry) \
	do { \
		constexpr const char* shortFileName = HoverBoard::xGetShortFileName(__FILE__); \
		HoverBoard::LoggingModule::vLog( \
				HoverBoard::mLogLevel::Debug, \
				shortFileName, \
				static_cast<uint32_t>(__LINE__), \
				__FUNCTION__, \
				(logEntry) ); \
	} while(0)

