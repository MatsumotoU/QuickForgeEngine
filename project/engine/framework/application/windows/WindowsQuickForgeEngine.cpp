#include "string/MyString.h"
#include <algorithm>
#include <cctype>
#include <numeric>
#include <stdexcept>

#include "StandardLibrary.h"
#include "WindowsQuickForgeEngine.h"

#include "window/GameWindowManager.h"
#include "graphics/D3D12GraphicEngine.h"
#ifdef USE_IMGUI
#include "gui/D3D12GuiManager.h"
#endif
#include "input/WindowsInput.h"
#include "scene/SceneManager.h"
#include "assetfactory/model/AssimpModelLoader.h"
#include "assetfactory/model/PrimitiveFactoryFuncs.h"

#include "components/EngineComponentRegistration.h"

namespace {
	void CheckActiveEngine(bool isActive) {
		if (!isActive) {
			throw std::logic_error("not active engine");
		}
	}
}

QFE::FRAMEWORK::WindowsQuickForgeEngine::WindowsQuickForgeEngine(HINSTANCE& hinstance) : hInstance_(hinstance){
}

void QFE::FRAMEWORK::WindowsQuickForgeEngine::SetUp(const QuickForgeEngineConfig& config) {

	// windowの機能を立ち上げ
	windowManager_ = std::make_unique<QFE::WINDOW::GameWindowManager>();
	windowManager_->Initialize();
	// コンフィグからメインで使うウィンドウを立ち上げる
	windowManager_->AddWindow(config.wakeUpWindowWidth_, config.wakeUpWindowHeight_, config.wakeUpWindowName_);
	
	// 他の機能にメインウィンドウのハンドルを渡すために変換
	QFE::WINDOW::GameWindowManager* windowsWindowManager = dynamic_cast<QFE::WINDOW::GameWindowManager*>(windowManager_.get());
	// キャストできていなければ終了
	if (windowsWindowManager == nullptr) {
		throw std::bad_cast{};
	}
	// メインのウィンドウハンドルを取得する
	HWND mainWindow = windowsWindowManager->GetWindow(config.wakeUpWindowName_);
	if (mainWindow == nullptr) {
		throw std::runtime_error("Window handle not found for:" + config.wakeUpWindowName_);
	}

	// メインのウィンドウに対して描画するように描画エンジンを立ち上げ
	std::unique_ptr<QFE::GRAPHIC::D3D12GraphicEngine> graphicEngine =
		std::make_unique<QFE::GRAPHIC::D3D12GraphicEngine>(mainWindow);
	graphicEngine->Initialize(config.graphicConfig_);

#ifdef USE_IMGUI
	// HWND と描画基盤が揃ってから、エンジンと同じコマンドリスト・SRV ヒープで GUI を初期化する。
	const QFE::GRAPHIC::D3D12GuiRenderResources guiResources = graphicEngine->AllocateGuiRenderResources();
	QFE::GUI::D3D12GuiManagerInitDesc guiDesc{};
	guiDesc.device = guiResources.device;
	guiDesc.commandList = guiResources.commandList;
	guiDesc.bufferCount = guiResources.backBufferCount;
	guiDesc.rtvFormat = guiResources.rtvFormat;
	guiDesc.srvHeap = guiResources.srvHeap;
	guiDesc.cpuHandle = guiResources.fontSrv.cpuHandle_;
	guiDesc.gpuHandle = guiResources.fontSrv.gpuHandle_;
	guiDesc.hwnd = mainWindow;
	guiDesc.getSrvGpuHandleFromRenderTargetHandleFunc = guiResources.getSrvGpuHandleFromRenderTargetHandleFunc;
	guiDesc.getSrvGpuHandleFromTextureHandleFunc = guiResources.getSrvGpuHandleFromTextureHandleFunc;
	std::unique_ptr<QFE::GUI::D3D12GuiManager> guiManager = std::make_unique<QFE::GUI::D3D12GuiManager>();
	guiManager->Initialize(guiDesc);
	guiManager_ = std::move(guiManager);
#endif

	graphicEngine_ = std::move(graphicEngine);

	// Inputを生成
	input_ = std::make_unique<QFE::INPUT::WindowsInput>(mainWindow,hInstance_);

	
	// エンジンの基本コンポーネントを登録
	QFE::RegisterEngineComponents(registry_);
	// コンポーネントに追加登録があれば登録
	if (config.registerGameComponentsFunc_) {
		config.registerGameComponentsFunc_(registry_);
	}
	// シーンマネージャを生成
	sceneManager_ = std::make_unique<QFE::SCENE::SceneManager>(registry_);

	// モデルローダーを初期化
	modelLoader_ = std::make_unique<QFE::ASSET::AssimpModelLoader>();
	modelLoader_->Initialize();

	// 外部アセットの指定がない場合も組み込みプリミティブは利用できるようにする。
	ForceLoadAssets(config.resourceRootDirectoryPath_);

	// FPSカウンターを初期化
	fpsCounter_.Reset();

	isActive_ = true;
}

void QFE::FRAMEWORK::WindowsQuickForgeEngine::RegistComponentRegistry(const StaticComponentRegistry& registry) {
	registry_ = registry;
}

void QFE::FRAMEWORK::WindowsQuickForgeEngine::Finalize() {
	// インプットを終了

	// ImGuiを終了
	if (guiManager_) {
		guiManager_->Shutdown();
		guiManager_.reset();
	}
	// グラフィックを終了
	if (graphicEngine_) {
		graphicEngine_->Shutdown();
	}
	// ウィンドウを終了
	if (windowManager_) {
		windowManager_->Shutdown();
	}
}

bool QFE::FRAMEWORK::WindowsQuickForgeEngine::ProcessWindowMessages() {
	// エンジンが生きているか確認する
	CheckActiveEngine(isActive_);
	// ウィンドウのメッセージ処理
	return windowManager_->PeekWindowMessage() && windowManager_->IsWindowActive();
}

void QFE::FRAMEWORK::WindowsQuickForgeEngine::StartFrame() {
	CheckActiveEngine(isActive_);
	// fpsを計測
	fpsCounter_.FrameStart();

	// inputを更新
	if (input_) {
		input_->Update();
	}
}

void QFE::FRAMEWORK::WindowsQuickForgeEngine::PreDraw() {
	CheckActiveEngine(isActive_);

	graphicEngine_->PreDraw();
	if (guiManager_) {
		// アプリがウィジェットを登録する前に ImGui のフレームを開く。
		guiManager_->PreDraw();
	}
}

void QFE::FRAMEWORK::WindowsQuickForgeEngine::PostDraw() {
	CheckActiveEngine(isActive_);

	if (guiManager_) {
		// 3D の描画後、深度を使わずバックバッファに GUI を重ねてから表示する。
		graphicEngine_->SetRenderTarget(
			QFE::GRAPHIC::RenderTargetHandle::SwapChain, QFE::GRAPHIC::DepthStencilHandle::Invalid);
		guiManager_->PostDraw();
	}
	graphicEngine_->PostDraw();
}

void QFE::FRAMEWORK::WindowsQuickForgeEngine::EndFrame() {
	CheckActiveEngine(isActive_);
	// fpsを計測
	fpsCounter_.FrameEnd();
	// inputを確認
	if (input_) {
		input_->EndFrame();
	}
}

QFE::GRAPHIC::IGraphicEngine* QFE::FRAMEWORK::WindowsQuickForgeEngine::GetGraphicInterface() {
	return graphicEngine_.get();
}

QFE::GUI::IGuiManager* QFE::FRAMEWORK::WindowsQuickForgeEngine::GetGuiInterface() {
	return guiManager_.get();
}

QFE::INPUT::InputInterface* QFE::FRAMEWORK::WindowsQuickForgeEngine::GetInputInterface() {
	return input_.get();
}

QFE::SCENE::ISceneManager* QFE::FRAMEWORK::WindowsQuickForgeEngine::GetSceneInterface() {
	return sceneManager_.get();
}

const float QFE::FRAMEWORK::WindowsQuickForgeEngine::GetDeltaTime() const {
	return fpsCounter_.GetDeltaTime();
}

const float QFE::FRAMEWORK::WindowsQuickForgeEngine::GetAverageFps() const {
	return fpsCounter_.GetAverageFPS();
}

const QFE::GRAPHIC::TextureHandle QFE::FRAMEWORK::WindowsQuickForgeEngine::GetImage(const std::string& imageName) const {
	// 名前の解決は登録元に任せる。
	return graphicEngine_->GetTexture(imageName, false);
}

const QFE::GRAPHIC::TextureHandle QFE::FRAMEWORK::WindowsQuickForgeEngine::GetSkyBoxImage(const std::string& imageName) const {
	return graphicEngine_->GetTexture(imageName, true);
}

const QFE::GRAPHIC::MeshHandle QFE::FRAMEWORK::WindowsQuickForgeEngine::GetMesh(const std::string& meshName) const {
	return graphicEngine_->GetMesh(meshName);
}

const QFE::SCENE::SceneDataHandle QFE::FRAMEWORK::WindowsQuickForgeEngine::GetSceneData(const std::string& sceneName) const {
	return sceneManager_->GetSceneData(sceneName);
}

std::vector<std::string> QFE::FRAMEWORK::WindowsQuickForgeEngine::GetImageAssetsFileNames() const {
	// 取得時と同じ種別を指定し 通常画像とキューブマップを混在させない
	return graphicEngine_ ? graphicEngine_->GetRegisteredTextureNames(false) : std::vector<std::string>{};
}

std::vector<std::string> QFE::FRAMEWORK::WindowsQuickForgeEngine::GetMeshAssetsFileNames() const {
	// モデルのファイル名だけでは分割後の各メッシュを特定できない
	return graphicEngine_ ? graphicEngine_->GetRegisteredMeshNames() : std::vector<std::string>{};
}

std::vector<std::string> QFE::FRAMEWORK::WindowsQuickForgeEngine::GetSkyBoxImageAssetsFileNames() const {
	return graphicEngine_ ? graphicEngine_->GetRegisteredTextureNames(true) : std::vector<std::string>{};
}

void QFE::FRAMEWORK::WindowsQuickForgeEngine::ForceLoadAssets(const std::filesystem::path& rootPath) {
	// エディタと同じ一覧を使い、プリミティブ名と GetMesh の検索キーを一致させる。
	for (const std::string& name : QFE::ASSET::GetPrimitiveMeshNames()) {
		QFE::MATH::IndexedMeshData mesh;
		mesh.vertex = QFE::ASSET::CreatePrimitiveMesh(name);
		// 三角形の描画順に展開済みの頂点なので、連番で元の面の向きを保つ。
		mesh.index.resize(mesh.vertex.size());
		std::iota(mesh.index.begin(), mesh.index.end(), 0u);
		graphicEngine_->RegisterIndexedMesh(name, mesh);
	}

	if (rootPath.empty()) return;

	// 下位階層すべてを探索
	for (const std::filesystem::directory_entry& entry :
		std::filesystem::recursive_directory_iterator(rootPath)) {

		// ディレクトリ除外
		if (!entry.is_regular_file()) {
			continue;
		}

		// ファイルのパスを確保
		const std::filesystem::path& path = entry.path();

		// 拡張子の大文字・小文字で登録対象が変わらないようにする。
		std::string extension = path.extension().string();
		std::transform(extension.begin(), extension.end(), extension.begin(),
			[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		if (extension == ".png" || extension == ".dds") {
			graphicEngine_->LoadTextureFromFile(path);
			continue;
		}

		// モデルの読み込み
		if (extension == ".obj") {
			const QFE::ASSET::ModelData& model = modelLoader_->LoadModel(path);
			// 単一メッシュはモデル名で、複数の場合だけ添え字付きの名前で取得できるようにする。
			uint32_t index = 0;
			for (const QFE::ASSET::MeshData& mesh : model.meshes) {
				const std::string name = model.meshes.size() > 1
					? model.name + "_" + std::to_string(index) : model.name;

				graphicEngine_->RegisterIndexedMesh(name, mesh.indexedMeshData);
				++index;
			}
		}

		// シーンの読み込み
		if (extension == ".scene") {
			// シーンをキャッシュするだけ.これでアプリケーション側からファイル名だけでシーンを作れる
			sceneManager_->ForceLoadScene(path);
		}
	}
}
