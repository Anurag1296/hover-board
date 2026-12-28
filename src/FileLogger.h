/**
 * @author Anurag Maheshwari
 */

#pragma once

#include "version_info.h.in"
#include "ILogger.h"
#include "LogLevel.h"
#include "Clock.h"
#include "ClockHandler.h"
#include <boost/log/sinks/text_file_backend.hpp>
#include <boost/log/sinks/async_frontend.hpp>
#include <boost/shared_ptr.hpp>
#include <array>
#include <memory>
#include <mutex>
#include <string>

namespace HoverBoard
{
		class FileLogger : public ILogger
		{
			public :
				FileLogger(const std::string &partitionPath, uint32_t maxFiles, uint32_t rotationSizeMb,
						const std::string &log_name,
						mLogLevel level = mLogLevel::Info,
						std::shared_ptr<const Clock> clock = ClockHandler::xGetClock());
				~FileLogger() override;
				FileLogger( const FileLogger& ) = delete;
				FileLogger &operator = (const FileLogger& ) = delete ;
				FileLogger ( FileLogger&& ) = delete;
				FileLogger &operator =(FileLogger&& ) = delete;
				void vLogMessage( mLogLevel level,
						const std :: string &fileName,
						const uint32_t lineNumber,
						const std :: string &function,
						const std :: string &logEntry) override ;
				void vFlush() override;

			private :
				/**
				 * @brief Current Thread ID that's logging the message
				 */
				static uint64_t xCurrentThreadId();
				/**
				 * @brief Time stamp as a string. The actual timestamp conversion and format happens. 
				 */
				std::string xTimeAsString() const;
				std::array<char, 2048> mBuffer;
				std::mutex mLogMutex;
				std::shared_ptr<const Clock> mClock;
				mLogLevel mLevel;
				boost::shared_ptr<boost::log::sinks::asynchronous_sink<boost::log::sinks::text_file_backend>> mSink;
		};
} // namespace HoverBoard

