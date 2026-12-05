#pragma once
#include "framework/graphic/GraphicEngineFeatureState.h"
#include "math/transform/Transform.h"
#include "math/vector/Vector2.h"
#include "math/vector/Vector4.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace QFE::WINDOW {
	class IGameWindowManager;
}

namespace QFE::GRAPHIC {
	class IGraphicEngine;
}

namespace QFE::FRAMEWORK {

	/// @brief フレームワークがアプリに渡す描画先の ID。Graphics の型への変換は実装側で行う。
	enum class RenderTargetHandle : uint32_t { SwapChain = 0, Invalid = UINT32_MAX };
	/// @brief フレームワークのテクスチャ読み込みで取得する ID。
	enum class TextureHandle : uint32_t { Invalid = UINT32_MAX };
	/// @brief 頂点・ピクセルシェーダーの組と、モデルの描画設定を識別する ID。
	enum class ShaderPairHandle : uint32_t { Invalid = UINT32_MAX };
	enum class PSOHandle : uint32_t { Invalid = UINT32_MAX };

	/// @brief 同じシェーダーペアでモデルの面の描き方を指定する。
	enum class ModelRasterizer : uint32_t { Solid, Wireframe, CullNone };

	/// @brief アプリから受け取ったモデルの描画要求を、フレームの共通描画処理に渡す。
	class ModelDrawQueue {
	public:
		struct Request {
			QFE::MATH::EulerTransform transform;
			QFE::MATH::Vector4 color;
			std::string modelName;
			bool castShadow;
			bool receiveShadow;
			PSOHandle pipeline;
		};

		/// @brief ワールド座標にモデルを 1 フレーム表示する。PSO を省略すると既定のモデル描画設定を使う。
		void DrawModel(const QFE::MATH::Vector3& position, const QFE::MATH::Vector4& color,
			const std::string& modelName, PSOHandle pipeline = PSOHandle::Invalid);

		/// @brief 地面に置く目印など、回転・拡縮や影の設定が必要なモデルを描画する。
		void DrawModel(const QFE::MATH::EulerTransform& transform, const QFE::MATH::Vector4& color,
			const std::string& modelName, bool castShadow, bool receiveShadow,
			PSOHandle pipeline = PSOHandle::Invalid);

		/// @brief 共通描画処理が使用した要求を破棄する。バッファは次のフレームで再利用する。
		void Clear() { requests_.clear(); }
		[[nodiscard]] const std::vector<Request>& GetRequests() const { return requests_; }

	private:
		std::vector<Request> requests_;
	};

	/// @brief アプリから受け取った画像と文字を、同じフレームの画面に重ねる。
	class ScreenDrawQueue {
	public:
		struct ImageRequest {
			QFE::MATH::Vector2 position;
			QFE::MATH::Vector2 size;
			QFE::MATH::Vector4 color;
			std::string imageName;
		};
		struct TextRequest {
			QFE::MATH::Vector2 position;
			float fontSize;
			QFE::MATH::Vector4 color;
			std::string text;
			std::string fontName;
		};

		/// @brief 画像の左上と幅・高さをピクセルで指定する。画像名はアセットフォルダーからの相対パスを使える。
		void DrawImage(const QFE::MATH::Vector2& position, const QFE::MATH::Vector2& size,
			const QFE::MATH::Vector4& color, const std::string& imageName);

		/// @brief 文字列の左上とフォントサイズをピクセルで指定する。フォント名には fonts 内の拡張子なしの名前を使う。
		void DrawText2D(const QFE::MATH::Vector2& position, float fontSize,
			const QFE::MATH::Vector4& color, const std::string& text, const std::string& fontName);

		/// @brief 共通描画処理が使用した要求を破棄する。表示し続けるには毎フレーム登録する。
		void Clear() { images_.clear(); texts_.clear(); }
		[[nodiscard]] const std::vector<ImageRequest>& GetImages() const { return images_; }
		[[nodiscard]] const std::vector<TextRequest>& GetTexts() const { return texts_; }

	private:
		std::vector<ImageRequest> images_;
		std::vector<TextRequest> texts_;
	};

	/// @brief グラフィックエンジンを生成する関数.ウィンドウのハンドルを引数に取ります.
	std::unique_ptr<QFE::GRAPHIC::IGraphicEngine> CreateGraphicEngine(
		const QFE::WINDOW::IGameWindowManager& windowManager,
		const QFE::FRAMEWORK::GraphicEngineFeatureState& featureState,
		uint32_t meshCapacity = 0);

	/// @brief 指定したグラフィック機能が初期化済みで利用可能かを取得します。
	[[nodiscard]] bool IsGraphicEngineFeatureAvailable(
		const QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		QFE::FRAMEWORK::GraphicEngineFeature feature);

	/// @brief エディターに表示するシーン描画先と GUI 用のテクスチャ ID を作る。
	/// @details 描画先のハンドルは共有データとして返し、API 固有のリソース操作は実装側で行う。
	/// @return 作成できた場合は true。失敗時は呼び出し元で初期化を中止する。
	bool CreateEditorSceneTexture(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		RenderTargetHandle& outRenderTargetHandle,
		uintptr_t& outGuiTextureId,
		uint32_t width, uint32_t height);

	/// @brief グラフィックエンジンで描画する前の処理を行う関数
	bool PreDrawGraphicEngine(QFE::GRAPHIC::IGraphicEngine* graphicEngine);

	/// @brief グラフィックエンジンで描画した後の処理を行う関数
	bool PostDrawGraphicEngine(QFE::GRAPHIC::IGraphicEngine* graphicEngine);

	/// @brief 深度ステンシルを使用せずにスワップチェーンを描画先へ設定する関数
	bool SetSwapChainRenderTarget(QFE::GRAPHIC::IGraphicEngine& graphicEngine);

	/// @brief グラフィックエンジンを終了する関数
	bool ShutdownGraphicEngine(QFE::GRAPHIC::IGraphicEngine* graphicEngine);
}
