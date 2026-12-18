#pragma once

#include "framework/framework.h"
#include "framework/Delegates.h"
#include "input/Keys.h"
#include "math/vec.h"

#include <unordered_set>

namespace engine {

    class InputDevice {
    public:
        struct MouseMoveEventArgs {
            Vec2 Position; 
            Vec2 Offset;   
            int WheelDelta;
        };

        Vec2 MousePosition{};
        Vec2 MouseOffset{};
        int MouseWheelDelta = 0;

        MulticastDelegate<const MouseMoveEventArgs&> MouseMove;

        explicit InputDevice(HWND window);

        InputDevice(const InputDevice&) = delete;
        InputDevice& operator=(const InputDevice&) = delete;

        void handleRawInput(HRAWINPUT rawInput);

        void AddPressedKey(Keys key);
        void RemovePressedKey(Keys key);
        bool IsKeyDown(Keys key) const;

    private:
        void onRawKey(const RAWKEYBOARD& keyboard);
        void onRawMouse(const RAWMOUSE& mouse);

        HWND window = nullptr;
        std::unordered_set<Keys> keys;
    };

} // namespace engine