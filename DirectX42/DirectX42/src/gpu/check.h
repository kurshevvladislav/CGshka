#pragma once

#include "framework/framework.h"

#include <cstdio>
#include <stdexcept>

namespace engine {

    inline void checkHr(HRESULT hr, const wchar_t* what) {
        if (SUCCEEDED(hr)) {
            return;
        }

        wchar_t text[512]{};
        swprintf_s(text, L"DirectX 12 error 0x%08X: %s\n",
            static_cast<unsigned int>(hr), what);
        OutputDebugStringW(text);

        throw std::runtime_error("DirectX 12 call failed");
    }

} // namespace engine