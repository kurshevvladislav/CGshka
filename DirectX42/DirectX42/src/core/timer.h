#pragma once

#include <cstdint>

namespace engine {
    class Timer {
    public:
        Timer();

        void reset();
        void tick();

        double deltaSeconds() const { return delta; }
        double totalSeconds() const { return total; }
        std::uint64_t frameCount() const { return frames; }

    private:
        std::int64_t frequency = 0;
        std::int64_t lastCounter = 0;
        std::int64_t startCounter = 0;
        double delta = 0.0;
        double total = 0.0;
        std::uint64_t frames = 0;
    };

} // namespace engine