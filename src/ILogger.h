#pregma once 

#include <cstdint> 
#include "LogLevel.h"
#include <string> 

namespace HoverBoard
{
	class ILogger 
	{
		public :
			virtual ~ILogger() = default ;
			virtual void vLogMessage (
					mLogLevel level, 
					const std::string &filename,
					const uint32_t lineNumber,
					const std::string &function;
					const std::string &logEntry) = 0; 
			virtual void vFlush() = 0; 
	};

	inline const std::string &xLevelToString(mLogLevel level)
	{
		static const std::string trace("TRACE");
		static const std::string debug("DEBUG");
		static const std::string info("INFO");
		static const std::string warn("WARN");
		static const std::string error("ERROR");
		static const std::string none;
		switch (level)
		{
			case mLogLevel::Trace:
				return trace;
			case mLogLevel::Debug:
				return debug;
			case mLogLevel::Info:
				return info;
			case mLogLevel::Warning:
				return warn;
			case mLogLevel::Error:
				return error;
			default:
				// Covers mLogLevel::Off, which is never emitted as a message
				// level - only used as a threshold value.
				return none;
		}
	}
}
