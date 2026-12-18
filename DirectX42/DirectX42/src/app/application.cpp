#include "app/application.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "gpu/check.h"
#include "gpu/frame_constants.h"
#include "gpu/mesh.h"
#include "io/obj_loader.h"
#include "input/Keys.h"

using namespace DirectX;

namespace {

#ifdef _DEBUG
    void enableD3D12DebugLayer() {
        Microsoft::WRL::ComPtr<ID3D12Debug> debug;
        if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debug)))) {
            debug->EnableDebugLayer();
            OutputDebugStringW(L"D3D12 debug layer: enabled\n");
        }
        else {
            OutputDebugStringW(L"D3D12 debug layer: not available\n");
        }
    }
#endif

    std::vector<char> readFile(const char* path) {
        std::ifstream file(path, std::ios::binary);
        if (!file) {
            throw std::runtime_error(std::string("Cannot open ") + path);
        }

        file.seekg(0, std::ios::end);
        const std::streamsize size = file.tellg();
        file.seekg(0, std::ios::beg);

        std::vector<char> data(static_cast<std::size_t>(size));
        if (!file.read(data.data(), size)) {
            throw std::runtime_error(std::string("Cannot read ") + path);
        }
        return data;
    }

} // namespace

namespace engine {

    Application::Application(HINSTANCE instance, const wchar_t* title, int width, int height)
        : window(instance, title, width, height),
        input(window.isValid() ? window.hwnd() : nullptr),
        timer() {
        if (!window.isValid()) {
            return;
        }

        window.onResize.AddLambda([this](int w, int h) {
            resizeSwapChain(w, h);
            onResize(w, h);
            });

        window.onRawInput.AddLambda([this](HRAWINPUT rawInput) {
            input.handleRawInput(rawInput);
            });
    }

    Application::~Application() {
        if (commandQueue.Get() != nullptr && fence.Get() != nullptr) {
            waitForGpu();
        }
        if (fenceEvent != nullptr) {
            CloseHandle(fenceEvent);
            fenceEvent = nullptr;
        }
    }

    int Application::run() {
        if (!window.isValid()) {
            OutputDebugStringW(L"Window creation failed\n");
            return 1;
        }

#ifdef _DEBUG
        enableD3D12DebugLayer();
#endif

        createDxgiFactory();
        createDevice();
        logMsaaSupport();

        createCommandObjects();

        createSwapChain();
        createDescriptorHeaps();
        createRenderTargetViews();
        createDepthStencil();
        createViewportAndScissor();
        OutputDebugStringW(L"Swap chain and render targets: OK\n");
        createMeshBuffers();
        createConstantBuffers();
        createRootSignature();
        createPipelineState();

        onInitialize();

        while (Window::processMessages()) {
            timer.tick();
            const double dt = timer.deltaSeconds();

            if (input.IsKeyDown(Keys::Escape)) {
                PostMessageW(window.hwnd(), WM_CLOSE, 0, 0);
            }

            onUpdate(dt);
            onRender();
        }

        onShutdown();
        return 0;
    }

    void Application::createDxgiFactory() {
        checkHr(CreateDXGIFactory2(0, IID_PPV_ARGS(&dxgiFactory)), L"CreateDXGIFactory2");
    }

    void Application::createDevice() {
        for (UINT index = 0; ; index++) {
            Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
            if (dxgiFactory->EnumAdapters1(index, &adapter) == DXGI_ERROR_NOT_FOUND) {
                break;
            }

            DXGI_ADAPTER_DESC1 desc{};
            adapter->GetDesc1(&desc);

            if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) {
                continue;
            }

            if (SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&device)))) {
                OutputDebugStringW(L"Adapter: ");
                OutputDebugStringW(desc.Description);
                OutputDebugStringW(L"\n");
                return;
            }
        }

        Microsoft::WRL::ComPtr<IDXGIAdapter> warpAdapter;
        checkHr(dxgiFactory->EnumWarpAdapter(IID_PPV_ARGS(&warpAdapter)), L"EnumWarpAdapter");
        checkHr(D3D12CreateDevice(warpAdapter.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&device)),
            L"D3D12CreateDevice(WARP)");
        OutputDebugStringW(L"Adapter: WARP (software)\n");
    }

    void Application::logMsaaSupport() {
        D3D12_FEATURE_DATA_MULTISAMPLE_QUALITY_LEVELS levels{};
        levels.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        levels.SampleCount = 4;

        const HRESULT hr = device->CheckFeatureSupport(
            D3D12_FEATURE_MULTISAMPLE_QUALITY_LEVELS, &levels, sizeof(levels));

        wchar_t text[128]{};
        if (SUCCEEDED(hr) && levels.NumQualityLevels > 0) {
            swprintf_s(text, L"MSAA 4x: supported (%u quality level(s))\n", levels.NumQualityLevels);
        }
        else {
            swprintf_s(text, L"MSAA 4x: not supported\n");
        }
        OutputDebugStringW(text);
    }

    void Application::createCommandObjects() {
        D3D12_COMMAND_QUEUE_DESC queueDesc{};
        queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
        queueDesc.Priority = D3D12_COMMAND_QUEUE_PRIORITY_NORMAL;
        queueDesc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;
        queueDesc.NodeMask = 0;

        checkHr(device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&commandQueue)),
            L"CreateCommandQueue");

        for (UINT i = 0; i < kFramesInFlight; i++) {
            checkHr(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
                IID_PPV_ARGS(&commandAllocators[i])),
                L"CreateCommandAllocator");
        }

        checkHr(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT,
            commandAllocators[0].Get(), nullptr, IID_PPV_ARGS(&commandList)),
            L"CreateCommandList");

        checkHr(commandList->Close(), L"CommandList::Close");

        checkHr(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)),
            L"CreateFence");

        fenceEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (fenceEvent == nullptr) {
            throw std::runtime_error("CreateEventW failed");
        }
    }

    void Application::createSwapChain() {
        DXGI_SWAP_CHAIN_DESC1 desc{};
        desc.Width = static_cast<UINT>(window.width());
        desc.Height = static_cast<UINT>(window.height());
        desc.Format = kBackBufferFormat;
        desc.Stereo = FALSE;
        desc.SampleDesc.Count = 1;
        desc.SampleDesc.Quality = 0;
        desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.BufferCount = kSwapChainBufferCount;
        desc.Scaling = DXGI_SCALING_STRETCH;
        desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        desc.AlphaMode = DXGI_ALPHA_MODE_UNSPECIFIED;
        desc.Flags = 0;

        Microsoft::WRL::ComPtr<IDXGISwapChain1> swapChain1;
        checkHr(dxgiFactory->CreateSwapChainForHwnd(
            commandQueue.Get(), window.hwnd(), &desc, nullptr, nullptr, &swapChain1),
            L"CreateSwapChainForHwnd");

        checkHr(swapChain1->QueryInterface(IID_PPV_ARGS(&swapChain)), L"QueryInterface(IDXGISwapChain3)");

        checkHr(dxgiFactory->MakeWindowAssociation(window.hwnd(), DXGI_MWA_NO_ALT_ENTER),
            L"MakeWindowAssociation");
    }

    void Application::createDescriptorHeaps() {
        rtvDescriptorSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
        dsvDescriptorSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
        cbvSrvUavDescriptorSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

        D3D12_DESCRIPTOR_HEAP_DESC rtvHeapDesc{};
        rtvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
        rtvHeapDesc.NumDescriptors = kSwapChainBufferCount;
        rtvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
        rtvHeapDesc.NodeMask = 0;
        checkHr(device->CreateDescriptorHeap(&rtvHeapDesc, IID_PPV_ARGS(&rtvHeap)),
            L"CreateDescriptorHeap(RTV)");

        D3D12_DESCRIPTOR_HEAP_DESC dsvHeapDesc{};
        dsvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
        dsvHeapDesc.NumDescriptors = 1;
        dsvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
        dsvHeapDesc.NodeMask = 0;
        checkHr(device->CreateDescriptorHeap(&dsvHeapDesc, IID_PPV_ARGS(&dsvHeap)),
            L"CreateDescriptorHeap(DSV)");
    }

    void Application::createRenderTargetViews() {
        D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = rtvHeap->GetCPUDescriptorHandleForHeapStart();

        for (UINT i = 0; i < kSwapChainBufferCount; i++) {
            checkHr(swapChain->GetBuffer(i, IID_PPV_ARGS(&backBuffers[i])), L"SwapChain::GetBuffer");
            device->CreateRenderTargetView(backBuffers[i].Get(), nullptr, rtvHandle);
            rtvHandle.ptr += rtvDescriptorSize;
        }
    }

    void Application::createDepthStencil() {
        D3D12_HEAP_PROPERTIES heapProps{};
        heapProps.Type = D3D12_HEAP_TYPE_DEFAULT;
        heapProps.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN;
        heapProps.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN;
        heapProps.CreationNodeMask = 1;
        heapProps.VisibleNodeMask = 1;

        D3D12_RESOURCE_DESC depthDesc{};
        depthDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        depthDesc.Alignment = 0;
        depthDesc.Width = static_cast<UINT64>(window.width());
        depthDesc.Height = static_cast<UINT>(window.height());
        depthDesc.DepthOrArraySize = 1;
        depthDesc.MipLevels = 1;
        depthDesc.Format = kDepthResourceFormat;
        depthDesc.SampleDesc.Count = 1;
        depthDesc.SampleDesc.Quality = 0;
        depthDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
        depthDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;

        D3D12_CLEAR_VALUE clearValue{};
        clearValue.Format = kDepthDsvFormat;
        clearValue.DepthStencil.Depth = 1.0f;
        clearValue.DepthStencil.Stencil = 0;

        checkHr(device->CreateCommittedResource(&heapProps, D3D12_HEAP_FLAG_NONE,
            &depthDesc, D3D12_RESOURCE_STATE_DEPTH_WRITE, &clearValue,
            IID_PPV_ARGS(&depthBuffer)),
            L"CreateCommittedResource(depth)");

        D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc{};
        dsvDesc.Format = kDepthDsvFormat;
        dsvDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
        dsvDesc.Flags = D3D12_DSV_FLAG_NONE;
        dsvDesc.Texture2D.MipSlice = 0;

        device->CreateDepthStencilView(depthBuffer.Get(), &dsvDesc,
            dsvHeap->GetCPUDescriptorHandleForHeapStart());
    }

    void Application::createViewportAndScissor() {
        viewport.TopLeftX = 0.0f;
        viewport.TopLeftY = 0.0f;
        viewport.Width = static_cast<float>(window.width());
        viewport.Height = static_cast<float>(window.height());
        viewport.MinDepth = 0.0f;
        viewport.MaxDepth = 1.0f;

        scissorRect.left = 0;
        scissorRect.top = 0;
        scissorRect.right = window.width();
        scissorRect.bottom = window.height();
    }

    void Application::uploadBuffer(const void* data, std::size_t sizeInBytes,
        D3D12_RESOURCE_STATES finalState,
        Microsoft::WRL::ComPtr<ID3D12Resource>& outBuffer) {
        const UINT64 alignedSize = (static_cast<UINT64>(sizeInBytes) + 255) & ~static_cast<UINT64>(255);

        D3D12_HEAP_PROPERTIES defaultHeap{};
        defaultHeap.Type = D3D12_HEAP_TYPE_DEFAULT;

        D3D12_RESOURCE_DESC desc{};
        desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        desc.Alignment = 0;
        desc.Width = alignedSize;
        desc.Height = 1;
        desc.DepthOrArraySize = 1;
        desc.MipLevels = 1;
        desc.Format = DXGI_FORMAT_UNKNOWN;
        desc.SampleDesc.Count = 1;
        desc.SampleDesc.Quality = 0;
        desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        desc.Flags = D3D12_RESOURCE_FLAG_NONE;

        checkHr(device->CreateCommittedResource(&defaultHeap, D3D12_HEAP_FLAG_NONE, &desc,
            D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(&outBuffer)),
            L"CreateCommittedResource(buffer)");

        D3D12_HEAP_PROPERTIES uploadHeap{};
        uploadHeap.Type = D3D12_HEAP_TYPE_UPLOAD;

        Microsoft::WRL::ComPtr<ID3D12Resource> uploadResource;
        checkHr(device->CreateCommittedResource(&uploadHeap, D3D12_HEAP_FLAG_NONE, &desc,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&uploadResource)),
            L"CreateCommittedResource(upload)");

        void* mapped = nullptr;
        checkHr(uploadResource->Map(0, nullptr, &mapped), L"Map(upload)");
        memcpy(mapped, data, sizeInBytes);
        uploadResource->Unmap(0, nullptr);

        checkHr(commandList->Reset(commandAllocators[0].Get(), nullptr), L"CommandList::Reset");

        D3D12_RESOURCE_BARRIER toCopyDest{};
        toCopyDest.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        toCopyDest.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
        toCopyDest.Transition.pResource = outBuffer.Get();
        toCopyDest.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        toCopyDest.Transition.StateBefore = D3D12_RESOURCE_STATE_COMMON;
        toCopyDest.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST;
        commandList->ResourceBarrier(1, &toCopyDest);

        commandList->CopyBufferRegion(outBuffer.Get(), 0, uploadResource.Get(), 0, sizeInBytes);

        D3D12_RESOURCE_BARRIER toFinal{};
        toFinal.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        toFinal.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
        toFinal.Transition.pResource = outBuffer.Get();
        toFinal.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        toFinal.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
        toFinal.Transition.StateAfter = finalState;
        commandList->ResourceBarrier(1, &toFinal);

        checkHr(commandList->Close(), L"CommandList::Close");

        ID3D12CommandList* lists[] = { commandList.Get() };
        commandQueue->ExecuteCommandLists(1, lists);

        waitForGpu();
    }

    void Application::createMeshBuffers() {
        Mesh model;
        if (!loadObj("assets/african_head.obj", model) || model.indices.empty()) {
            throw std::runtime_error("Failed to load assets/african_head.obj");
        }

        if (!meshHasNormals(model)) {
            computeVertexNormals(model);
        }

        MeshData mesh;
        mesh.vertices.reserve(model.vertices.size());
        for (const MeshVertex& source : model.vertices) {
            Vertex vertex;
            vertex.position = XMFLOAT3{ source.position.x, source.position.y, source.position.z };
            vertex.normal = XMFLOAT3{ source.normal.x, source.normal.y, source.normal.z };
            mesh.vertices.push_back(vertex);
        }
        mesh.indices = model.indices;

        uploadBuffer(mesh.vertices.data(), mesh.vertices.size() * sizeof(Vertex),
            D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER, vertexBuffer);

        uploadBuffer(mesh.indices.data(), mesh.indices.size() * sizeof(std::uint32_t),
            D3D12_RESOURCE_STATE_INDEX_BUFFER, indexBuffer);

        vertexBufferView.BufferLocation = vertexBuffer->GetGPUVirtualAddress();
        vertexBufferView.SizeInBytes = static_cast<UINT>(mesh.vertices.size() * sizeof(Vertex));
        vertexBufferView.StrideInBytes = sizeof(Vertex);

        indexBufferView.BufferLocation = indexBuffer->GetGPUVirtualAddress();
        indexBufferView.SizeInBytes = static_cast<UINT>(mesh.indices.size() * sizeof(std::uint32_t));
        indexBufferView.Format = DXGI_FORMAT_R32_UINT;

        indexCount = static_cast<UINT>(mesh.indices.size());

        wchar_t text[128]{};
        swprintf_s(text, L"Mesh buffers created: %zu vertices, %zu indices\n",
            mesh.vertices.size(), mesh.indices.size());
        OutputDebugStringW(text);
    }

    void Application::createConstantBuffers() {
        D3D12_DESCRIPTOR_HEAP_DESC heapDesc{};
        heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        heapDesc.NumDescriptors = kFramesInFlight;
        heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        heapDesc.NodeMask = 0;
        checkHr(device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&cbvHeap)),
            L"CreateDescriptorHeap(CBV)");

        D3D12_HEAP_PROPERTIES uploadHeap{};
        uploadHeap.Type = D3D12_HEAP_TYPE_UPLOAD;

        D3D12_RESOURCE_DESC desc{};
        desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        desc.Alignment = 0;
        desc.Width = sizeof(FrameConstants);
        desc.Height = 1;
        desc.DepthOrArraySize = 1;
        desc.MipLevels = 1;
        desc.Format = DXGI_FORMAT_UNKNOWN;
        desc.SampleDesc.Count = 1;
        desc.SampleDesc.Quality = 0;
        desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        desc.Flags = D3D12_RESOURCE_FLAG_NONE;

        for (UINT i = 0; i < kFramesInFlight; i++) {
            checkHr(device->CreateCommittedResource(&uploadHeap, D3D12_HEAP_FLAG_NONE, &desc,
                D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                IID_PPV_ARGS(&constantBuffers[i])),
                L"CreateCommittedResource(constant buffer)");

            D3D12_CONSTANT_BUFFER_VIEW_DESC cbvDesc{};
            cbvDesc.BufferLocation = constantBuffers[i]->GetGPUVirtualAddress();
            cbvDesc.SizeInBytes = sizeof(FrameConstants);

            D3D12_CPU_DESCRIPTOR_HANDLE cbvHandle = cbvHeap->GetCPUDescriptorHandleForHeapStart();
            cbvHandle.ptr += static_cast<SIZE_T>(i) * cbvSrvUavDescriptorSize;
            device->CreateConstantBufferView(&cbvDesc, cbvHandle);
        }

        OutputDebugStringW(L"Constant buffers (CBV): OK\n");
    }

    void Application::updateConstants(UINT frameIndex, double totalSeconds) {
        const float time = static_cast<float>(totalSeconds);

        const XMMATRIX world = XMMatrixRotationY(time);

        const XMVECTOR eye = XMVectorSet(0.0f, 0.3f, 3.0f, 1.0f);
        const XMVECTOR target = XMVectorSet(0.0f, 0.0f, 0.0f, 1.0f);
        const XMVECTOR up = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);

        const float aspect = static_cast<float>(window.width()) / static_cast<float>(window.height());
        const XMMATRIX view = XMMatrixLookAtRH(eye, target, up);
        const XMMATRIX projection = XMMatrixPerspectiveFovRH(XMConvertToRadians(45.0f), aspect, 0.1f, 100.0f);
        const XMMATRIX viewProjection = XMMatrixMultiply(view, projection);

        FrameConstants constants{};
        XMStoreFloat4x4(&constants.world, world);
        XMStoreFloat4x4(&constants.viewProjection, viewProjection);

        constants.cameraPosition = XMFLOAT3{ 0.0f, 0.3f, 3.0f };
        constants.lightDirection = XMFLOAT3{ -0.4f, -1.0f, -0.6f };
        constants.lightColor = XMFLOAT4{ 1.0f, 1.0f, 1.0f, 1.0f };
        constants.ambientColor = XMFLOAT4{ 0.12f, 0.12f, 0.16f, 1.0f };
        constants.albedo = XMFLOAT4{ 0.85f, 0.70f, 0.60f, 1.0f };
        constants.material = XMFLOAT4{ 1.0f, 1.0f, 0.5f, 32.0f };

        void* mapped = nullptr;
        checkHr(constantBuffers[frameIndex]->Map(0, nullptr, &mapped), L"Map(constant buffer)");
        memcpy(mapped, &constants, sizeof(constants));
        constantBuffers[frameIndex]->Unmap(0, nullptr);
    }

    void Application::createRootSignature() {
        D3D12_DESCRIPTOR_RANGE cbvRange{};
        cbvRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_CBV;
        cbvRange.NumDescriptors = 1;
        cbvRange.BaseShaderRegister = 0;     // b0
        cbvRange.RegisterSpace = 0;
        cbvRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

        D3D12_ROOT_PARAMETER param{};
        param.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        param.DescriptorTable.NumDescriptorRanges = 1;
        param.DescriptorTable.pDescriptorRanges = &cbvRange;
        param.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

        D3D12_ROOT_SIGNATURE_DESC desc{};
        desc.NumParameters = 1;
        desc.pParameters = &param;
        desc.NumStaticSamplers = 0;
        desc.pStaticSamplers = nullptr;
        desc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

        Microsoft::WRL::ComPtr<ID3DBlob> signature;
        Microsoft::WRL::ComPtr<ID3DBlob> error;

        const HRESULT hr = D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &signature, &error);
        if (FAILED(hr)) {
            if (error.Get() != nullptr) {
                OutputDebugStringA(static_cast<const char*>(error->GetBufferPointer()));
            }
            checkHr(hr, L"D3D12SerializeRootSignature");
        }

        checkHr(device->CreateRootSignature(0, signature->GetBufferPointer(), signature->GetBufferSize(),
            IID_PPV_ARGS(&rootSignature)),
            L"CreateRootSignature");

        OutputDebugStringW(L"Root signature: OK\n");
    }

    void Application::createPipelineState() {
        const std::vector<char> vertexShader = readFile("shaders/VertexShader.cso");
        const std::vector<char> pixelShader = readFile("shaders/PixelShader.cso");

        D3D12_BLEND_DESC blendDesc{};
        blendDesc.AlphaToCoverageEnable = FALSE;
        blendDesc.IndependentBlendEnable = FALSE;
        blendDesc.RenderTarget[0].BlendEnable = FALSE;
        blendDesc.RenderTarget[0].LogicOpEnable = FALSE;
        blendDesc.RenderTarget[0].SrcBlend = D3D12_BLEND_ONE;
        blendDesc.RenderTarget[0].DestBlend = D3D12_BLEND_ZERO;
        blendDesc.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
        blendDesc.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_ONE;
        blendDesc.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_ZERO;
        blendDesc.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;
        blendDesc.RenderTarget[0].LogicOp = D3D12_LOGIC_OP_NOOP;
        blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;

        D3D12_RASTERIZER_DESC rasterizerDesc{};
        rasterizerDesc.FillMode = D3D12_FILL_MODE_SOLID;
        rasterizerDesc.CullMode = D3D12_CULL_MODE_BACK;
        rasterizerDesc.FrontCounterClockwise = TRUE;   // лицевые — против часовой
        rasterizerDesc.DepthBias = 0;
        rasterizerDesc.DepthBiasClamp = 0.0f;
        rasterizerDesc.SlopeScaledDepthBias = 0.0f;
        rasterizerDesc.DepthClipEnable = TRUE;
        rasterizerDesc.MultisampleEnable = FALSE;
        rasterizerDesc.AntialiasedLineEnable = FALSE;
        rasterizerDesc.ForcedSampleCount = 0;
        rasterizerDesc.ConservativeRaster = D3D12_CONSERVATIVE_RASTERIZATION_MODE_OFF;

        D3D12_DEPTH_STENCIL_DESC depthStencilDesc{};
        depthStencilDesc.DepthEnable = TRUE;
        depthStencilDesc.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
        depthStencilDesc.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
        depthStencilDesc.StencilEnable = FALSE;
        depthStencilDesc.StencilReadMask = 0xFF;
        depthStencilDesc.StencilWriteMask = 0xFF;
        depthStencilDesc.FrontFace.StencilFailOp = D3D12_STENCIL_OP_KEEP;
        depthStencilDesc.FrontFace.StencilDepthFailOp = D3D12_STENCIL_OP_KEEP;
        depthStencilDesc.FrontFace.StencilPassOp = D3D12_STENCIL_OP_KEEP;
        depthStencilDesc.FrontFace.StencilFunc = D3D12_COMPARISON_FUNC_ALWAYS;
        depthStencilDesc.BackFace.StencilFailOp = D3D12_STENCIL_OP_KEEP;
        depthStencilDesc.BackFace.StencilDepthFailOp = D3D12_STENCIL_OP_KEEP;
        depthStencilDesc.BackFace.StencilPassOp = D3D12_STENCIL_OP_KEEP;
        depthStencilDesc.BackFace.StencilFunc = D3D12_COMPARISON_FUNC_ALWAYS;

        D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc{};
        psoDesc.pRootSignature = rootSignature.Get();

        psoDesc.VS.pShaderBytecode = vertexShader.data();
        psoDesc.VS.BytecodeLength = vertexShader.size();
        psoDesc.PS.pShaderBytecode = pixelShader.data();
        psoDesc.PS.BytecodeLength = pixelShader.size();

        psoDesc.BlendState = blendDesc;
        psoDesc.SampleMask = UINT_MAX;
        psoDesc.RasterizerState = rasterizerDesc;
        psoDesc.DepthStencilState = depthStencilDesc;

        psoDesc.InputLayout.pInputElementDescs = vertexInputElements();
        psoDesc.InputLayout.NumElements = vertexInputElementCount();

        psoDesc.IBStripCutValue = D3D12_INDEX_BUFFER_STRIP_CUT_VALUE_DISABLED;
        psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        psoDesc.NumRenderTargets = 1;
        psoDesc.RTVFormats[0] = kBackBufferFormat;
        psoDesc.DSVFormat = kDepthDsvFormat;
        psoDesc.SampleDesc.Count = 1;
        psoDesc.SampleDesc.Quality = 0;
        psoDesc.NodeMask = 0;
        psoDesc.CachedPSO = {};
        psoDesc.Flags = D3D12_PIPELINE_STATE_FLAG_NONE;

        checkHr(device->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&pipelineState)),
            L"CreateGraphicsPipelineState");

        OutputDebugStringW(L"Pipeline state (PSO): OK\n");
    }

    void Application::onRender() {
        const UINT frameIndex = swapChain->GetCurrentBackBufferIndex();

        waitForFenceValue(frameFenceValues[frameIndex]);

        updateConstants(frameIndex, timer.totalSeconds());

        checkHr(commandAllocators[frameIndex]->Reset(), L"CommandAllocator::Reset");
        checkHr(commandList->Reset(commandAllocators[frameIndex].Get(), nullptr), L"CommandList::Reset");

        commandList->RSSetViewports(1, &viewport);
        commandList->RSSetScissorRects(1, &scissorRect);

        D3D12_RESOURCE_BARRIER toRenderTarget{};
        toRenderTarget.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        toRenderTarget.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
        toRenderTarget.Transition.pResource = backBuffers[frameIndex].Get();
        toRenderTarget.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        toRenderTarget.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
        toRenderTarget.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
        commandList->ResourceBarrier(1, &toRenderTarget);

        D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = rtvHeap->GetCPUDescriptorHandleForHeapStart();
        rtvHandle.ptr += static_cast<SIZE_T>(frameIndex) * rtvDescriptorSize;
        D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle = dsvHeap->GetCPUDescriptorHandleForHeapStart();

        commandList->OMSetRenderTargets(1, &rtvHandle, FALSE, &dsvHandle);

        const float clearColor[4] = { 0.10f, 0.35f, 0.60f, 1.0f };
        commandList->ClearRenderTargetView(rtvHandle, clearColor, 0, nullptr);
        commandList->ClearDepthStencilView(dsvHandle, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);

        commandList->SetGraphicsRootSignature(rootSignature.Get());

        ID3D12DescriptorHeap* heaps[] = { cbvHeap.Get() };
        commandList->SetDescriptorHeaps(1, heaps);

        D3D12_GPU_DESCRIPTOR_HANDLE cbvHandle = cbvHeap->GetGPUDescriptorHandleForHeapStart();
        cbvHandle.ptr += static_cast<SIZE_T>(frameIndex) * cbvSrvUavDescriptorSize;
        commandList->SetGraphicsRootDescriptorTable(0, cbvHandle);

        commandList->SetPipelineState(pipelineState.Get());
        commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

        commandList->IASetVertexBuffers(0, 1, &vertexBufferView);
        commandList->IASetIndexBuffer(&indexBufferView);

        commandList->DrawIndexedInstanced(indexCount, 1, 0, 0, 0);

        D3D12_RESOURCE_BARRIER toPresent{};
        toPresent.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        toPresent.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
        toPresent.Transition.pResource = backBuffers[frameIndex].Get();
        toPresent.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        toPresent.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        toPresent.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
        commandList->ResourceBarrier(1, &toPresent);

        checkHr(commandList->Close(), L"CommandList::Close");
        ID3D12CommandList* lists[] = { commandList.Get() };
        commandQueue->ExecuteCommandLists(1, lists);

        checkHr(swapChain->Present(1, 0), L"SwapChain::Present");

        fenceValue++;
        checkHr(commandQueue->Signal(fence.Get(), fenceValue), L"CommandQueue::Signal");
        frameFenceValues[frameIndex] = fenceValue;
    }

    void Application::resizeSwapChain(int width, int height) {
        if (width <= 0 || height <= 0) {
            return;
        }
        if (swapChain.Get() == nullptr) {
            return;
        }

        // 1. Дождаться, пока GPU закончит все кадры (бэк-буферы больше не используются).
        waitForGpu();

        // 2. Освободить ссылки на старые бэк-буферы — иначе ResizeBuffers не сработает.
        for (UINT i = 0; i < kSwapChainBufferCount; i++) {
            backBuffers[i].Reset();
        }

        // 3. Пересоздать бэк-буферы под новый размер клиентской области.
        checkHr(swapChain->ResizeBuffers(kSwapChainBufferCount,
            static_cast<UINT>(width), static_cast<UINT>(height),
            kBackBufferFormat, 0),
            L"SwapChain::ResizeBuffers");

        // 4. Заново получить буферы и создать RTV (перезаписываем слоты rtvHeap).
        createRenderTargetViews();

        // 5. Пересоздать буфер глубины и DSV под новый размер.
        depthBuffer.Reset();
        createDepthStencil();

        // 6. Обновить viewport и scissor.
        createViewportAndScissor();
    }


    void Application::waitForGpu() {
        fenceValue++;
        const UINT64 value = fenceValue;

        checkHr(commandQueue->Signal(fence.Get(), value), L"CommandQueue::Signal");
        waitForFenceValue(value);
    }

    void Application::waitForFenceValue(UINT64 value) {
        if (fence->GetCompletedValue() >= value) {
            return;
        }

        checkHr(fence->SetEventOnCompletion(value, fenceEvent), L"Fence::SetEventOnCompletion");
        WaitForSingleObject(fenceEvent, INFINITE);
    }

} // namespace engine