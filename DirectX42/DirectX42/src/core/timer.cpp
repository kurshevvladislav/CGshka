#include "core/timer.h"

#include "framework/framework.h"

namespace engine {

    Timer::Timer() {
        LARGE_INTEGER freq{};
        QueryPerformanceFrequency(&freq);
        frequency = freq.QuadPart;
        reset();
    }

    void Timer::reset() {
        LARGE_INTEGER now{};
        QueryPerformanceCounter(&now);
        startCounter = now.QuadPart;
        lastCounter = now.QuadPart;
        delta = 0.0;
        total = 0.0;
        frames = 0;
    }

    void Timer::tick() {
        LARGE_INTEGER now{};
        QueryPerformanceCounter(&now);
        const std::int64_t current = now.QuadPart;

        delta = static_cast<double>(current - lastCounter) / static_cast<double>(frequency);
        total = static_cast<double>(current - startCounter) / static_cast<double>(frequency);

        lastCounter = current;
        frames++;
    }

} // namespace engine