#pragma once
#include <filesystem>
#include <string>
#include <vector>

#include "data/CameraData.h"
#include "data/IndexedMeshData.h"
#include "core/math/transform/Transform.h"

#include "GraphicEngineConfig.h"
#include "GraphicEngineHandlers.h"

/// @namespace QFE::GRAPHIC
/// @brief 描画に使用する関数が定義されている名前空間
namespace QFE::GRAPHIC {
	/// @brief Frameworks が描画 API に依存せず利用するグラフィックモジュールの契約。
	class IGraphicEngine {
	public:
		virtual ~IGraphicEngine() = default;

		// * 呼び出し順と呼び出し回数が決まっている関数たち * //
		/// @brief グラフィックエンジンを初期化します。
		virtual void Initialize(const GraphicEngineConfig& config) = 0;
		/// @brief 描画前処理
		virtual void PreDraw() = 0;
		/// @brief 描画後処理
		virtual void PostDraw() = 0;
		/// @brief 終了処理
		virtual void Shutdown() = 0;

		// * 生成系関数 * //
		/// @brief 描画先を生成します
		virtual RenderTargetHandle CreateOffscreen(uint32_t width, uint32_t height) = 0;
		/// @brief 深度値用バッファを生成します
		virtual DepthStencilHandle CreateDepthStencilBuffer(uint32_t width, uint32_t height) = 0;

		// * ロード関数たち * //
		/// @brief テクスチャをファイルからGPUへアップロードする関数
		virtual TextureHandle LoadTextureFromFile(const std::filesystem::path& texturePath, bool* isCubeMap = nullptr) = 0;
		/// @brief 頂点とインデックスを組にしたメッシュを GPU へ登録します。
		virtual MeshHandle RegisterIndexedMesh(const std::string& meshName,
			const QFE::MATH::IndexedMeshData& meshData) = 0;
		/// @brief レンダーターゲットのテクスチャを取得します。
		virtual TextureHandle GetRenderTargetTexture(RenderTargetHandle renderTarget) = 0;

		// * キャッシュ取得関数 * //
		/// @brief 既にロードされているテクスチャを取得します
		virtual TextureHandle GetTexture(const std::string& name, bool cube) const = 0;
		/// @brief 既にロードされているメッシュを取得します
		virtual MeshHandle GetMesh(const std::string& name) const = 0;
		/// @brief GetTexture と同じ種別で登録済みファイル名を取得する
		virtual std::vector<std::string> GetRegisteredTextureNames(bool cube = false) const = 0;
		/// @brief 描画専用の内部メッシュを除いた登録名を取得する
		virtual std::vector<std::string> GetRegisteredMeshNames() const = 0;

		//* 描画用関数 *//
		/// @brief これから先の描画指令がどこに対して行うかを決める関数,再度変更があるまで変更を保持します.設定されていない場合Swapchainに書きこまれます
		virtual void SetRenderTarget(RenderTargetHandle target, DepthStencilHandle depth) = 0;
		/// @brief 姿勢と投影条件をまとめて反映し、次のカメラ設定まで使用する。
		virtual void SetCamera(const QFE::MATH::CameraData& camera) = 0;
		/// @brief これから先の描画指令が受けるライトの方向を設定します.ないなら真上当てられる.
		virtual void SetDirectionalLight(
			const QFE::MATH::Vector3& dir,const QFE::MATH::Vector4& color,float intensity) = 0;
		/// @brief 以降のモデル描画で環境反射に使うキューブマップを設定する。Invalid で解除する。
		virtual void SetSkyBox(TextureHandle skyBox) = 0;
		/// @brief 設定済みの空を背景に描く。深度がある場合はモデルの後、ない場合はモデルの前に呼ぶ。
		virtual void DrawSkyBox() = 0;

		/// @brief BuiltInシェーダで3Dメッシュを描画します,事前にカメラや照明、描画先の設定をしてください
		virtual void DrawMesh3D(
			MeshHandle mesh, const QFE::MATH::EulerTransform& transform, 
			const QFE::MATH::Vector4& color, TextureHandle texture, 
			const QFE::MATH::EulerTransform& uvTransform, bool isPerspective = true,
			float metallic = 0.0f, float smoothness = 0.0f) = 0;
		/// @brief 親の回転と非一様スケールを合成した行列を分解せず描画する
		virtual void DrawMesh3D(
			MeshHandle mesh, const MATH::Matrix4x4& world,
			const MATH::Vector4& color, TextureHandle texture,
			const MATH::EulerTransform& uvTransform, bool isPerspective,
			float metallic, float smoothness) = 0;
		/// @brief BuiltInシェーダーでスプライトを表示します,カメラと描画先の設定をしてください
		virtual void DrawSprite2D(
			TextureHandle texture, const QFE::MATH::EulerTransform& transform,
			const QFE::MATH::Vector4& color, const QFE::MATH::EulerTransform& uvTransform,
			bool isPerspective = false) = 0;
		/// @brief ある視点からの深度値を書きます
		virtual void DrawDepth3D(
			const DepthStencilHandle depth, const MeshHandle mesh,
			const QFE::MATH::EulerTransform& objTransform,
			const QFE::MATH::CameraData& cameraData) = 0;
	};
}
