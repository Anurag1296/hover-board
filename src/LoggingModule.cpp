
#include "LoggingModule.h"
#include <cerrno>
#include <cstddef>
#include <cstring>
#include <iomanip>
#include <sstream>

namespace HoverBoard
{
	void LoggingModule :: vLog (mLogLevel level,
			const std :: string &fileName,
			const uint32_t lineNumber,
			const std :: string &function,
			const std :: string &logEntry)
	{
		LoggingModule::xGetInstance().vMLog(level, fileName, lineNumber, function, logEntry);
	}

	void LoggingModule :: vFlush()
	{
		xGetInstance().vMFlush();
	}
	LoggingModule& LoggingModule :: xGetInstance()
	{
		static LoggingModule module;
		return module;
	}
	void LoggingModule :: vSetLogger(std::shared_ptr<ILogger> logger)
	{
		mLogger = std::move(logger);
	}
	void LoggingModule :: vResetLogger()
	{
		mLogger.reset();
	}
	void LoggingModule :: vMLog (mLogLevel level,
			const std :: string &fileName,
			const uint32_t lineNumber, 
			const std :: string &function,
			const std :: string &logEntry)
	{
		if (mLogger)
			mLogger->vLogMessage(level, fileName, lineNumber, function, logEntry);
	}
	void LoggingModule :: vMFlush()
	{
		if (mLogger)
			mLogger->vFlush();
	}
	std :: string xGetStringFromBytes (const std::vector<uint8_t> &inputBytes)
	{
		std::stringstream stream_bytes; 
		/**
		 * Push the elements of the array into the stream : 
		 * Add a prefix to the start of the output stream.
		 * std::hex		-prints the item in hex representation
		 * std::uppercase 	-Makes the letter in hex representation
		 * std::setfill('0')	-Fills the width of each output with zeros 
		 * std::setw(...)	-makes all of the output values 2 character wide
		 * static_cast<int>()	- std::streams treat 'char' variable specially, so you need to cast to an int to see
		 * the hex values 
		 *
		 */
		for(size_t i = 0; i < inputBytes.size(); i++)
		{
			stream_bytes << std::hex << std::uppercase << std::setfill('0') << std::setw(2 * sizeof(uint8_t)) 
				<< static_cast<unsigned>(inputBytes[i]) << " ";
		}
		return stream_bytes.str();
	}

	std :: string xGetErrnoString()
	{
		// coverity[autosar_cpp14_m19_3_1_violation]
		// coverity[misra_cpp_2008_rule_19_3_1_violation] using errno for logging purposes only
		int lastError = errno;

		char buf[256];
		auto result = strerror_r( lastError, &buf[0], sizeof( buf ) );

#if defined _GNU_SOURCE && !defined __ANDROID__
		// On Linux, there is an issue with libstdc++ that doesn't allow us to use the POSIX compliant
		// strerror_r function (which would require us to define _XOPEN_SOURCE, but since _GNU_SOURCE is
		// always defined, we always get the GNU version):
		if ( result != nullptr )
		{
			return std::string( result );
		}
#else
		if ( result == 0 )
		{
			return std::string( &buf[0] );
		}
#endif
		HVBOARD_LOG_ERROR( "Could not get string for errno: " + std::to_string( lastError ) );
		return std::to_string( lastError );
	}
}

