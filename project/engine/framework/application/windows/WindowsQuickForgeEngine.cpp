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
	std::unique_ptr<QFE::GUI::D3D12GuiManager> guiManager = std::make_unique<QFE::GUI::D3D12GuiManager>();
	guiManager->Initialize(guiDesc);
	guiManager_ = std::move(guiManager);
#endif

	graphicEngine_ = std::move(graphicEngine);

	// Inputを生成
	input_ = std::make_unique<QFE::INPUT::WindowsInput>(mainWindow,hInstance_);

	// 基本のコンポーネントを追加します
	QFE::RegisterEngineComponents(registry_);
	sceneManager_ = std::make_unique<QFE::SCENE::SceneManager>(registry_);

	// モデルローダーを初期化
	modelLoader_ = std::make_unique<QFE::ASSET::AssimpModelLoader>();
	modelLoader_->Initialize();

	// 外部アセットの指定がない場合も組み込みプリミティブは利用できるようにする。
	LoadAsset(config.resourceRootDirectoryPath_);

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

	if (input_) {
		input_->EndFrame();
	}
}

QFE::GRAPHIC::IGraphicEngine* QFE::FRAMEWORK::WindowsQuickForgeEngine::GetGraphicInterface() {
	return graphicEngine_.get();
}

QFE::INPUT::InputInterface* QFE::FRAMEWORK::WindowsQuickForgeEngine::GetInputInterface() {
	return input_.get();
}

QFE::SCENE::ISceneManager* QFE::FRAMEWORK::WindowsQuickForgeEngine::GetSceneInterface() {
	return sceneManager_.get();
}

const QFE::GRAPHIC::TextureHandle QFE::FRAMEWORK::WindowsQuickForgeEngine::GetImage(const std::string& imageName) const {
	// シーン内の images/... も LoadAsset が登録したファイル名で検索する。
	const auto name = imageName.substr(imageName.find_last_of("/\\") + 1);
	const auto found = imageMap_.find(name);
	return found == imageMap_.end() ? QFE::GRAPHIC::TextureHandle::Invalid : found->second;
}

QFE::GRAPHIC::TextureHandle QFE::FRAMEWORK::WindowsQuickForgeEngine::GetSkyBoxImage(const std::string& imageName) const {
	// SkyBoxComponent の相対パスも、登録時と同じファイル名に揃える。
	const std::string::size_type separator = imageName.find_last_of("/\\");
	const std::string name = separator == std::string::npos ? imageName : imageName.substr(separator + 1);
	const std::unordered_map<std::string, QFE::GRAPHIC::TextureHandle>::const_iterator found = skyBoxImageMap_.find(name);
	return found == skyBoxImageMap_.end() ? QFE::GRAPHIC::TextureHandle::Invalid : found->second;
}

const QFE::GRAPHIC::MeshHandle QFE::FRAMEWORK::WindowsQuickForgeEngine::GetMesh(const std::string& meshName) const {
	if (meshMap_.contains(meshName)) {
		return meshMap_.at(meshName);
	}
	return QFE::GRAPHIC::MeshHandle::Invalid;
}

void QFE::FRAMEWORK::WindowsQuickForgeEngine::LoadAsset(const std::filesystem::path& rootDirectory) {
	// エディタと同じ一覧を使い、プリミティブ名と GetMesh の検索キーを一致させる。
	for (const std::string& name : QFE::ASSET::GetPrimitiveMeshNames()) {
		QFE::MATH::IndexedMeshData mesh;
		mesh.vertex = QFE::ASSET::CreatePrimitiveMesh(name);
		// 三角形の描画順に展開済みの頂点なので、連番で元の面の向きを保つ。
		mesh.index.resize(mesh.vertex.size());
		std::iota(mesh.index.begin(), mesh.index.end(), 0u);
		meshMap_[name] = graphicEngine_->RegisterIndexedMesh(name, mesh);
	}

	if (rootDirectory.empty()) return;

	// 下位階層すべてを探索
	for (const std::filesystem::directory_entry& entry :
		std::filesystem::recursive_directory_iterator(rootDirectory)) {

		// ディレクトリ除外
		if (!entry.is_regular_file()) {
			continue;
		}

		// ファイルのパスを確保
		const std::filesystem::path& path = entry.path();

		// DDS には通常の2D画像もあるため、読み込み時に判定した種類で登録先を決める。
		std::string extension = path.extension().string();
		std::transform(extension.begin(), extension.end(), extension.begin(),
			[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		if (extension == ".png" || extension == ".dds") {
			bool isCubeMap = false;
			const QFE::GRAPHIC::TextureHandle texture = graphicEngine_->LoadTextureFromFile(path, &isCubeMap);
			if (texture != QFE::GRAPHIC::TextureHandle::Invalid) {
				(isCubeMap ? skyBoxImageMap_ : imageMap_)[path.filename().string()] = texture;
			}
			continue;
		}

		// モデルの読み込み
		if (path.extension().string() == ".obj") {
			const QFE::ASSET::ModelData& model = modelLoader_->LoadModel(path.string());
			// 単一メッシュはモデル名で、複数の場合だけ添え字付きの名前で取得できるようにする。
			uint32_t index = 0;
			for (const QFE::ASSET::MeshData& mesh : model.meshes) {
				const std::string name = model.meshes.size() > 1
					? model.name + "_" + std::to_string(index) : model.name;
				meshMap_[name] = graphicEngine_->RegisterIndexedMesh(name, mesh.indexedMeshData);
				++index;
			}
		}
	}
}
