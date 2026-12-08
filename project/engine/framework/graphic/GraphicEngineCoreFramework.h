#pragma once
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <vector>
#include "resources/shaders/shaderStructs/hlslTypeToCpp.h"
#include "core/math/transform/Transform.h"
#include "GraphicFrameworkHandle.h"

namespace QFE::WINDOW {
	class IGameWindowManager;
}

namespace QFE::GRAPHIC {
	class IGraphicEngine;
	enum class RenderTargetHandle : uint32_t;
}

namespace QFE::FRAMEWORK {
	/// @brief GUI ツールをエンジンのシーン用シェーダーに依存させないため、用途を指定する。
	enum class GraphicEngineUsage {
		SceneRendering,
		GuiOnly
	};

	/// @brief ウィンドウと用途に応じてグラフィックエンジンを生成する。
	std::unique_ptr<QFE::GRAPHIC::IGraphicEngine> CreateGraphicEngine(
		const QFE::WINDOW::IGameWindowManager& windowManager,
		GraphicEngineUsage usage,
		uint32_t meshCapacity = 0);

	/// @brief グラフィックエンジンで描画する前の処理を行う関数
	bool PreDrawGraphicEngine(QFE::GRAPHIC::IGraphicEngine* graphicEngine);

	/// @brief グラフィックエンジンで描画した後の処理を行う関数
	bool PostDrawGraphicEngine(QFE::GRAPHIC::IGraphicEngine* graphicEngine);

	/// @brief 深度ステンシルを使用せずにスワップチェーンを描画先へ設定する関数
	bool SetSwapChainRenderTarget(QFE::GRAPHIC::IGraphicEngine& graphicEngine);

	/// @brief グラフィックエンジンを終了する関数
	bool ShutdownGraphicEngine(QFE::GRAPHIC::IGraphicEngine* graphicEngine);
}

namespace QFE::FRAMEWORK {
	/// @brief 指定したファイルのテクスチャを GPU に登録し、描画用のハンドルを返す。
	/// @details 同じパスを再度指定したときは、テクスチャローダーのキャッシュを利用する。
	/// @return エンジンやファイルが利用できない場合、または登録に失敗した場合は TextureHandle::Invalid。
	[[nodiscard]] TextureHandle LoadTextureFromFile(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		const std::filesystem::path& filePath);

	/// @brief エディターに表示するシーン描画先と GUI 用のテクスチャ ID を作る。
	/// @details 描画先のハンドルは共有データとして返し、API 固有のリソース操作は実装側で行う。
	/// @return 作成できた場合は true。失敗時は呼び出し元で初期化を中止する。
	bool CreateEditorSceneTexture(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		QFE::GRAPHIC::RenderTargetHandle& outRenderTargetHandle,
		uintptr_t& outGuiTextureId,
		uint32_t width, uint32_t height);

	/// @brief 頂点とインデックスを GPU に登録する。同名のメッシュはフレーム終了時に差し替える。
	/// @details シーン描画用のエンジンに作成時のメッシュ登録枠が必要。
	/// @return 登録に失敗した場合は MeshHandle::Invalid。
	[[nodiscard]] MeshHandle RegisterModel(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine, const std::string& name,
		std::span<const MeshVertexData> vertices, std::span<const uint32_t> indices);

	/// @brief 以降の DrawModel が使うカメラを選ぶ。投影には描画先の縦横比で標準の透視投影を使う。
	bool TargetCamera(QFE::GRAPHIC::IGraphicEngine* graphicEngine, const QFE::MATH::EulerTransform& transform);

	/// @brief このフレームの標準モデル描画に依頼を追加する。表示するフレームごとに呼ぶ。
	/// @param textureHandle TextureHandle::Invalid を指定すると白テクスチャを使用する。
	/// @param material x はメタリック、y は滑らかさ、z は影を受けるか、w は影を落とすか。影フラグは正の値で有効。
	/// @details カメラ未指定のフレームはビュー射影に単位行列を使う。
	/// @return 依頼を受け付けた場合は true。実際の描画は EnginePostDraw で行う。
	/// 変換と材質は参照で受け取り、描画コマンドに必要な値だけを保存する。
	bool DrawModel(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine, MeshHandle meshHandle,
		const QFE::MATH::EulerTransform& transform, const QFE::MATH::Vector4& color,
		TextureHandle textureHandle, const QFE::MATH::Vector4& material);
}
