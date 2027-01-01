#pragma once
#include <d3d12.h>

#include "core/graphic/data/CameraData.h"
#include "math/transform/Transform.h"
#include "graphics/dx12/GraphicEngineHandleTypes.h"

namespace QFE::GRAPHIC {
	class DirectXCommandManager;
	class RenderPass;
	class DirectXResourceContainer;
	class GraphicPipelineManager;
	class DirectXResourceAllocator;
	class TextureLoader;
	class MeshRegister;
}

namespace QFE::GRAPHIC {
	/// @brief モデルのレンダリング指示をコマンドに積むクラス
	class RenderCommandExecuter {
	public:
		/// @brief 初期化
		void Initialize(
			DirectXCommandManager* commandManager,
			RenderPass* renderPass,
			DirectXResourceContainer* resourceContainer,
			GraphicPipelineManager* graphicPipelineManager,
			DirectXResourceAllocator* resourceAllocator,
			TextureLoader* textureLoader,
			MeshRegister* meshRegister);
		/// @brief 終了処理
		void Finalize();

		/// @brief 姿勢と投影条件をまとめて反映し、次のカメラ設定まで使用する。
		void SetCurrentCamera(const QFE::MATH::CameraData& camera);
		/// @brief ライトの方向を設定します
		void SetCurrentDirectionalLight(
			const QFE::MATH::Vector3& dir, const QFE::MATH::Vector4& color, float intensity);
		/// @brief 以降の3D描画で使うキューブマップを設定する。Invalid で黒の既定値に戻す。
		void SetCurrentCubeMap(TextureHandle cubeMap);
		/// @brief カメラを中心にして、設定済みのキューブマップを背景に描く。
		void DrawSkyBox();
		/// @brief 後にやる描画先を設定 
		void SetRenderTarget(RenderTargetHandle renderTarget, DepthStencilHandle depthStencil);

		/// @brief 親の変換を含むワールド行列を使って3Dモデルを描画する
		void DrawMesh3D(MeshHandle mesh, const QFE::MATH::Matrix4x4& world,
			const QFE::MATH::Vector4& color, TextureHandle texture,
			const QFE::MATH::EulerTransform& uvTransform, bool isPerspective = true,
			float metallic = 0.0f, float smoothness = 0.0f);
		/// @brief 基本的な2D描画をします
		void DrawMesh2D(TextureHandle texture,const QFE::MATH::EulerTransform& transform,
			const QFE::MATH::Vector4& color, const QFE::MATH::EulerTransform& uvTransform,
			bool isPerspective = false);
		/// @brief ある視点からの深度値
		void DrawDepth3D(
			const DepthStencilHandle depth, const MeshHandle mesh,
			const QFE::MATH::EulerTransform& objTransform,
			const QFE::MATH::CameraData& viewPointData);

	private:
		// 使う機能の保持
		DirectXCommandManager* commandManager_;
		RenderPass* renderPass_;
		DirectXResourceContainer* resourceContainer_;
		GraphicPipelineManager* graphicPipelineManager_;
		DirectXResourceAllocator* resourceAllocator_;
		TextureLoader* textureLoader_;
		MeshRegister* meshRegister_ = nullptr;

		D3D12_VIEWPORT viewport_;// ビューポートのコンテナ
		D3D12_RECT scissorRect_;// シザリング矩形のコンテナ

		// かめら
		QFE::MATH::Matrix4x4 currentOrthographicProjection_ = QFE::MATH::Matrix4x4::MakeIdentity4x4();
		QFE::MATH::Matrix4x4 currentOrthographicViewProjection_ = QFE::MATH::Matrix4x4::MakeIdentity4x4();
		QFE::MATH::Matrix4x4 currentPerspectiveViewProjection_ = QFE::MATH::Matrix4x4::MakeIdentity4x4();
		QFE::MATH::Vector3 currentCameraPosition_{};
		// ライト
		QFE::MATH::Vector3 currentDirectionalLightDir_;
		QFE::MATH::Vector4 currentDirectionalLightColor_;
		float currentIntensity_;

		// 未指定時は DrawMesh3D で黒のキューブマップを割り当てる。
		TextureHandle currentCubeTexture_ = TextureHandle::Invalid;
		MeshHandle skyBoxMesh_ = MeshHandle::Invalid;
		bool hasDepth_ = false;

		// スプライト用のメッシュ
		MeshHandle spriteBasicMesh_ = MeshHandle::Invalid;

		// 深度かいた後の復活用
		RenderTargetHandle currentRenderTargetHandle_ = RenderTargetHandle::Invalid;
		DepthStencilHandle currentDepthStencilHandle_ = DepthStencilHandle::Invalid;

	};
}
