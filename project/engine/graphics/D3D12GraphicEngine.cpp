#include "D3D12GraphicEngine.h"

#include "dx12/checker/DirectX12DebugCore.h"
#include "dx12/vram/descriptors/DescriptorHeapManager.h"
#include "dx12/MeshRegister.h"
#include "dx12/command/DirectXCommandManager.h"
#include "dx12/RenderPass.h"
#include "dx12/Fence.h"
#include "dx12/pipeline/pso/ShaderCompiler.h"
#include "dx12/pipeline/pso/ShaderReflection.h"
#include "dx12/pipeline/GraphicPipelineManager.h"
#include "dx12/pipeline/ComputePipelineManager.h"
#include "dx12/TextureLoader.h"
#include "dx12/vram/descriptors/DescriptorHandles.h"
#include "dx12/rendering/RenderCommandExecuter.h"

#include "string/MyString.h"

#include <algorithm>

using namespace QFE::GRAPHIC;

namespace {
	float clearColor[4] = { 0.1f, 0.25f, 0.5f, 1.0f };
}

QFE::GRAPHIC::D3D12GraphicEngine::D3D12GraphicEngine(
	HWND hwnd0) :
	hwnd_(hwnd0){}

D3D12GraphicEngine::~D3D12GraphicEngine() {
	Shutdown();
}

void QFE::GRAPHIC::D3D12GraphicEngine::Initialize(const GraphicEngineConfig& config) {
	config;

	if (hwnd_ == nullptr) {
		QFE_LOG("D3D12GraphicEngine: A valid window is required to set up the core system.");
		return;
	}

	// ウィンドウのクライアント領域のサイズを取得
	RECT rect{};
	if (GetClientRect(hwnd_, &rect) == FALSE) {
		QFE_LOG("D3D12GraphicEngine: Failed to get the client area of the window.");
		return;
	}
	uint32_t width = static_cast<uint32_t>(rect.right - rect.left);
	uint32_t height = static_cast<uint32_t>(rect.bottom - rect.top);
	if (width == 0 || height == 0) {
		QFE_LOG("D3D12GraphicEngine: The window client area must not be empty.");
		return;
	}

	// スワップチェーンやデバイスなど、用途を問わず使う描画基盤を先に作る。
	debugCore_ = std::make_unique<DirectX12DebugCore>();
	directXDevice_ = std::make_unique<DirectXDevice>();
	resourceContainer_ = std::make_unique<DirectXResourceContainer>();
	resourceAllocator_ = std::make_unique<DirectXResourceAllocator>();
	descriptorHeapManager_ = std::make_unique<DescriptorHeapManager>();
	commandManager_ = std::make_unique<DirectXCommandManager>();
	renderPass_ = std::make_unique<RenderPass>();
	fence_ = std::make_unique<Fence>();
	shaderReflection_ = std::make_unique<ShaderReflection>();
	shaderCompiler_ = std::make_unique<ShaderCompiler>();
	graphicPipelineManager_ = std::make_unique<GraphicPipelineManager>();

	// DirectXDeviceの初期化
	directXDevice_->Initialize();
	// シェーダーコンパイルに必要なDXCデバイスの初期化
	shaderCompiler_->Initialize();
	// DescriptorHeapManagerの初期化
	descriptorHeapManager_->Initialize(directXDevice_->GetDevice());
	// CommandManagerの初期化
	commandManager_->Initialize(directXDevice_->GetDevice());

	// ResourceContainerの初期化
	DirectXResourceContainerInitializeInfo resourceContainerInfo{};
	resourceContainerInfo.assignRtvFunc = [&](ID3D12Resource* resource, const D3D12_RENDER_TARGET_VIEW_DESC* desc)
		{return descriptorHeapManager_->AssignRtvHeap(directXDevice_->GetDevice(), resource, desc); };
	resourceContainerInfo.assignSrvFunc = [&](ID3D12Resource* resource, const D3D12_SHADER_RESOURCE_VIEW_DESC* desc)
		{return descriptorHeapManager_->AssignSrvHeap(directXDevice_->GetDevice(), resource, *desc); };
	resourceContainerInfo.assignDsvFunc = [&](ID3D12Resource* resource, const D3D12_DEPTH_STENCIL_VIEW_DESC* desc)
		{return descriptorHeapManager_->AssignDsvHeap(directXDevice_->GetDevice(), resource, desc); };
	resourceContainerInfo.assignUavFunc = [&](ID3D12Resource* resource, const D3D12_UNORDERED_ACCESS_VIEW_DESC* desc)
		{return descriptorHeapManager_->AssignUavHeap(directXDevice_->GetDevice(), resource, nullptr, desc); };
	resourceContainerInfo.assignTextureFunc = [&](ID3D12Resource* resource, const D3D12_SHADER_RESOURCE_VIEW_DESC* desc)
		{return descriptorHeapManager_->AssignTexture(directXDevice_->GetDevice(), resource, *desc); };
	resourceContainer_->Initialize(resourceContainerInfo);

	// リソースアロケータの初期化
	resourceAllocator_->Initialize(resourceContainer_.get(), directXDevice_->GetDevice());

	// RenderPassの初期化設定
	RenderPassInitializeInfo renderPassInfo{};
	renderPassInfo.width = width;
	renderPassInfo.height = height;
	renderPassInfo.hwnd = hwnd_;
	renderPassInfo.device = directXDevice_->GetDevice();
	renderPassInfo.dxgiFactory = directXDevice_->GetDxgiFactory();
	renderPassInfo.commandQueue = commandManager_->GetCommandQueue(D3D12_COMMAND_LIST_TYPE_DIRECT);
	// リソースの状態を変更する関数
	renderPassInfo.transitionFunc = [&](DirectXResourceHandle resourceHandle, D3D12_RESOURCE_STATES newState)
		{return resourceContainer_->TransitionResource(resourceHandle, commandManager_->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT), newState); };
	// Rtvを取得する関数
	renderPassInfo.getResourceRtvFunc = [&](DirectXResourceHandle resourceHandle)
		{return resourceContainer_->GetDescriptorHandleCpuPtr(resourceHandle, ViewTypeFlags::RenderTargetView); };
	// Dsvを取得する関数
	renderPassInfo.getResourceDsvFunc = [&](DirectXResourceHandle resourceHandle)
		{return resourceContainer_->GetDescriptorHandleCpuPtr(resourceHandle, ViewTypeFlags::DepthStencilView); };
	// Rtvに割り当てる関数
	renderPassInfo.assginRtvFunc = [&](ID3D12Resource* resource, const D3D12_RENDER_TARGET_VIEW_DESC* desc)
		{return descriptorHeapManager_->AssignRtvHeap(directXDevice_->GetDevice(), resource, desc).cpuHandle_; };
	// オフスクリーンレンダーターゲットを作成する関数
	renderPassInfo.createOffscreenFunc = [&](uint32_t width, uint32_t height, DXGI_FORMAT format) {
		D3D12_RESOURCE_DESC resourceDesc = {};
		resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
		resourceDesc.Format = format;
		resourceDesc.Width = width;
		resourceDesc.Height = height;
		resourceDesc.DepthOrArraySize = 1;
		resourceDesc.MipLevels = 1;
		resourceDesc.SampleDesc.Count = 1;
		resourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
		// クリア値の設定
		D3D12_CLEAR_VALUE clearValue = {};
		clearValue.Format = format;
		clearValue.Color[0] = 0.0f;
		clearValue.Color[1] = 0.0f;
		clearValue.Color[2] = 0.0f;
		clearValue.Color[3] = 0.0f;
		// リソースを作成し、リソースハンドルを返す
		DirectXResourceHandle handle = resourceContainer_->CreateResource(
			directXDevice_->GetDevice(), resourceDesc,
			D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_HEAP_TYPE_DEFAULT, &clearValue);
		// RTVを作成
		D3D12_RENDER_TARGET_VIEW_DESC rtvDesc = {};
		rtvDesc.Format = format;
		rtvDesc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
		// SRVを作成
		D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
		srvDesc.Format = format;
		srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
		srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		srvDesc.Texture2D.MipLevels = 1;
		// ResourceViewを作成
		CreateViewInfo viewInfo{};
		viewInfo.viewType = ViewTypeFlags::RenderTargetView | ViewTypeFlags::ShaderResourceView;
		viewInfo.rtvDesc = rtvDesc;
		viewInfo.srvDesc = srvDesc;
		resourceContainer_->CreateResourceView(handle, viewInfo);
		return handle;
		};
	// 深度値バッファを作成する関数登録
	renderPassInfo.createDepthStencilBuffer_ = [&](uint32_t width, uint32_t height) {
		return resourceContainer_->CreateDepthStencilBuffer(directXDevice_->GetDevice(), width, height);
		};

	// RenderPassの初期化
	renderPass_->Initialize(renderPassInfo);

	// Fenceの初期化
	fence_->Initialize(directXDevice_->GetDevice());

	// グラフィックパイプラインマネージャの初期化
	GraphicPipelineManagerInitializeInfo graphicPipelineManagerInfo{};
	graphicPipelineManagerInfo.getInputLayoutFunc =
		[&](IDxcBlob* shaderBlob) { return shaderReflection_->GetInputLayoutElement(shaderBlob); };
	graphicPipelineManagerInfo.getRootParameterFunc =
		[this](IDxcBlob* shaderBlob) { return shaderReflection_->GetRootParameterElement(shaderBlob); };
	graphicPipelineManagerInfo.compileFunc =
		[&](const std::wstring& filePath, const wchar_t* profile) { return shaderCompiler_->CompileShader(filePath, profile); };
	graphicPipelineManagerInfo.getRenderTargetCountFunc =
		[&](IDxcBlob* shaderBlob) { return shaderReflection_->GetRenderTargetCount(shaderBlob); };
	graphicPipelineManagerInfo.device = directXDevice_->GetDevice();
	graphicPipelineManager_->Initialize(graphicPipelineManagerInfo);

	InitializeTextureLoader();
	InitializeComputePipeline();
	graphicPipelineManager_->CreateBuiltInPipelineStateObjects(directXDevice_->GetDevice());

	// メッシュレジスタを初期化
	meshRegister_ = std::make_unique<MeshRegister>();
	meshRegister_->Initialize(*directXDevice_->GetDevice(), *resourceContainer_.get(), 100);

	// レンダリング管理クラスの初期化
	renderCommandExecuter_ = std::make_unique<RenderCommandExecuter>();
	renderCommandExecuter_->Initialize(
		commandManager_.get(),
		renderPass_.get(),
		resourceContainer_.get(),
		graphicPipelineManager_.get(),
		resourceAllocator_.get(),
		textureLoader_.get(),
		meshRegister_.get());

	return; 
}

void QFE::GRAPHIC::D3D12GraphicEngine::InitializeTextureLoader() {
	// テクスチャ管理クラスの初期化
	TextureLoaderInitializeInfo textureLoaderInfo{};
	// テクスチャのリソース作成やSRV作成、データアップロードに必要な情報をTextureLoaderInitializeInfo構造体にセット
	textureLoaderInfo.device = directXDevice_->GetDevice();
	// テクスチャのリソース作成に必要な関数をDirectXResourceContainerのCreateResource関数を呼び出すラムダ式で初期化
	textureLoaderInfo.createResourceFunc =
		[&](const D3D12_RESOURCE_DESC& desc) { return resourceContainer_->CreateResource(directXDevice_->GetDevice(), desc, D3D12_RESOURCE_STATE_GENERIC_READ); };
	textureLoaderInfo.removeResourceFunc = [&](DirectXResourceHandle handle) { resourceContainer_->RemoveResource(handle); };
	// テクスチャ専用のヒープ領域に SRV を確保し、コンテナのリソースに関連付ける。
	textureLoaderInfo.createShaderResourceViewFunc =
		[&](DirectXResourceHandle resourceHandle, const D3D12_SHADER_RESOURCE_VIEW_DESC& desc) {
		return resourceContainer_->CreateTextureResourceView(resourceHandle, desc); };
	// テクスチャのアップロードに必要な関数をDirectXResourceContainerのUploadResource関数を呼び出すラムダ式で初期化
	textureLoaderInfo.uploadTextureDataFunc =
		[&](DirectXResourceHandle resourceHandle, const std::vector<D3D12_SUBRESOURCE_DATA>& subresources) {
		resourceContainer_->UploadResource(resourceHandle, subresources, directXDevice_->GetDevice(), commandManager_->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT));
		};
	// 利用可否はポインターで判定するため、設定が済んでからメンバーに格納する。
	auto textureLoader = std::make_unique<TextureLoader>();
	textureLoader->Initialize(textureLoaderInfo);
	textureLoader_ = std::move(textureLoader);
}

void QFE::GRAPHIC::D3D12GraphicEngine::InitializeComputePipeline() {
	// Computeパイプラインマネージャの初期化
	ComputePipelineManagerInitializeInfo computePipelineManagerInfo{};
	computePipelineManagerInfo.getRootParameterFunc =
		[&](IDxcBlob* shaderBlob) { return shaderReflection_->GetRootParameterElement(shaderBlob); };
	computePipelineManagerInfo.getThreadGroupSizeFunc =
		[&](IDxcBlob* shaderBlob, UINT& sizeX, UINT& sizeY, UINT& sizeZ) { return shaderReflection_->GetThreadGroupSize(shaderBlob, sizeX, sizeY, sizeZ); };
	computePipelineManagerInfo.compileFunc =
		[&](const std::wstring& filePath, const wchar_t* profile) { return shaderCompiler_->CompileShader(filePath, profile); };
	computePipelineManagerInfo.device = directXDevice_->GetDevice();
	auto computePipelineManager = std::make_unique<ComputePipelineManager>();
	computePipelineManager->Initialize(computePipelineManagerInfo);

	// ビルトインの Compute PSO まで準備してから、管理クラスを利用可能にする。
	computePipelineManager->CreateBuiltInComputePSOs();
}

void D3D12GraphicEngine::PreDraw() {

	// ディスクリプタヒープの登録
	descriptorHeapManager_->RegisterDescriptorHeaps(commandManager_->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT));

	// スワップチェーンのリソース状態を描画可能に変更
	renderPass_->PreDraw(commandManager_->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT));
}

void D3D12GraphicEngine::PostDraw() {

	// スワップチェーンのリソース状態を表示可能に変更
	renderPass_->PostDraw(commandManager_->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT));

	// コマンドリストをクローズ、実行
	commandManager_->ExecuteCommandList();

	// スワップチェーンの画面への表示
	renderPass_->Present();

	// GPUとの同期
	fence_->Signal(commandManager_->GetCommandQueue(D3D12_COMMAND_LIST_TYPE_DIRECT));
	fence_->Wait();
	// コマンドリストをリセット
	commandManager_->ResetCommandList();
	// 記録済みの描画が参照するメッシュバッファは、GPU の完了後に解放・差し替えする。
	meshRegister_->EndFrame();

	// 中間リソースの解放
	resourceContainer_->EndFrame();

	// プールの解放
	resourceAllocator_->ResetFrame();
}

void D3D12GraphicEngine::Shutdown() {
	if (renderCommandExecuter_ != nullptr) {
		renderCommandExecuter_->Finalize();
	}
	if (textureLoader_ != nullptr) {
		textureLoader_->Finalize();
	}
	if (graphicPipelineManager_ != nullptr) {
		graphicPipelineManager_->Finalize();
	}
	if (fence_ != nullptr) {
		fence_->Shutdown();
	}
	if (shaderCompiler_ != nullptr) {
		shaderCompiler_->Finalize();
	}
	if (directXDevice_ != nullptr) {
		directXDevice_->Shutdown();
	}

	computePipelineManager_.reset();
	textureLoader_.reset();
	graphicPipelineManager_.reset();
	shaderCompiler_.reset();
	shaderReflection_.reset();
	fence_.reset();
	renderPass_.reset();
	commandManager_.reset();
	descriptorHeapManager_.reset();
	resourceAllocator_.reset();
	meshRegister_.reset();
	resourceContainer_.reset();
	directXDevice_.reset();
	debugCore_.reset();
}

D3D12GuiRenderResources QFE::GRAPHIC::D3D12GraphicEngine::AllocateGuiRenderResources() {
	D3D12GuiRenderResources result;
	// 基本情報入力
	result.device = directXDevice_->GetDevice();
	result.commandList = commandManager_->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT);
	result.backBufferCount = renderPass_->GetSwapChainBufferCount();
	result.rtvFormat = RenderPass::SwapChainRtvFormat;
	result.srvHeap = descriptorHeapManager_->GetDescriptorHeap(DescriptorHeapType::SRV);
	result.fontSrv = descriptorHeapManager_->CreateEmptyHeapHandle(DescriptorHeapType::SRV);

	// Texture変換用関数を登録
	result.getSrvGpuHandleFromTextureHandleFunc = [this](QFE::GRAPHIC::TextureHandle textureHandle) {
		return resourceContainer_->GetDescriptorHandleGPU(
			static_cast<DirectXResourceHandle>(textureHandle),
			ViewTypeFlags::ShaderResourceView);
		};

	result.getSrvGpuHandleFromRenderTargetHandleFunc = [this](QFE::GRAPHIC::RenderTargetHandle renderTargetHandle) {
		// スワップチェインにSRVは存在しないので却下
		if (renderTargetHandle == QFE::GRAPHIC::RenderTargetHandle::SwapChain ||
			renderTargetHandle == QFE::GRAPHIC::RenderTargetHandle::Invalid) {
			return D3D12_GPU_DESCRIPTOR_HANDLE{};;
		}
		// レンダーパスから探して返す
		return resourceContainer_->GetDescriptorHandleGPU(
			renderPass_->GetOffscreenBarrierShaderResourceHandle(renderTargetHandle),
			ViewTypeFlags::ShaderResourceView);
		};

	return result;
}

RenderTargetHandle QFE::GRAPHIC::D3D12GraphicEngine::CreateOffscreen(uint32_t width, uint32_t height) {
	return renderPass_->CreateOffscreenRenderTarget(width, height, DXGI_FORMAT_R8G8B8A8_UNORM_SRGB);
}

DepthStencilHandle QFE::GRAPHIC::D3D12GraphicEngine::CreateDepthStencilBuffer(uint32_t width, uint32_t height) {
	return renderPass_->CreateDepthStencilBuffer(width, height);
}

TextureHandle QFE::GRAPHIC::D3D12GraphicEngine::LoadTextureFromFile(const std::filesystem::path& texturePath, bool* isCubeMap) {
	// ローダーが SRV の生成に使った判定を登録側にも返す。
	return static_cast<TextureHandle>(textureLoader_->LoadTexture(texturePath, isCubeMap));
}

MeshHandle QFE::GRAPHIC::D3D12GraphicEngine::RegisterIndexedMesh(const std::string& meshName,
	const QFE::MATH::IndexedMeshData& meshData) {
	// 初期化前は GPU に登録できないため、無効なハンドルを返す。
	return meshRegister_ ? meshRegister_->RegisterIndexedMesh(meshName, meshData) : MeshHandle::Invalid;
}

TextureHandle QFE::GRAPHIC::D3D12GraphicEngine::GetRenderTargetTexture(RenderTargetHandle renderTarget) {
	// 引数チェック
	if (renderTarget == RenderTargetHandle::SwapChain ||
		renderTarget == RenderTargetHandle::Invalid) {
		return TextureHandle::Invalid;
	}
	// レンダーパスから貰う
	const DirectXResourceHandle resource =
		renderPass_->GetOffscreenBarrierShaderResourceHandle(renderTarget);
	// 変換して伝える
	return static_cast<TextureHandle>(resource);
}

TextureHandle QFE::GRAPHIC::D3D12GraphicEngine::GetTexture(const std::string& name, bool cube) const {
	return static_cast<TextureHandle>(textureLoader_->Find(name, cube));
}

MeshHandle QFE::GRAPHIC::D3D12GraphicEngine::GetMesh(const std::string& name) const {
	return meshRegister_->Find(name);
}

std::vector<std::string> QFE::GRAPHIC::D3D12GraphicEngine::GetRegisteredTextureNames(bool cube) const {
	// 登録前や終了後は列挙できるアセットがない
	return textureLoader_ ? textureLoader_->GetRegisteredNames(cube) : std::vector<std::string>{};
}

std::vector<std::string> QFE::GRAPHIC::D3D12GraphicEngine::GetRegisteredMeshNames() const {
	return meshRegister_ ? meshRegister_->GetRegisteredNames() : std::vector<std::string>{};
}

void QFE::GRAPHIC::D3D12GraphicEngine::SetRenderTarget(RenderTargetHandle target, DepthStencilHandle depth) {
	// 背景描画の深度テストを実際の描画先に合わせる。
	renderCommandExecuter_->SetRenderTarget(target, depth);
}

void QFE::GRAPHIC::D3D12GraphicEngine::SetCamera(const QFE::MATH::CameraData& camera) {

	renderCommandExecuter_->SetCurrentCamera(camera);
}

void QFE::GRAPHIC::D3D12GraphicEngine::SetDirectionalLight(
	const QFE::MATH::Vector3& dir, const QFE::MATH::Vector4& color, float intensity) {
	renderCommandExecuter_->SetCurrentDirectionalLight(dir,color,intensity);
}

void QFE::GRAPHIC::D3D12GraphicEngine::SetSkyBox(TextureHandle skyBox) {
	// 未指定時の黒キューブマップへの切り替えは描画側で行う。
	renderCommandExecuter_->SetCurrentCubeMap(skyBox);
}

void QFE::GRAPHIC::D3D12GraphicEngine::DrawSkyBox() {
	renderCommandExecuter_->DrawSkyBox();
}

void QFE::GRAPHIC::D3D12GraphicEngine::DrawMesh3D(
	MeshHandle mesh, const QFE::MATH::EulerTransform& transform,
	const QFE::MATH::Vector4& color, TextureHandle texture,
	const QFE::MATH::EulerTransform& uvTransform, bool isPerspective, float metallic, float smoothness) {
	// 単体モデルも合成済み行列と同じ描画経路を使う
	DrawMesh3D(mesh, MATH::Matrix4x4::MakeAffineMatrix(transform), color, texture, uvTransform, isPerspective, metallic, smoothness);
}

void QFE::GRAPHIC::D3D12GraphicEngine::DrawMesh3D(
	MeshHandle mesh, const MATH::Matrix4x4& world, const MATH::Vector4& color, TextureHandle texture,
	const MATH::EulerTransform& uvTransform, bool isPerspective, float metallic, float smoothness) {
	renderCommandExecuter_->DrawMesh3D(mesh, world, color, texture, uvTransform, isPerspective, metallic, smoothness);
}

void QFE::GRAPHIC::D3D12GraphicEngine::DrawSprite2D(
	TextureHandle texture, const QFE::MATH::EulerTransform& transform, const QFE::MATH::Vector4& color,
	const QFE::MATH::EulerTransform& uvTransform, bool isPerspective) {

	renderCommandExecuter_->DrawMesh2D(texture, transform, color, uvTransform, isPerspective);
}


void QFE::GRAPHIC::D3D12GraphicEngine::DrawDepth3D(
	const DepthStencilHandle depth, const MeshHandle mesh,
	const QFE::MATH::EulerTransform& objTransform,
	const QFE::MATH::CameraData& cameraData) {

	renderCommandExecuter_->DrawDepth3D(depth, mesh, objTransform, cameraData);
}
