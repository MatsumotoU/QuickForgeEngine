#include "StandardLibrary.h"
#include "framework/application/built-in/RenderingFramework.h"
#include "components/CameraComponent.h"
#include "components/DirectionalLightComponent.h"
#include <cmath>
#include "components/MaterialComponent.h"
#include "components/ModelRenderComponent.h"
#include "components/TransformComponent.h"

void QFE::FRAMEWORK::DrawScene(
	QFE::FRAMEWORK::IQuickForgeEngine* engine,
	QFE::SCENE::SceneHandle targetScene,
	QFE::GRAPHIC::RenderTargetHandle renderTarget,
	QFE::GRAPHIC::DepthStencilHandle depth) {

	// エンジンが存在しないか、描画対象が無い場合終了
	if (!engine || renderTarget == GRAPHIC::RenderTargetHandle::Invalid) {
		return;
	}
	// 今回使う機能を取得する
	QFE::SCENE::ISceneManager* sceneManager = engine->GetSceneInterface();
	QFE::GRAPHIC::IGraphicEngine* graphics = engine->GetGraphicInterface();
	if (!sceneManager || !graphics) {
		return;
	}
	// エンティティマネージャの取得
	const EntityManager* entities = sceneManager->GetEntityManager(targetScene);
	if (!entities) {
		return;
	}

	// メイン指定が重複した場合は既存の UpdateMainCamera と同じく最後の指定を使う。
	const SCENE::CameraComponent* camera = nullptr;
	uint32_t cameraId = 0;
	entities->Each<SCENE::CameraComponent>([&](uint32_t id, const SCENE::CameraComponent& candidate) {
		if (candidate.isMainCamera) {
			camera = &candidate;
			cameraId = id;
		}
	});
	if (camera) {
		// 移動処理が更新する Transform を優先し、カメラ単体の場合は自身の姿勢を使う。
		const auto* transform = entities->GetComponentPtr<SCENE::TransformComponent>(cameraId);
		const float width = std::abs(camera->right_ - camera->left_);
		const float height = std::abs(camera->top_ - camera->bottom_);
		// SetCamera は幅・高さがゼロだと例外になるため、有効な範囲だけ反映する。
		if (width > 0 && height > 0 && std::isfinite(width) && std::isfinite(height)) {
			graphics->SetCamera(transform ? transform->transform : camera->transform,
				width, height, camera->fovY_, camera->nearZ_, camera->farZ_);
		}
	}

	// 平行光にはメイン指定がないため、走査順で最後の一灯だけを設定する。
	const SCENE::DirectionalLightComponent* light = nullptr;
	entities->Each<SCENE::DirectionalLightComponent>([&](uint32_t, const SCENE::DirectionalLightComponent& candidate) {
		light = &candidate;
	});
	if (light) {
		// コンポーネントに色の指定がないため、マテリアルの色を変えない白色光を使う。
		graphics->SetDirectionalLight(SCENE::DirectionalLightComponent::NormalizeDirection(light->direction),
			{ 1.0f, 1.0f, 1.0f, 1.0f }, light->intensity);
	}

	// 同じ描画先に複数のシーンを重ねられるよう、ここでは描画先の設定だけを行う。
	graphics->SetRenderTarget(renderTarget, depth);
	entities->Each<SCENE::ModelRenderComponent, SCENE::TransformComponent>(
		[&](uint32_t id, const SCENE::ModelRenderComponent& model, const SCENE::TransformComponent& transform) {
			const SCENE::MaterialComponent* material = entities->GetComponentPtr<SCENE::MaterialComponent>(id);
			if (!material) {
				return;
			}

			// canRender は読み込み直後には未設定なので、現在のエンジンで取得できるメッシュを描画する。
			const QFE::GRAPHIC::MeshHandle mesh = engine->GetMesh(model.modelName);
			if (mesh == GRAPHIC::MeshHandle::Invalid) {
				return;
			}

			// テクスチャが未指定・未登録の場合は DrawMesh3D の白テクスチャで色を反映する。
			QFE::GRAPHIC::TextureHandle texture = GRAPHIC::TextureHandle::Invalid;
			if (!model.textureName.empty()) {
				texture = engine->GetImage(model.modelName);
			}
				
			graphics->DrawMesh3D(mesh, transform.transform, material->albedoColor, texture, material->uvTransform);
		});
}
