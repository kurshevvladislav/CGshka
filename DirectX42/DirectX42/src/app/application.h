#pragma once

#include "core/timer.h"
#include "input/InputDevice.h"
#include "window/Window.h"

namespace engine {

    class Application {
    public:
        Application(HINSTANCE instance, const wchar_t* title, int width, int height);
        virtual ~Application();

        Application(const Application&) = delete;
        Application& operator=(const Application&) = delete;

        int run();

    protected:
        virtual void onInitialize() {}
        virtual void onResize(int width, int height) { (void)width; (void)height; }
        virtual void onUpdate(double dt) { (void)dt; }
        virtual void onRender();
        virtual void onShutdown() {}

        Window window;
        InputDevice input;
        Timer timer;

    private:
        static constexpr UINT kFramesInFlight = 2;
        static constexpr UINT kSwapChainBufferCount = 2;
        static constexpr DXGI_FORMAT kBackBufferFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
        static constexpr DXGI_FORMAT kDepthResourceFormat = DXGI_FORMAT_R32_TYPELESS;
        static constexpr DXGI_FORMAT kDepthDsvFormat = DXGI_FORMAT_D32_FLOAT;

        void createDxgiFactory();
        void createDevice();
        void logMsaaSupport();
        void createCommandObjects();
        void createSwapChain();
        void createDescriptorHeaps();
        void createRenderTargetViews();
        void createDepthStencil();
        void createViewportAndScissor();
        void createMeshBuffers();
        void createConstantBuffers();
        void createRootSignature();
        void createPipelineState();
        void updateConstants(UINT frameIndex, double totalSeconds);
        void uploadBuffer(const void* data, std::size_t sizeInBytes,
            D3D12_RESOURCE_STATES finalState,
            Microsoft::WRL::ComPtr<ID3D12Resource>& outBuffer);
        void resizeSwapChain(int width, int height);

        void waitForGpu();
        void waitForFenceValue(UINT64 value);

        Microsoft::WRL::ComPtr<IDXGIFactory4> dxgiFactory;
        Microsoft::WRL::ComPtr<ID3D12Device> device;

        Microsoft::WRL::ComPtr<ID3D12CommandQueue> commandQueue;
        Microsoft::WRL::ComPtr<ID3D12CommandAllocator> commandAllocators[kFramesInFlight];
        Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> commandList;
        Microsoft::WRL::ComPtr<ID3D12Fence> fence;

        HANDLE fenceEvent = nullptr;
        UINT64 fenceValue = 0;
        UINT64 frameFenceValues[kSwapChainBufferCount] = {};

        Microsoft::WRL::ComPtr<IDXGISwapChain3> swapChain;
        Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> rtvHeap;
        Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> dsvHeap;
        Microsoft::WRL::ComPtr<ID3D12Resource> backBuffers[kSwapChainBufferCount];
        Microsoft::WRL::ComPtr<ID3D12Resource> depthBuffer;

        UINT rtvDescriptorSize = 0;
        UINT dsvDescriptorSize = 0;
        UINT cbvSrvUavDescriptorSize = 0;

        Microsoft::WRL::ComPtr<ID3D12Resource> vertexBuffer;
        Microsoft::WRL::ComPtr<ID3D12Resource> indexBuffer;
        D3D12_VERTEX_BUFFER_VIEW vertexBufferView{};
        D3D12_INDEX_BUFFER_VIEW indexBufferView{};
        UINT indexCount = 0;

        Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> cbvHeap;
        Microsoft::WRL::ComPtr<ID3D12Resource> constantBuffers[kFramesInFlight];

        Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSignature;
        Microsoft::WRL::ComPtr<ID3D12PipelineState> pipelineState;

        D3D12_VIEWPORT viewport{};
        D3D12_RECT scissorRect{};
    };

} // namespace engine