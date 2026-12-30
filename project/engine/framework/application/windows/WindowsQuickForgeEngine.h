#pragma once
#define NOMINMAX
#include <Windows.h>
#include <memory>
#include <unordered_map>

#include "framework/application/IQuickForgeEngine.h"

namespace QFE::FRAMEWORK{
	/// @brief ゲームエンジンの機能をすべて持ったクラス
	class WindowsQuickForgeEngine final :public IQuickForgeEngine {
	public:
		/// @brief ウィンドウズのアプリインスタンスを受け取って生成
		/// @param hinstance 
		explicit WindowsQuickForgeEngine(HINSTANCE& hinstance);

		// 共通の操作と呼び出し順は IQuickForgeEngine に定義する。
		void SetUp(const QuickForgeEngineConfig& config) override;
		void RegistComponentRegistry(const StaticComponentRegistry& registry) override;
		void Finalize() override;

		bool ProcessWindowMessages() override;
		void StartFrame() override;
		void PreDraw() override;
		void PostDraw() override;
		void EndFrame() override;

		const float GetDeltaTime() const override;
		const float GetAverageFps() const override;
		const QFE::GRAPHIC::TextureHandle GetImage(const std::string& imageName) const override;
		const QFE::GRAPHIC::TextureHandle GetSkyBoxImage(const std::string& imageName) const override;
		const QFE::GRAPHIC::MeshHandle GetMesh(const std::string& meshName) const override;
		const QFE::SCENE::SceneDataHandle GetSceneData(const std::string& sceneName) const override;

		/// @brief 通常画像の検索名を取得する
		std::vector<std::string> GetImageAssetsFileNames() const override;
		/// @brief メッシュの検索名を取得する
		std::vector<std::string> GetMeshAssetsFileNames() const override;
		/// @brief スカイボックス用画像の検索名を取得する
		std::vector<std::string> GetSkyBoxImageAssetsFileNames() const override;

		void ForceLoadAssets(const std::filesystem::path& rootPath) override;

		QFE::GRAPHIC::IGraphicEngine* GetGraphicInterface() override;
		QFE::GUI::IGuiManager* GetGuiInterface() override;
		QFE::INPUT::InputInterface* GetInputInterface() override;
		QFE::SCENE::ISceneManager* GetSceneInterface() override;

	private:
		// エンジンの機能たち
		bool isActive_;// エンジンが動ける状態かどうか
		HINSTANCE& hInstance_;
		StaticComponentRegistry registry_;

		QFE::FPSCounter fpsCounter_;
		std::unique_ptr<QFE::WINDOW::IGameWindowManager> windowManager_;
		std::unique_ptr<QFE::GRAPHIC::IGraphicEngine> graphicEngine_;
		std::unique_ptr<QFE::GUI::IGuiManager> guiManager_;
		std::unique_ptr<QFE::INPUT::InputInterface> input_;
		std::unique_ptr<QFE::SCENE::ISceneManager> sceneManager_;
		std::unique_ptr<QFE::ASSET::IModelLoader> modelLoader_;
	};
}
