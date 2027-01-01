#include "StandardLibrary.h"
#include "framework/application/built-in/RenderingFramework.h"
#include "components/CameraComponent.h"
#include "components/DirectionalLightComponent.h"
#include "components/MaterialComponent.h"
#include "components/ModelRenderComponent.h"
#include "components/SceneRenderingComponent.h"
#include "components/SkyBoxComponent.h"
#include "components/SpriteRenderComponent.h"
#include "components/SubSceneComponent.h"
#include "components/TransformComponent.h"
#include "components/TransformHierarchy.h"
#include <algorithm>
#include <cmath>
#include <unordered_set>
#include <vector>

namespace {
	/// @brief 同じエンティティの参照先が描画済みなら通常の画像より優先する
	QFE::GRAPHIC::TextureHandle ResolveTexture(QFE::FRAMEWORK::IQuickForgeEngine& engine,
		const QFE::EntityManager& entities, uint32_t id, const std::string& imageName,
		const QFE::FRAMEWORK::SceneDrawContext* context) {
		if (context) {
			const auto* rendering = entities.GetComponentPtr<QFE::SCENE::SceneRenderingComponent>(id);
			if (rendering && !rendering->sceneName.empty()) {
				const auto scene = context->sceneInstanceMap.find(rendering->sceneName);
				if (scene != context->sceneInstanceMap.end()) {
					const auto texture = context->renderedTextures.find(scene->second);
					if (texture != context->renderedTextures.end()) return texture->second;
				}
			}
		}
		return engine.GetImage(imageName);
	}

	/// @brief 依存先の探索を繰り返さずに単一シーンを描画する
	void DrawSceneInternal(
		QFE::FRAMEWORK::IQuickForgeEngine* engine,
		QFE::SCENE::SceneInstanceHandle targetScene,
		const QFE::MATH::CameraData* camera,
		QFE::GRAPHIC::RenderTargetHandle renderTarget,
		QFE::GRAPHIC::DepthStencilHandle depth,
		const QFE::FRAMEWORK::SceneDrawContext* context = nullptr) {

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
		DrawModels(*engine, *entities, context);
		if (depth != QFE::GRAPHIC::DepthStencilHandle::Invalid) {
			graphics->DrawSkyBox();
		}
		// スプライトは深度を書き込まないため、空の後に合成する。
		DrawSprites(*engine, *entities, context);
	}
}

void QFE::FRAMEWORK::SceneDrawContext::RegisterSubScenes(
	SCENE::ISceneManager& scenes, SCENE::SceneInstanceHandle root, bool includeTextures) {
	std::unordered_set<SCENE::SceneInstanceHandle> visited;
	auto visit = [&](auto&& self, SCENE::SceneInstanceHandle current) -> void {
		const auto* entities = scenes.GetEntityManager(current);
		if (!entities || !visited.insert(current).second) return;
		auto registerReference = [&](uint32_t, const auto& sub) {
			if (sub.sceneName.empty()) return;
			// ゲームが登録済みのインスタンスを優先し 同じ参照名で二重に生成しない
			auto it = sceneInstanceMap.find(sub.sceneName);
			if (it == sceneInstanceMap.end()) {
				const auto data = scenes.GetSceneData(sub.sceneName);
				if (data == SCENE::SceneDataHandle::Invalid) return;
				const auto child = scenes.CreateScene(data);
				if (child == SCENE::SceneInstanceHandle::Invalid) return;
				it = sceneInstanceMap.emplace(sub.sceneName, child).first;
			}
			self(self, it->second);
		};
		entities->Each<SCENE::SubSceneComponent>(registerReference);
		if (includeTextures) entities->Each<SCENE::SceneRenderingComponent>(registerReference);
	};
	visit(visit, root);
}

QFE::MoveToTopStack<QFE::SCENE::SceneInstanceHandle> QFE::FRAMEWORK::BuildSceneDrawOrder(
	IQuickForgeEngine& engine, SCENE::SceneInstanceHandle finalDrawSceneHandle,
	const std::unordered_map<std::string, SCENE::SceneInstanceHandle>& sceneInstanceMap) {
	MoveToTopStack<SCENE::SceneInstanceHandle> result;
	auto* scenes = engine.GetSceneInterface();
	if (!scenes) return result;

	// 現在の経路だけで循環を判定し 別経路で共有する参照先は再び先頭に移す
	std::unordered_set<SCENE::SceneInstanceHandle> visiting;
	auto searchScene = [&](auto&& self, SCENE::SceneInstanceHandle current, bool separateTarget) -> void {
		auto* entities = scenes->GetEntityManager(current);
		if (!entities || !visiting.insert(current).second) return;

		// サブシーンは親の描画先を共有し 内部のテクスチャ参照だけを事前描画する
		if (separateTarget) result.Push(current);
		entities->Each<SCENE::SceneRenderingComponent>(
			[&](uint32_t, const SCENE::SceneRenderingComponent& rendering) {
				const auto it = sceneInstanceMap.find(rendering.sceneName);
				if (it != sceneInstanceMap.end()) self(self, it->second, true);
			});
		entities->Each<SCENE::SubSceneComponent>([&](uint32_t, const SCENE::SubSceneComponent& sub) {
			if (!sub.visible || sub.sceneName.empty()) return;
			const auto it = sceneInstanceMap.find(sub.sceneName);
			if (it != sceneInstanceMap.end()) self(self, it->second, false);
		});
		visiting.erase(current);
	};

	searchScene(searchScene, finalDrawSceneHandle, true);
	return result;
}

void QFE::FRAMEWORK::DrawScene(IQuickForgeEngine* engine, SCENE::SceneInstanceHandle targetScene,
	GRAPHIC::RenderTargetHandle renderTarget, GRAPHIC::DepthStencilHandle depth, const SceneDrawContext* context) {
	DrawSceneInternal(engine, targetScene, nullptr, renderTarget, depth, context);
}

void QFE::FRAMEWORK::DrawScene(IQuickForgeEngine* engine, SCENE::SceneInstanceHandle targetScene,
	const MATH::CameraData& camera, GRAPHIC::RenderTargetHandle renderTarget, GRAPHIC::DepthStencilHandle depth,
	const SceneDrawContext* context) {
	DrawSceneInternal(engine, targetScene, &camera, renderTarget, depth, context);
}

void QFE::FRAMEWORK::DrawScene(
	IQuickForgeEngine* engine, SCENE::SceneInstanceHandle targetScene,
	SceneDrawContext& context, GRAPHIC::RenderTargetHandle renderTarget) {
	if (!engine || renderTarget == GRAPHIC::RenderTargetHandle::Invalid) return;
	auto drawOrder = BuildSceneDrawOrder(*engine, targetScene, context.sceneInstanceMap);
	if (drawOrder.Empty()) return;

	// バッファ不足でも最終シーンを表示できるように深度を先に確保する
	const auto finalDepth = context.depthPool.Acquire().value_or(GRAPHIC::DepthStencilHandle::Invalid);
	if (finalDepth == GRAPHIC::DepthStencilHandle::Invalid) {
		QFE_LOG("Missing final scene depth buffer", LogLevel::Warning);
	}
	DrawSceneTextures(*engine, context, std::move(drawOrder), renderTarget);
	DrawSceneInternal(engine, targetScene, nullptr, renderTarget, finalDepth, &context);
}

void QFE::FRAMEWORK::DrawSceneTextures(IQuickForgeEngine& engine, SceneDrawContext& context,
	MoveToTopStack<SCENE::SceneInstanceHandle> drawOrder, GRAPHIC::RenderTargetHandle finalTarget) {
	if (drawOrder.Size() <= 1) return;
	auto* graphics = engine.GetGraphicInterface();
	if (!graphics) return;
	if (drawOrder.Size() - 1 > context.offscreenPool.AvailableSize() ||
		drawOrder.Size() - 1 > context.depthPool.AvailableSize()) {
		QFE_LOG("Insufficient scene render buffers", LogLevel::Warning);
	}

	// 最後の要素は各ビューがそれぞれのカメラと深度で描画する
	while (drawOrder.Size() > 1) {
		const auto current = drawOrder.Pop();

		// 未描画の参照先は通常の画像に戻すため結果を登録しない
		if (context.depthPool.IsExhausted()) continue;
		const auto offscreen = context.offscreenPool.Acquire();
		if (!offscreen || *offscreen == GRAPHIC::RenderTargetHandle::Invalid ||
			*offscreen == GRAPHIC::RenderTargetHandle::SwapChain || *offscreen == finalTarget) continue;
		const auto depth = context.depthPool.Acquire();
		if (!depth || *depth == GRAPHIC::DepthStencilHandle::Invalid) continue;
		DrawSceneInternal(&engine, current, nullptr, *offscreen, *depth, &context);
		// 描画完了後に読み取り用へ遷移し 後続シーンで共有する
		const auto texture = graphics->GetRenderTargetTexture(*offscreen);
		if (texture != GRAPHIC::TextureHandle::Invalid) context.renderedTextures[current] = texture;
	}
}

void QFE::FRAMEWORK::DrawModels(IQuickForgeEngine& engine, const EntityManager& entities, const SceneDrawContext* context) {
	GRAPHIC::IGraphicEngine* graphics = engine.GetGraphicInterface();
	if (!graphics) {
		return;
	}
	auto* scenes = context ? engine.GetSceneInterface() : nullptr;
	// 同じインスタンスの別配置を許すため 現在の祖先だけを記録する
	std::vector<const EntityManager*> ancestors;
	auto draw = [&](auto&& self, const EntityManager& current, const MATH::Matrix4x4* parentWorld) -> void {
		current.Each<SCENE::ModelRenderComponent, SCENE::TransformComponent>(
			[&](uint32_t id, const SCENE::ModelRenderComponent& model, const SCENE::TransformComponent& transform) {
				const auto* material = current.GetComponentPtr<SCENE::MaterialComponent>(id);
				if (!material) return;
				const auto mesh = engine.GetMesh(model.modelName);
				if (mesh == GRAPHIC::MeshHandle::Invalid) return;

				// 共有元の Transform は変更せず 配置ごとにシーン内の親子変換を合成する
				const auto world = parentWorld
					? SCENE::GetWorldMatrix(current, id) * *parentWorld
					: MATH::Matrix4x4::MakeAffineMatrix(transform.transform);
				const auto texture = ResolveTexture(engine, current, id, model.textureName, context);
				graphics->DrawMesh3D(mesh, world, material->albedoColor, texture, material->uvTransform,
					true, material->metallic, material->smoothness);
			});
		if (!scenes) return;
		ancestors.push_back(&current);
		current.Each<SCENE::SubSceneComponent>([&](uint32_t id, const SCENE::SubSceneComponent& sub) {
			if (!sub.visible || sub.sceneName.empty()) return;
			const auto it = context->sceneInstanceMap.find(sub.sceneName);
			if (it == context->sceneInstanceMap.end()) return;
			const auto* child = scenes->GetEntityManager(it->second);
			if (!child || std::find(ancestors.begin(), ancestors.end(), child) != ancestors.end()) return;
			auto origin = SCENE::GetWorldMatrix(current, id);
			if (parentWorld) origin = origin * *parentWorld;
			self(self, *child, &origin);
		});
		ancestors.pop_back();
	};
	draw(draw, entities, nullptr);
}

void QFE::FRAMEWORK::DrawSprites(IQuickForgeEngine& engine, const EntityManager& entities, const SceneDrawContext* context) {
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
		const auto texture = ResolveTexture(engine, entities, item.id, item.sprite->textureName, context);
		graphics->DrawSprite2D(texture, item.transform->transform, item.material->albedoColor, item.material->uvTransform);
	}
}

QFE::GRAPHIC::RenderTargetHandle QFE::FRAMEWORK::CreateOffscreen(
	IQuickForgeEngine* engine, uint32_t width, uint32_t height) {

	if (!engine) {
		return QFE::GRAPHIC::RenderTargetHandle::Invalid;
	}
	QFE::GRAPHIC::IGraphicEngine* graphic = engine->GetGraphicInterface();
	if (!graphic) {
		return QFE::GRAPHIC::RenderTargetHandle::Invalid;
	}

	return graphic->CreateOffscreen(width, height);
}

QFE::GRAPHIC::DepthStencilHandle QFE::FRAMEWORK::CreateDepth(
	IQuickForgeEngine* engine,uint32_t width, uint32_t height) {

	if (!engine) {
		return QFE::GRAPHIC::DepthStencilHandle::Invalid;
	}
	QFE::GRAPHIC::IGraphicEngine* graphic = engine->GetGraphicInterface();
	if (!graphic) {
		return QFE::GRAPHIC::DepthStencilHandle::Invalid;
	}

	return graphic->CreateDepthStencilBuffer(width, height);
}
