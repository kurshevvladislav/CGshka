#pragma once

#include "framework/framework.h"
#include "framework/Delegates.h"

namespace engine {

    class Window {
    public:
        Window(HINSTANCE instance, const wchar_t* title, int width, int height);
        ~Window();

        Window(const Window&) = delete;
        Window& operator=(const Window&) = delete;

        bool isValid() const { return windowHandle != nullptr; }
        HWND hwnd() const { return windowHandle; }
        int width() const { return widthValue; }
        int height() const { return heightValue; }

        MulticastDelegate<int, int> onResize;
        MulticastDelegate<HRAWINPUT> onRawInput;

        static bool processMessages();

    private:
        static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
        LRESULT handleMessage(UINT message, WPARAM wParam, LPARAM lParam);
        bool registerWindowClass();
        bool createWindow(const wchar_t* title, int width, int height);

        HINSTANCE instanceValue = nullptr;
        HWND windowHandle = nullptr;
        int widthValue = 0;
        int heightValue = 0;
    };

} // namespace engine