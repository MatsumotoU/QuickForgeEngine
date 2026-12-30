#include "StandardLibrary.h"
#include "framework/application/built-in/RenderingFramework.h"
#include "components/CameraComponent.h"
#include "components/DirectionalLightComponent.h"
#include "components/MaterialComponent.h"
#include "components/ModelRenderComponent.h"
#include "components/SkyBoxComponent.h"
#include "components/SpriteRenderComponent.h"
#include "components/TransformComponent.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace {
	void DrawSceneInternal(
		QFE::FRAMEWORK::IQuickForgeEngine* engine,
		QFE::SCENE::SceneInstanceHandle targetScene,
		const QFE::MATH::CameraData* camera,
		QFE::GRAPHIC::RenderTargetHandle renderTarget,
		QFE::GRAPHIC::DepthStencilHandle depth) {

		// エンジンが存在しないか、描画対象が無い場合終了
		if (!engine || renderTarget == QFE::GRAPHIC::RenderTargetHandle::Invalid) {
			return;
		}
		// 今回使う機能を取得する
		QFE::SCENE::ISceneManager* sceneManager = engine->GetSceneInterface();
		QFE::GRAPHIC::IGraphicEngine* graphics = engine->GetGraphicInterface();
		if (!sceneManager || !graphics) {
			return;
		}
		// エンティティマネージャの取得
		const QFE::EntityManager* entities = sceneManager->GetEntityManager(targetScene);
		if (!entities) {
			return;
		}

		// 外部指定がある場合はシーンのカメラや Transform に上書きさせない。
		QFE::MATH::CameraData sceneCamera;
		if (!camera) {
			entities->Each<QFE::SCENE::CameraComponent>([&](uint32_t id, const QFE::SCENE::CameraComponent& candidate) {
				if (!candidate.isMainCamera) {
					return;
				}
				// 保存済みの画面端から描画サイズを求め、移動処理で更新された姿勢を優先する。
				const QFE::SCENE::TransformComponent* transform = entities->GetComponentPtr<QFE::SCENE::TransformComponent>(id);
				sceneCamera.transform = transform ? transform->transform : candidate.transform;
				sceneCamera.width = std::abs(candidate.right_ - candidate.left_);
				sceneCamera.height = std::abs(candidate.top_ - candidate.bottom_);
				sceneCamera.fov = candidate.fovY_;
				sceneCamera.nearClip = candidate.nearZ_;
				sceneCamera.farClip = candidate.farZ_;
				camera = &sceneCamera;
				});
		}
		// 無効な描画サイズで投影行列を作らず、直前の設定を維持する。
		if (camera && camera->width > 0 && camera->height > 0 &&
			std::isfinite(camera->width) && std::isfinite(camera->height)) {
			graphics->SetCamera(*camera);
		}

		// 平行光にはメイン指定がないため、走査順で最後の一灯だけを設定する。
		const QFE::SCENE::DirectionalLightComponent* light = nullptr;
		entities->Each<QFE::SCENE::DirectionalLightComponent>([&](uint32_t, const QFE::SCENE::DirectionalLightComponent& candidate) {
			light = &candidate;
			});
		if (light) {
			// コンポーネントに色の指定がないため、マテリアルの色を変えない白色光を使う。
			graphics->SetDirectionalLight(QFE::SCENE::DirectionalLightComponent::NormalizeDirection(light->direction),
				{ 1.0f, 1.0f, 1.0f, 1.0f }, light->intensity);
		}

		// 最後の指定が非表示でも、それ以前の空や別シーンの環境反射を残さない。
		const QFE::SCENE::SkyBoxComponent* skyBox = nullptr;
		entities->Each<QFE::SCENE::SkyBoxComponent>([&](uint32_t, const QFE::SCENE::SkyBoxComponent& candidate) {
			skyBox = &candidate;
			});
		graphics->SetSkyBox(skyBox && skyBox->visible
			? engine->GetSkyBoxImage(skyBox->textureName) : QFE::GRAPHIC::TextureHandle::Invalid);

		// 同じ描画先に複数のシーンを重ねられるよう、ここでは描画先の設定だけを行う。
		graphics->SetRenderTarget(renderTarget, depth);

		// 深度がなければ背景を先に描く。深度があれば3D描画の最後に空いた部分だけを埋める。
		if (depth == QFE::GRAPHIC::DepthStencilHandle::Invalid) {
			graphics->DrawSkyBox();
		}
		DrawModels(*engine, *entities);
		if (depth != QFE::GRAPHIC::DepthStencilHandle::Invalid) {
			graphics->DrawSkyBox();
		}
		// スプライトは深度を書き込まないため、空の後に合成する。
		DrawSprites(*engine, *entities);
	}
}

void QFE::FRAMEWORK::DrawScene(IQuickForgeEngine* engine, SCENE::SceneInstanceHandle targetScene,
	GRAPHIC::RenderTargetHandle renderTarget, GRAPHIC::DepthStencilHandle depth) {
	DrawSceneInternal(engine, targetScene, nullptr, renderTarget, depth);
}

void QFE::FRAMEWORK::DrawScene(IQuickForgeEngine* engine, SCENE::SceneInstanceHandle targetScene,
	const MATH::CameraData& camera, GRAPHIC::RenderTargetHandle renderTarget, GRAPHIC::DepthStencilHandle depth) {
	DrawSceneInternal(engine, targetScene, &camera, renderTarget, depth);
}

void QFE::FRAMEWORK::DrawModels(IQuickForgeEngine& engine, const EntityManager& entities) {
	GRAPHIC::IGraphicEngine* graphics = engine.GetGraphicInterface();
	if (!graphics) {
		return;
	}
	entities.Each<SCENE::ModelRenderComponent, SCENE::TransformComponent>(
		[&](uint32_t id, const SCENE::ModelRenderComponent& model, const SCENE::TransformComponent& transform) {
			const SCENE::MaterialComponent* material = entities.GetComponentPtr<SCENE::MaterialComponent>(id);
			if (!material) {
				return;
			}

			// canRender は読み込み直後には未設定なので、現在のエンジンで取得できるメッシュを描画する。
			const QFE::GRAPHIC::MeshHandle mesh = engine.GetMesh(model.modelName);
			if (mesh == GRAPHIC::MeshHandle::Invalid) {
				return;
			}

			// テクスチャが未指定・未登録の場合は DrawMesh3D の白テクスチャで色を反映する。
			const GRAPHIC::TextureHandle texture = engine.GetImage(model.textureName);
			graphics->DrawMesh3D(mesh, transform.transform, material->albedoColor, texture, material->uvTransform,
				true, material->metallic, material->smoothness);
		});
}

void QFE::FRAMEWORK::DrawSprites(IQuickForgeEngine& engine, const EntityManager& entities) {
	GRAPHIC::IGraphicEngine* graphics = engine.GetGraphicInterface();
	if (!graphics) {
		return;
	}

	// 描画順を整えるために ECS の格納順は変更せず、この呼び出し中だけ参照を保持する。
	struct SpriteDrawItem {
		uint32_t id;
		const SCENE::SpriteRenderComponent* sprite;
		const SCENE::TransformComponent* transform;
		const SCENE::MaterialComponent* material;
	};
	std::vector<SpriteDrawItem> items;
	entities.Each<SCENE::SpriteRenderComponent, SCENE::TransformComponent>(
		[&](uint32_t id, const SCENE::SpriteRenderComponent& sprite, const SCENE::TransformComponent& transform) {
			if (!sprite.visible) {
				return;
			}
			if (const SCENE::MaterialComponent* material = entities.GetComponentPtr<SCENE::MaterialComponent>(id)) {
				items.push_back({ id, &sprite, &transform, material });
			}
		});

	// 既存の DrawSceneSprites と同じく、同順位では ID の小さいものから描画する。
	std::sort(items.begin(), items.end(), [](const SpriteDrawItem& a, const SpriteDrawItem& b) {
		if (a.sprite->drawOrder != b.sprite->drawOrder) {
			return a.sprite->drawOrder < b.sprite->drawOrder;
		}
		return a.id < b.id;
	});

	for (const SpriteDrawItem& item : items) {
		// 画像が未指定・未登録なら Invalid をそのまま渡し、DrawSprite2D の白テクスチャにマテリアル色を反映する。
		const GRAPHIC::TextureHandle texture = engine.GetImage(item.sprite->textureName);
		graphics->DrawSprite2D(texture, item.transform->transform, item.material->albedoColor, item.material->uvTransform);
	}
}

QFE::GRAPHIC::DepthStencilHandle QFE::FRAMEWORK::CreateDepth(
	IQuickForgeEngine* engine,
	uint32_t width, uint32_t height) {

	if (!engine) {
		return QFE::GRAPHIC::DepthStencilHandle::Invalid;
	}
	QFE::GRAPHIC::IGraphicEngine* graphic = engine->GetGraphicInterface();
	if (!graphic) {
		return QFE::GRAPHIC::DepthStencilHandle::Invalid;
	}

	return graphic->CreateDepthStencilBuffer(width, height);
}
