/******************************************************************************

Copyright 2019-2020 Evgeny Gorodetskiy

Licensed under the Apache License, Version 2.0 (the "License"),
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.

*******************************************************************************

FILE: Methane/Timer.hpp
Basic timer for measuring elapsed time since its start time.

******************************************************************************/

#pragma once

#include <chrono>

namespace Methane
{

/// Measures elapsed time from a start time that can be reset or offset.
class Timer
{
public:
    using Clock        = std::chrono::high_resolution_clock;
    using TimePoint    = Clock::time_point;
    using TimeDuration = Clock::duration;

    Timer() = default;

    /// Returns the current start time used for elapsed-time calculations.
    [[nodiscard]] TimePoint    GetStartTime() const noexcept       { return m_start_time; }

    /// Returns the duration between the start time and the current clock time.
    [[nodiscard]] TimeDuration GetElapsedDuration() const noexcept { return Clock::now() - m_start_time; }

    /// Returns elapsed seconds as an unsigned 32-bit integer.
    [[nodiscard]] uint32_t     GetElapsedSecondsU() const noexcept { return GetElapsedSeconds<uint32_t>(); }

    /// Returns elapsed seconds as a double-precision floating-point value.
    [[nodiscard]] double       GetElapsedSecondsD() const noexcept { return GetElapsedSeconds<double>(); }

    /// Returns elapsed seconds as a single-precision floating-point value.
    [[nodiscard]] float        GetElapsedSecondsF() const noexcept { return GetElapsedSeconds<float>(); }

    /// Returns elapsed seconds converted to the requested arithmetic type.
    template<typename T>
    [[nodiscard]] T GetElapsedSeconds() const noexcept
    {
        return std::chrono::duration_cast<std::chrono::duration<T>>(GetElapsedDuration()).count();
    }

    /// Resets the start time to the current clock time.
    void Reset() noexcept
    {
        Reset(Clock::now());
    }

    /// Resets the timer so that the given duration has elapsed at the current time.
    void Reset(TimeDuration duration) noexcept
    {
        Reset(Clock::now() - duration);
    }

    /// Resets the timer so that the given number of seconds has elapsed.
    template<typename T> requires std::is_arithmetic_v<T>
    void ResetToSeconds(T seconds) noexcept
    {
        Reset(std::chrono::duration_cast<TimeDuration>(std::chrono::duration<T>(seconds))); // NOSONAR
    }

protected:
    /// Sets the start time directly.
    void Reset(TimePoint time_point)
    {
        m_start_time = time_point;
    }

private:
    TimePoint m_start_time = Clock::now();
};

} // namespace Methane::Data
