#include "ecs/entity/EntityManager.h"
#include "ecs/component/StaticComponentRegistry.h"
#include "components/ModelRenderComponent.h"
#include "components/SkeletonAnimationComponent.h"
#include "components/SpriteRenderComponent.h"
#include "components/ParticleEmitterComponent.h"
#include "components/SkyBoxComponent.h"
#include <iostream>
#include <memory>

int main() {
	QFE::StaticComponentRegistry registry;
	registry.Regist<QFE::SCENE::ModelRenderComponent>();
	registry.Regist<QFE::SCENE::SkeletonAnimationComponent>();
	registry.Regist<QFE::SCENE::SpriteRenderComponent>();
	registry.Regist<QFE::SCENE::ParticleEmitterComponent>();
	registry.Regist<QFE::SCENE::SkyBoxComponent>();
	QFE::EntityManager manager(registry);
	bool passed = true;
	const auto check = [&passed](bool condition, const char* message) {
		if (!condition) { std::cerr << message << '\n'; passed = false; }
	};

	// 同名の再登録を拒否し、登録元を破棄しても生成済みプールを使えることを確認する。
	check(!registry.Regist<QFE::SCENE::ModelRenderComponent>(), "Duplicate registration succeeded");
	registry = {};
	// モデルとアニメーションはそれぞれの保存名から独立して復元する。
	const auto id = manager.CreateEntity();
	manager.DeserializeEntityComponents(id, {
		{"ModelRenderComponent", {{"modelName", "models/walk.glb"}}},
		{"SkeletonAnimationComponent", {{"glbAnimationName", "Walk"}, {"playGlbAnimation", false},
			{"loopGlbAnimation", false}, {"glbAnimationSpeed", 2.0f}}}
	});
	const auto& animation = manager.Get<QFE::SCENE::SkeletonAnimationComponent>(id);
	check(animation.glbAnimationName == "Walk" && !animation.playGlbAnimation &&
		!animation.loopGlbAnimation && animation.glbAnimationSpeed == 2.0f, "Animation was not loaded");
	const auto saved = manager.SerializeEntityComponents(id);
	check(saved.contains("SkeletonAnimationComponent") &&
		!saved.at("ModelRenderComponent").contains("glbAnimationName"), "Animation was not serialized separately");
	const auto restoredId = manager.CreateEntity();
	manager.DeserializeEntityComponents(restoredId, saved);
	const auto* restored = manager.GetComponentPtr<QFE::SCENE::SkeletonAnimationComponent>(restoredId);
	check(restored && restored->glbAnimationName == "Walk" && restored->glbAnimationSpeed == 2.0f, "New settings did not round-trip");

	const auto noAnimationId = manager.CreateEntity();
	manager.DeserializeEntityComponents(noAnimationId, {{"ModelRenderComponent", {{"modelName", "models/walk.glb"}, {"textureName", "images/icon.png"}}}});
	check(!manager.HasComponent<QFE::SCENE::SkeletonAnimationComponent>(noAnimationId), "Removed component was recreated");
	const auto modelSaved = manager.SerializeEntityComponents(noAnimationId);
	check(modelSaved.at("ModelRenderComponent").value("modelName", "") == "models/walk.glb" &&
		modelSaved.at("ModelRenderComponent").value("textureName", "") == "images/icon.png", "Model paths did not round-trip");
	const auto effectsId = manager.CreateEntity();
	manager.DeserializeEntityComponents(effectsId, {
		{"SpriteRenderComponent", {{"textureName", "images/icon.png"}}},
		{"ParticleEmitterComponent", {{"textureName", "images/fire.png"}}},
		{"SkyBoxComponent", {{"textureName", "skybox/sky.dds"}}}});
	const auto savedEffects = manager.SerializeEntityComponents(effectsId);
	check(savedEffects.at("SpriteRenderComponent").value("textureName", "") == "images/icon.png" &&
		savedEffects.at("ParticleEmitterComponent").value("textureName", "") == "images/fire.png" &&
		savedEffects.at("SkyBoxComponent").value("textureName", "") == "skybox/sky.dds", "Image paths did not round-trip");
	return passed ? 0 : 1;
}
