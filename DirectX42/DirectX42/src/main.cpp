#include "app/application.h"

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE /*prevInstance*/, PWSTR /*commandLine*/, int /*showCommand*/) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    engine::Application app(instance, L"DirectX42", 800, 600);
    return app.run();
}