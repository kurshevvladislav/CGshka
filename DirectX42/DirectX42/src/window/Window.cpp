#include "window/Window.h"

namespace {

    constexpr const wchar_t* kWindowClassName = L"DirectX42WindowClass";

} // namespace

namespace engine {

    Window::Window(HINSTANCE instance, const wchar_t* title, int width, int height)
        : instanceValue(instance),
        widthValue(width),
        heightValue(height) {
        if (!registerWindowClass()) {
            return;
        }
        createWindow(title, width, height);
    }

    Window::~Window() {
        if (windowHandle != nullptr) {
            DestroyWindow(windowHandle);
            windowHandle = nullptr;
        }
        if (instanceValue != nullptr) {
            UnregisterClassW(kWindowClassName, instanceValue);
        }
    }

    bool Window::registerWindowClass() {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);                                                      // размер структуры (windows воспринимает как версию структуры)
        wc.style = CS_HREDRAW | CS_VREDRAW;                                          // стиль класса (при изменении ширины/высоты перерисовывать всё окно, | - побитовое или флагов)
        wc.lpfnWndProc = &Window::windowProc;                                        // указатель на функцию оконной процедуры (эту функцию ОС будет вызывать для каждого окна класса)
        wc.cbClsExtra = 0;                                                           // количество байтов, которые будут выделены после структуры класса окна 
        wc.cbWndExtra = 0;                                                           // количество байтов, которые будут выделены после структуры экземпляра окна
        wc.hInstance = instanceValue;                                                // хэндл к экземпляру приложения (дескриптор .exe)
        wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);                              // хэндл иконки (nullptr - системная иконка, IDI... - стандартная иконка приложения)
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);                                // хэндл курсора (то же самое)
        wc.hbrBackground = reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));    // указания хэндла к кисти, которая задает цвет фона для клиентской области
        wc.lpszMenuName = nullptr;                                                   // меню окна (lpsz - long pointer to zero-terminated string)
        wc.lpszClassName = kWindowClassName;                                         // имя класса окна
        wc.hIconSm = nullptr;                                                        // дескриптор небольшого значка (иконка в углу)

        return RegisterClassExW(&wc) != 0;   // регистрирует класс в ОС и возвращает АТОМ(хз че это, но при успехе он ненулевой)
    }

    bool Window::createWindow(const wchar_t* title, int width, int height) {
        RECT rect{ 0, 0, width, height };  // размер клиентской области. RECT(left, top, right, bot)
        if (!AdjustWindowRectEx(&rect, WS_OVERLAPPEDWINDOW, FALSE, 0)) {             // WS_OV... - стандартное перекрывабщееся окно с заголовком и базовыми кнопками. FALSE - меню нет, 0 - расширенных стилей нет
            return false;
        }

        windowHandle = CreateWindowExW(  // создает окно
            0,                        // расширенный стиль окна
            kWindowClassName,         // имя класса окна
            title,                    // заголовок окна
            WS_OVERLAPPEDWINDOW,      // стиль окна 
            CW_USEDEFAULT,            // X
            CW_USEDEFAULT,            // Y
            rect.right - rect.left,   // nWidth
            rect.bottom - rect.top,   // nHeight
            nullptr,                  // родительское окно
            nullptr,                  // меню
            instanceValue,            // модуль
            this);                    // ОС моложит этот указатель в CREATESTRUCTW::lpCreateParams у WM_CREATE/WM_NCCREATE. Благодаря this оконная процедура узнает, какому объекту Window принадлежит окно

        if (windowHandle == nullptr) {
            return false;
        }

        ShowWindow(windowHandle, SW_SHOW); // Показать окно
        UpdateWindow(windowHandle);
        return true;
    }

    bool Window::processMessages() {
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                return false;
            }
            DispatchMessageW(&msg);
        }
        return true;
    }

    LRESULT CALLBACK Window::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
        Window* self = nullptr;

        if (message == WM_NCCREATE) { 
            const CREATESTRUCTW* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
            self = static_cast<Window*>(create->lpCreateParams);
            self->windowHandle = hwnd;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self)); // записывает в окно hwnd по индексу GWLP... указатель на self
        }
        else {
            self = reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        }

        if (self == nullptr) {
            return DefWindowProcW(hwnd, message, wParam, lParam);
        }

        const LRESULT result = self->handleMessage(message, wParam, lParam);

        if (message == WM_NCDESTROY) {
            self->windowHandle = nullptr;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        }

        return result;
    }

    LRESULT Window::handleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
        switch (message) {
        case WM_SIZE: {
            const int newWidth = LOWORD(lParam);
            const int newHeight = HIWORD(lParam);
            if (newWidth > 0 && newHeight > 0) {
                widthValue = newWidth;
                heightValue = newHeight;
                onResize.Broadcast(newWidth, newHeight);
            }
            return 0;
        }
        case WM_INPUT: {
            onRawInput.Broadcast(reinterpret_cast<HRAWINPUT>(lParam));
            return DefWindowProcW(windowHandle, message, wParam, lParam);
        }
        case WM_CLOSE: {
            DestroyWindow(windowHandle);
            return 0;
        }
        case WM_DESTROY: {
            PostQuitMessage(0);
            return 0;
        }
        default:
            break;
        }

        return DefWindowProcW(windowHandle, message, wParam, lParam);
    }

} // namespace engine