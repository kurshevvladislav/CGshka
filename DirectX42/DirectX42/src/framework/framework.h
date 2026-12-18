#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <windowsx.h>

#include <DirectXMath.h>

#include <d3d12.h>        // типы и функции DirectX 12. ID3D12Device, ...Resource, ...CommandQueue это отсюда
#include <dxgi1_4.h>      // DirectX Graphics Infrastructure. Приколы для графики, swapchain тут
#include <wrl/client.h>   // Windows Runtime Library. Для Microsoft::WRL::ComPtr<T>. Это умный указатель для COM-интерфейсов(Component Object Model)

#include <cstddef>
#include <cstdint>