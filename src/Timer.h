
#pragma once

#include <chrono>

namespace HoverBoard
{
		class Timer
		{
			public:
				using Clock = std::chrono::steady_clock;
				using Duration = Clock::duration;
				using DurationMs = std::chrono::milliseconds;
				using TimePoint = Clock::time_point;

				/**
				 * @brief Default constructor, all internal counters will be reset.
				 */
				Timer();

				/**
				 * @brief Resets the timer counter.
				 */
				void vReset();

				/**
				 *  @brief Pauses tick counting.
				 */
				void vPause();

				/**
				 * @brief Resumes tick counting.
				 */
				void vResume();

				/**
				 * @brief Checks if the timer is running.
				 * @return True if running, false if paused
				 */
				bool xIsTimerRunning() const;

				/**
				 * @brief Get elapsed duration in ms.
				 * @return Duration in ms.
				 */
				DurationMs xGetElapsedMs() const;

				/**
				 * @brief Get elapsed duration in seconds.
				 * @return Duration in seconds.
				 */
				double xGetElapsedSeconds() const;

			private:
				/**
				 * @brief Get elapsed duration in nanonseconds.( Default Chrono implementation )
				 * @return Chrono Duration object.
				 */
				Duration xGetElapsed() const;

				TimePoint mStart;
				TimePoint mResume;
				Duration mElapsed;
				bool mIsTimerRunning;
		};

		inline Timer::Timer()
		{
			vReset();
		}

		inline void
			Timer::vReset()
			{
				mStart = Clock::now();
				mResume = mStart;
				mElapsed = Duration{ 0 };
				mIsTimerRunning = true;
			}

		inline void
			Timer::vPause()
			{
				if ( !mIsTimerRunning )
				{
					return;
				}

				mIsTimerRunning = false;
				mElapsed += Clock::now() - mResume;
			}

		inline void
			Timer::vResume()
			{
				if ( mIsTimerRunning )
				{
					return;
				}
				mIsTimerRunning = true;
				mResume = Clock::now();
			}

		inline bool
			Timer::xIsTimerRunning() const
			{
				return mIsTimerRunning;
			}

		inline Timer::Duration
			Timer::xGetElapsed() const
			{
				return mIsTimerRunning ? mElapsed + Clock::now() - mResume : mElapsed;
			}

		inline Timer::DurationMs
			Timer::xGetElapsedMs() const
			{
				return std::chrono::duration_cast<DurationMs>( xGetElapsed() );
			}

		inline double
			Timer::xGetElapsedSeconds() const
			{
				return std::chrono::duration<double>( xGetElapsed() ).count();
			}

} 

