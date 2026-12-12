#pragma once
#include <d3d12.h>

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

		/// @brief カメラを設定します
		void SetCurrentCamera(
			const QFE::MATH::EulerTransform& transform,
			float fov, float width, float height, float nearClip, float farClip);
		/// @brief ライトの方向を設定します
		void SetCurrentDirectionalLight(
			const QFE::MATH::Vector3& dir, const QFE::MATH::Vector4& color, float intensity);
		/// @brief 後にやる描画先を設定 
		void SetRenderTarget(RenderTargetHandle renderTarget,DepthStencilHandle depthStencile);

		/// @brief 基本的な3D描画をします
		void DrawMesh3D(MeshHandle mesh, const QFE::MATH::EulerTransform& transform,
			const QFE::MATH::Vector4& color, TextureHandle texture,
			const QFE::MATH::EulerTransform& uvTransform,bool isPerspective = true);
		/// @brief 基本的な2D描画をします
		void DrawMesh2D(TextureHandle texture,const QFE::MATH::EulerTransform& transform,
			const QFE::MATH::Vector4& color, const QFE::MATH::EulerTransform& uvTransform,
			bool isPerspective = false);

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
		QFE::MATH::Matrix4x4 currentOrthographicViewProjection_ = QFE::MATH::Matrix4x4::MakeIdentity4x4();
		QFE::MATH::Matrix4x4 currentPerspectiveViewProjection_ = QFE::MATH::Matrix4x4::MakeIdentity4x4();
		QFE::MATH::Vector3 currentCameraPosition_{};
		// ライト
		QFE::MATH::Vector3 currentDirectionalLightDir_;
		QFE::MATH::Vector4 currentDirectionalLightColor_;
		float currentIntensity_;

		// キューブが残ってる
		TextureHandle currentCubeTexture_ = TextureHandle::Invalid;

		// スプライト用のメッシュ
		MeshHandle spriteBasicMesh_ = MeshHandle::Invalid;

	};
}
