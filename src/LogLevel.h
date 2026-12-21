#pragma once 

#include <string>

namespace HoverBoard
{
	enum class mLogLevel
	{
		Trace,
		Debug,
		Info,
		Warning,
		Error,
		Off
	};

	inline bool 
		xStringToLogLevel(const std::string &level, mLogLevel &outLogLevel)
		{
			if (level == "Trace")
			{
				outLogLevel = mLogLevel::Trace;
				return true;
			}
			else if (level == "Debug")
			{
				outLogLevel = mLogLevel::Debug;
				return true;
			}
			else if (level == "Info")
			{
				outLogLevel = mLogLevel::Info;
				return true;
			}
			else if (level == "Warning")
			{
				outLogLevel = mLogLevel::Warning;
				return true;
			}
			else if (level == "Error")
			{
				outLogLevel = mLogLevel::Error;
				return true;
			}
			else if (level == "Off")
			{
				outLogLevel = mLogLevel::Off;
				return true;
			}
			return false;
		}
}

