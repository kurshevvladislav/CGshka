#include "input/InputDevice.h"

#include <vector>

namespace engine {

    InputDevice::InputDevice(HWND window)
        : window(window) {
        RAWINPUTDEVICE devices[2]{};

        devices[0].usUsagePage = 0x01;
        devices[0].usUsage = 0x02;
        devices[0].dwFlags = 0;
        devices[0].hwndTarget = window;

        devices[1].usUsagePage = 0x01;
        devices[1].usUsage = 0x06;
        devices[1].dwFlags = 0;
        devices[1].hwndTarget = window;

        if (RegisterRawInputDevices(devices, 2, sizeof(devices[0])) == FALSE) {
            OutputDebugStringW(L"InputDevice: RegisterRawInputDevices failed\n");
        }
    }

    void InputDevice::handleRawInput(HRAWINPUT rawInput) {
        const UINT headerSize = sizeof(RAWINPUTHEADER);

        UINT size = 0;
        if (GetRawInputData(rawInput, RID_INPUT, nullptr, &size, headerSize) != 0 || size == 0) {
            return;
        }

        std::vector<BYTE> buffer(size);
        if (GetRawInputData(rawInput, RID_INPUT, buffer.data(), &size, headerSize) != size) {
            return;
        }

        const RAWINPUT* raw = reinterpret_cast<const RAWINPUT*>(buffer.data());

        if (raw->header.dwType == RIM_TYPEKEYBOARD) {
            onRawKey(raw->data.keyboard);
        }
        else if (raw->header.dwType == RIM_TYPEMOUSE) {
            onRawMouse(raw->data.mouse);
        }
    }

    void InputDevice::onRawKey(const RAWKEYBOARD& keyboard) {
        const bool released = (keyboard.Flags & RI_KEY_BREAK) != 0;

        Keys key = static_cast<Keys>(keyboard.VKey);
        if (keyboard.MakeCode == 42) { // тут по другому потому что в виндоус VKey у левого и правого шифта 16, а MakeCode отличается
            key = Keys::LeftShift;
        }
        else if (keyboard.MakeCode == 54) {
            key = Keys::RightShift;
        }

        if (released) {
            RemovePressedKey(key);
        }
        else {
            AddPressedKey(key);
        }
    }

    void InputDevice::onRawMouse(const RAWMOUSE& mouse) {
        const USHORT flags = mouse.usButtonFlags;

        if (flags & RI_MOUSE_LEFT_BUTTON_DOWN) {
            AddPressedKey(Keys::LeftButton);
        }
        if (flags & RI_MOUSE_LEFT_BUTTON_UP) {
            RemovePressedKey(Keys::LeftButton);
        }
        if (flags & RI_MOUSE_RIGHT_BUTTON_DOWN) {
            AddPressedKey(Keys::RightButton);
        }
        if (flags & RI_MOUSE_RIGHT_BUTTON_UP) {
            RemovePressedKey(Keys::RightButton);
        }
        if (flags & RI_MOUSE_MIDDLE_BUTTON_DOWN) {
            AddPressedKey(Keys::MiddleButton);
        }
        if (flags & RI_MOUSE_MIDDLE_BUTTON_UP) {
            RemovePressedKey(Keys::MiddleButton);
        }

        int wheelDelta = 0;
        if (flags & RI_MOUSE_WHEEL) {
            wheelDelta = static_cast<short>(mouse.usButtonData);
        }

        POINT cursor{};
        if (GetCursorPos(&cursor)) {
            ScreenToClient(window, &cursor);
        }

        MousePosition = Vec2{ static_cast<float>(cursor.x), static_cast<float>(cursor.y) };
        MouseOffset = Vec2{ static_cast<float>(mouse.lLastX), static_cast<float>(mouse.lLastY) };
        MouseWheelDelta = wheelDelta;

        const MouseMoveEventArgs args{ MousePosition, MouseOffset, MouseWheelDelta };
        MouseMove.Broadcast(args);
    }

    void InputDevice::AddPressedKey(Keys key) {
        keys.insert(key);
    }

    void InputDevice::RemovePressedKey(Keys key) {
        keys.erase(key);
    }

    bool InputDevice::IsKeyDown(Keys key) const {
        return keys.find(key) != keys.end();
    }

} // namespace engine