/**
 * @author Anurag Maheshwari
 */
#include "FileLogger.h"

#include "CepVersion.h"
#include <iostream>
#include <sys/syscall.h>
#include <cstdint>
#include <unistd.h>
#include <cinttypes>
#include <atomic>
#include <vector>
#include <cstring>

#include <cstdio>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <boost/log/trivial.hpp>
#include <boost/log/utility/setup/file.hpp>
#include <boost/log/utility/setup/common_attributes.hpp>
#include <boost/log/expressions.hpp>

#include <boost/log/sinks/text_file_backend.hpp>
#include <boost/log/core.hpp>
#include <boost/log/sinks.hpp>
#include <boost/filesystem.hpp>
#include <zlib.h>
#include <fstream>

namespace HoverBoard
{

	static const std::string version(VERSION_PROJECT_VERSION);

	std::string FileLogger :: xTimeAsString() const
	{
		return mClock->xCurrentTimeToIsoString();
	}

	struct custom_collector : public boost::log::sinks::file::collector
	{
		private : 
			uint32_t mMaxFiles;
			boost::filesystem::path mTargetPath;
			std::atomic<uint32_t> mStoredFiles{0};

			bool xHonorLimit()
			{
				uint64_t oldestFileTimestamp = UINT64_MAX;
				boost::filesystem::path oldestFileName;
				while( mStoredFiles.load() > mMaxFiles)
				{
					oldestFileTimestamp = UINT64_MAX;
					for( boost::filesystem::directory_iterator it(mTargetPath) , eof; it!= eof; ++it)
					{
						boost::filesystem::path filename = it-> path();
						uint64_t lastUpdatedTimestamp = boost::filesystem::last_write_time(filename);
						if(lastUpdatedTimestamp < oldestFileTimestamp )
						{
							oldestFileTimestamp = lastUpdatedTimestamp;
							oldestFileName = filename;
						}
					}
					if( oldestFileName.empty())
					{
						std::cout << "File count is more than max files but not able to find a file to delete " << std::endl;
						return false ;
					}

					if( boost::filesystem::remove( oldestFileName))
					{
						std::cout << "Removed file: " << oldestFileName.filename() << std::endl;
						mStoredFiles.fetch_sub(1);
					}
					else 
					{
						std::cout << "Not able to remove the file " << oldestFileName.filename() << std::endl;
						return false ;
					}
				}
				return true;
			}

			bool xCompressFile (const boost::filesystem::path &source_path, const boost::filesystem::path &dest_path)
			{
				try
				{
					if (!boost::filesystem::exists(source_path))
					{
						std::cerr << "Source file does not exist: " << source_path << std::endl;
						return false ;
					}
					boost::filesystem::create_directories(dest_path.parent_path());

					std::ifstream source_file( source_path.string(), std::ios_base::in | std::ios_base::binary);
					if(!source_file)
					{
						std::cerr << "Failed to open source file: " << source_path << std::endl;
						return false;
					}

					std::ofstream dest_file(dest_path.string(), std::ios_base::out | std::ios_base::binary);
					if(!dest_file)
					{
						std::cerr << "Failed to open dest file: " << dest_path << std::endl;
						return false;
					}

					// Get the file size 
					std::size_t file_size = boost::filesystem::file_size(source_path);

					//Read the file content
					std::vector<Bytef> input_buffer (file_size);
					source_file.read(reinterpret_cast<char *> (input_buffer.data() ), static_cast<std::streamsize>(file_size));
					source_file.close();

					//Prepare the ouptut buffer 
					std::vector<Bytef> output_buffer (compressBound(static_cast<uLong>(file_size)));

					// Compress the data 
					uLongf compressed_size = static_cast<uLongf>(output_buffer.size());
					int result = compress2(output_buffer.data(),
							&compressed_size,
							input_buffer.data(),
							static_cast<uLong>(file_size),
							Z_BEST_COMPRESSION);
					if (result != Z_OK)
					{
						std::cerr << "Compression failed with the error code: " << result << std::endl;
						return false ;
					}

					// Output the compressed data to the destination file
					dest_file.write(reinterpret_cast<const char*>(output_buffer.data()), compressed_size);
					dest_file.close();
					std::cout << "Successfully compressed " << source_path << " to " << dest_path << std::endl;
					std::cout << "Original size: " << boost::filesystem::file_size( source_path ) << " bytes" << std::endl;
					std::cout << "Compressed size: " << boost::filesystem::file_size( dest_path ) << " bytes" << std::endl;

					return true;
				}
				catch (const std::exception &e)
				{
					std::cerr << "Error Compression file: " << e.what() << std::endl;
					return false ;
				}
			}
		public :
			struct params
			{
				uint32_t max_files_count;
				uint32_t rotation_size_mb_value;
				boost::filesystem::path target_path;

				params()
					: max_files_count(10), rotation_size_mb_value(5)
				{}
				params &max_files(uint32_t file_count)
				{
					max_files_count = file_count;
					return *this;
				}
				params &rotation_size_mb(uint32_t value)
				{
					rotation_size_mb_value = value;
					return *this ;
				}

				params &target (const std::string &path)
				{
					target_path = boost::filesystem::path(path);
					return *this ;
				}
			};

			explicit custom_collector (const params &ip = params())
				: mMaxFiles(ip.max_files_count),
				mTargetPath(ip.target_path)
		{}
			void store_file (const boost::filesystem::path &path) override
			{
				std::cout << "This is from FileLogger - vStoreFile called " << std::endl;
				auto now = std::chrono::system_clock::now();
				std::time_t now_c = std::chrono::system_clock::to_time_t(now);
				std::tm now_tm;
				if (localtime_r(&now_c, &now_tm) == nullptr) {
					std::cerr << "Error: localtime_r failed to format time." << std::endl;
					std::memset(&now_tm, 0, sizeof(now_tm));
				}
				char buffer[80] ;
				// Buffer to hold the formatted string 
				// %Y: Year (4 digits)
				// %m: Month (01-12)
				// %d: Day of month (01-31)
				// %H: Hour (00-23)
				// %M: Minute (00-59)
				// %S: Second (00-60) - allows for leap seconds
				if (std::strftime(buffer, sizeof(buffer), "%Y-%m-%d_%H-%M-%S", &now_tm) == 0) {
					std::cerr << "Error: strftime failed to format time." << std::endl;
				}

				boost::filesystem::path dest_path( mTargetPath.string() + "/" + path.stem().string() + "-" + buffer + path.extension().string() + ".zz" );

				if ( xCompressFile( path, dest_path ) )
				{
					mStoredFiles.fetch_add(1);
					boost::filesystem::remove( path );
				}
				xHonorLimit();
			}

			bool is_in_storage(const boost::filesystem::path &file_name) const override
			{
				std::cout << "This is from FileLogger" << " - " << "is_in_storage called" << std::endl;
				return true;
			}
			boost::log::sinks::file::scan_result scan_for_files(boost::log::sinks::file::scan_method method, 
					const boost::filesystem::path &pattern) override
			{
				std::cout << "This is from FileLogger" << " - " << "xScanForFiles called" << std::endl;
				std::cout << "Scan method: " << method << std::endl;
				std::cout << "Pattern: " << pattern.string() << std::endl;
				if( !boost::filesystem::exists( mTargetPath ) )
				{
					try
					{
						boost::filesystem::create_directories( mTargetPath );
					}
					catch( ... )
					{
						std::cout<<"Not able to create a persistency folder";
						return boost::log::sinks::file::scan_result();
					}
				}
				mStoredFiles.store(0);
				for(boost::filesystem::directory_iterator it( mTargetPath ), eof; it != eof; ++it)
				{
					std::cout << "File: " << it->path().filename() << std::endl;
					mStoredFiles.fetch_add(1);
				}
				std::cout << "There are totally " << mStoredFiles.load() << " files" << std::endl;
				return boost::log::sinks::file::scan_result();
			}
	};

	FileLogger :: FileLogger(const std::string &partitionPath, uint32_t maxFiles, uint32_t rotationSizeMb,
			const std::string &log_name, mLogLevel level, std::shared_ptr<const Clock> clock)
		: mClock(std::move(clock)), mLevel(level)
	{
		typedef boost::log::sinks::asynchronous_sink<boost::log::sinks::text_file_backend> text_sink;
		boost::shared_ptr<text_sink> sink = boost::make_shared<text_sink>(
				boost::log::keywords::file_name = partitionPath + "/" + log_name,
				boost::log::keywords::rotation_size = rotationSizeMb * 1024 * 1024,
				boost::log::keywords::format = (
					boost::log::expressions::stream
					<< "[" << boost::log::trivial::severity << "]"
					<< boost::log::expressions::smessage
					),
				boost::log::keywords::open_mode = std::ios::app
				);
		boost::shared_ptr<custom_collector> cf = boost::make_shared<custom_collector> (
				custom_collector::params().max_files(maxFiles).target(partitionPath + "/" + "log_archive"));
		sink -> locked_backend() -> set_file_collector(cf);
		sink -> locked_backend() -> scan_for_files();
		sink -> locked_backend() -> auto_flush(true);

		// Keep a handle to the sink so the destructor can re-lock its
		// backend and detach the collector before shutdown (see
		// ~FileLogger). Otherwise every clean shutdown - not just a true
		// size-triggered rotation - hands the still-active log file to
		// the collector, which archives and compresses it, leaving no
		// plain log_name file behind.
		mSink = sink;

		boost::log::core::get() -> add_sink(sink);

		boost::log::add_common_attributes();
	}

	FileLogger :: ~FileLogger()
	{
		std::cout << "This is from FileLogger - Destructor called " << std::endl;
		try
		{
			// Detach the collector first: Boost.Log hands the currently-open
			// file to the collector whenever the backend closes it, whether
			// that close is a genuine size-triggered rotation or just this
			// destructor tearing the sink down. Clearing the collector here
			// means shutdown just closes log_name as a plain file - it stays
			// on disk to be reopened (append mode) on the next run. Any
			// rotation that already happened *during* this process's
			// lifetime (because the file actually hit rotationSizeMb) still
			// went through the collector normally, before we get here.
			if (mSink)
			{
				mSink -> locked_backend() -> set_file_collector(boost::shared_ptr<boost::log::sinks::file::collector>());
			}
			boost::log::core::get() -> flush();
			boost::log::core::get() -> remove_all_sinks();
			boost::log::core::get() -> set_logging_enabled(false);
		}
		catch(...)
		{
			std::cout << "Error while cleaning up" << std::endl;
		}
	}
	void FileLogger :: vLogMessage( mLogLevel level , const std::string &filename, const uint32_t lineNumber,
			const std::string &function , const std::string &logEntry)
	{
		// FIX: was gated on a module-global (`fSystemWideLogLevel`) that
		// nothing ever set. Now gated on the instance's own injected
		// threshold, consistent with ConsoleLogger.
		if( level >= mLevel)
		{
			std::lock_guard<std::mutex> lock(mLogMutex);
			std::snprintf(mBuffer.data(), mBuffer.size(), "[Thread: %" PRIu64 "][%s] [%s] [%s:%" PRIu32 "] [%s()]: [%s]", xCurrentThreadId(), xTimeAsString().c_str(), version.c_str(), filename.c_str(), lineNumber, function.c_str(), logEntry.c_str());
			switch (level)
			{
				case mLogLevel::Info:
					BOOST_LOG_TRIVIAL(info) << mBuffer.data();
					break;
				case mLogLevel::Error:
					BOOST_LOG_TRIVIAL(error) << mBuffer.data();
					break;
				case mLogLevel::Trace:
					BOOST_LOG_TRIVIAL(trace) << mBuffer.data();
					break;
				case mLogLevel::Warning:
					BOOST_LOG_TRIVIAL(warning) << mBuffer.data();
					break;
				case mLogLevel::Debug:
					BOOST_LOG_TRIVIAL(debug) << mBuffer.data();
					break;
				default:
					break;
			}
		}
	}

	void FileLogger :: vFlush()
	{

		std::cout << "This is from FileLogger" << " - " << "Flushed from buffer" << std::endl;
		boost::log::core::get()->flush();
	}
	uint64_t FileLogger :: xCurrentThreadId()
	{
		return static_cast<uint64_t>( syscall (SYS_gettid));
	}
}

