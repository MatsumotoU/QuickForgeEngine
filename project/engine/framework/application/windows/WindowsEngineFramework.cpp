#include "framework/application/WindowsEngineFramework.h"
#include "core/interface/IGameSystem.h"
#include "framework/application/RetiredModelResources.h"
#include "framework/application/CinematicBars.h"
#include "EngineDefines.h"

#include "graphics/D3D12GraphicEngine.h"
#include "graphics/dx12/MeshManager.h"
#include "graphics/interface/DirectXResourceFramework.h"
#include "graphics/interface/DirectXRenderFramework.h"
#include "core/module-interface/IGuiManager.h"
#include "framework/window/WindowCoreFrameWork.h"
#include "framework/graphic/GraphicEngineCoreFramework.h"
#include "framework/gui/GuiCoreFramework.h"
#include "framework/assets/AssetsCoreFramework.h"
#include "core/module-interface/InputInterface.h"
#include "scene/SceneManager.h"
#include "components/EngineComponentRegistration.h"
#include "components/ParticleEmitterComponent.h"
#include "components/CinematicBarsComponent.h"
#include "components/MovieComponent.h"
#include "components/SceneChangeComponent.h"
#include "ecs/component/StaticComponentRegistry.h"
#include "components/TransformHierarchy.h"
#include "assetfactory/model/PrimitiveFactoryFuncs.h"
#include "graphics/dx12/TextureLoader.h"
#include "framework/scene/SplineMovementSystem.h"
#include "framework/scene/SceneCoreFramework.h"
#include "framework/scene/CollisionGroupConfig.h"
#include "framework/scene/DeathScreenTransition.h"
#include "framework/scene/EventSystem.h"
#include "framework/animation/AnimationSystem.h"
#include "audio/AudioEngine.h"
#include "string/MyString.h"
#include "resources/shaders/shaderStructs/hlslTypeToCpp.h"
#if defined(QFE_MODE_DEBUG) || defined(QFE_MODE_DEVELOPMENT)
#include "framework/application/ColliderDebugDraw.h"
#endif
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <cmath>
#include <cstring>
#include <cwchar>
#include <unordered_set>
#include <imgui.h>
#include <shellapi.h>
#include <array>

std::filesystem::path QFE::FRAMEWORK::GetApplicationExecutablePath() {
	// 長いパスにも対応する既存のバッファサイズと、切り詰め時の失敗扱いを維持する。
	std::array<wchar_t, 32768> executable{};
	const DWORD length = GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
	if (!length || length >= executable.size()) return {};
	return std::filesystem::path(executable.data());
}

std::vector<std::wstring> QFE::FRAMEWORK::GetApplicationArguments() {
	int count = 0;
	LPWSTR* arguments = CommandLineToArgvW(GetCommandLineW(), &count);
	if (!arguments) return {};
	std::vector<std::wstring> result;
	// Windows が確保した領域から文字列をコピーしてから解放する。
	try {
		for (int i = 0; i < count; ++i) result.emplace_back(arguments[i]);
	} catch (...) {
		LocalFree(arguments);
		throw;
	}
	LocalFree(arguments);
	return result;
}

namespace {
	std::filesystem::path PathFromUtf8(const std::string& value) {
		return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(value.data()), value.size()));
	}

	bool IsDdsTexture(const std::string& textureName) {
		// テクスチャローダーと同じく、大文字の拡張子もキューブマップとして扱う。
		return _wcsicmp(PathFromUtf8(textureName).extension().c_str(), L".dds") == 0;
	}

	// ECS モデルと DrawModel が同じ登録済みメッシュを使い、再読み込み時も一緒に更新される。
	QFE::GRAPHIC::MeshHandle PrepareModelMesh(QFE::GRAPHIC::MeshManager& meshes,
		QFE::FRAMEWORK::WindowsEngineResources& resources, const std::string& modelName,
		const std::shared_ptr<const QFE::ASSET::ModelAsset>& modelAsset, std::string& error) {
		if (modelAsset->data->meshes.empty()) {
			error = "Model has no meshes: " + modelName;
			return QFE::GRAPHIC::MeshHandle::Invalid;
		}
		auto mesh = meshes.Find(modelName);
		auto& source = resources.meshSources[modelName];
		if (mesh == QFE::GRAPHIC::MeshHandle::Invalid || source.lock() != modelAsset) {
			const auto& cpuMesh = modelAsset->data->meshes[0];
			mesh = meshes.Register(modelName, cpuMesh.vertices.GetInternalVector(), cpuMesh.indices.GetInternalVector());
			if (mesh == QFE::GRAPHIC::MeshHandle::Invalid) {
				error = "Failed to register mesh (check Mesh Max Num and mesh data): " + modelName;
				return mesh;
			}
			source = modelAsset;
		}
		return mesh;
	}

	// 明示指定を優先し、指定がなければモデルのテクスチャか白テクスチャを使う。
	bool PrepareModelTexture(QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, QFE::GRAPHIC::D3D12GraphicEngine& graphics,
		const QFE::ASSET::ModelMaterialData& material, const std::string& textureOverride,
		QFE::GRAPHIC::DirectXResourceHandle& texture, std::string& error) {
		const auto& name = textureOverride.empty() ? material.textureName : textureOverride;
		if (name.empty()) {
			QFE::GRAPHIC::GetWhite1x1TextureHandle(&graphics, texture);
			return true;
		}
		if (IsDdsTexture(name)) {
			error = "Model textures require a 2D image, not a DDS cubemap.";
			return false;
		}
		if (textureOverride.empty() && !material.embeddedTextureData.empty()) {
			if (!resources.textureHandleMap.contains(name)) {
				const auto& bytes = material.embeddedTextureData;
				const auto loaded = graphics.GetTextureLoader()->LoadTextureFromMemory(name, bytes.data(), bytes.size());
				if (loaded == QFE::GRAPHIC::DirectXResourceHandle::Invalid) {
					error = "Failed to load embedded texture: " + name;
					return false;
				}
				resources.textureHandleMap[name] = static_cast<QFE::FRAMEWORK::TextureHandle>(loaded);
			}
		} else if (!QFE::FRAMEWORK::LoadTexture(systems, resources.assetDir, name, resources.textureHandleMap)) {
			error = "Failed to load texture: " + name;
			return false;
		}
		texture = static_cast<QFE::GRAPHIC::DirectXResourceHandle>(resources.textureHandleMap.at(name));
		return true;
	}

	struct DeathScreenView {
		bool active = false;
		QFE::SCENE::SceneId sceneId = QFE::SCENE::MainSceneId;
		uint32_t playerId = UINT32_MAX;
		uint32_t causeId = UINT32_MAX;
		uint32_t attackerId = UINT32_MAX;
		float fade = 0.0f;
		float timeScale = 1.0f;
	};

	// シーンごとの ID を区別し、死亡演出の対象を描画側で参照する。
	DeathScreenView FindDeathScreen(QFE::SCENE::SceneManager& sceneManager) {
		DeathScreenView result;
		for (const auto sceneId : sceneManager.GetSceneIds()) {
			if (!sceneManager.IsSceneVisible(sceneId)) continue;
			auto* entities = sceneManager.GetSceneEntityManager(sceneId);
			if (!entities) continue;
			entities->Each<QFE::SCENE::DeathScreenComponent>([&](uint32_t, QFE::SCENE::DeathScreenComponent& death) {
				if (!result.active && death.enabled && death.active)
					result = { true, sceneId, death.playerId, death.causeId, death.attackerId,
						QFE::FRAMEWORK::DeathScreenFade(death), QFE::FRAMEWORK::DeathScreenTimeScale(death) };
			});
		}
		return result;
	}

	// 画像と黒帯・フェードで同じスプライトの頂点と描画設定を使う。
	void DrawScreenQuad(QFE::GRAPHIC::D3D12GraphicEngine& graphics,
		const QFE::FRAMEWORK::WindowsEngineResources& resources, QFE::GRAPHIC::PSOHandle pso,
		const QFE::MATH::Matrix4x4& projection, const QFE::MATH::Vector2& position,
		const QFE::MATH::Vector2& size, const QFE::MATH::Vector4& color, QFE::GRAPHIC::DirectXResourceHandle texture) {
		if (size.x <= 0.0f || size.y <= 0.0f ||
			resources.windowWidth == 0 || resources.windowHeight == 0 ||
			pso == QFE::GRAPHIC::PSOHandle::Invalid ||
			texture == QFE::GRAPHIC::DirectXResourceHandle::Invalid ||
			resources.spriteVertexBufferHandle == QFE::GRAPHIC::DirectXResourceHandle::Invalid) return;
		auto* allocator = graphics.GetDirectXResourceAllocator();
		const auto transformHandle = allocator->AllocateConstantBuffer<ObjectTransformGpuData>("ScreenOverlayTransform");
		const auto materialHandle = allocator->AllocateConstantBuffer<MaterialGpuData>("ScreenOverlayMaterial");
		auto* material = graphics.GetConstantBufferData<MaterialGpuData>(materialHandle);
		if (!material) return;
		*material = MaterialGpuData{};
		material->color = color;
		QFE::MATH::EulerTransform transform{};
		// Quad の画像上端（V=0）は +Y 側。下向きが +Y の画面では中心を保って上下を反転する。
		transform.scale = { size.x, -size.y, 1.0f };
		// 頂点は中心原点なので、アプリが指定する左上座標を中心に変換する。
		transform.translate = { position.x + size.x * 0.5f, position.y + size.y * 0.5f, 0.0f };
		QFE::GRAPHIC::UpdateObject3dWVPMatrix(&graphics, transformHandle,
			QFE::MATH::Matrix4x4::MakeAffineMatrix(transform), projection);
		QFE::GRAPHIC::DrawGraphicPSO(&graphics, pso, resources.viewportHandle,
			resources.scissorRectHandle, resources.spriteVertexBufferHandle,
			{ transformHandle, materialHandle, texture },
			{ static_cast<QFE::GRAPHIC::RenderTargetHandle>(resources.finalRenderTargetHandle) });
	}

	void DrawScreenRectangle(QFE::GRAPHIC::D3D12GraphicEngine& graphics,
		const QFE::FRAMEWORK::WindowsEngineResources& resources, QFE::GRAPHIC::PSOHandle pso,
		const QFE::MATH::Matrix4x4& projection, float x, float y, float width, float height,
		const QFE::MATH::Vector4& color) {
		// 白いテクスチャに指定色を掛け、画像と同じ方法で単色の矩形を描く。
		QFE::GRAPHIC::DirectXResourceHandle texture;
		if (QFE::GRAPHIC::GetWhite1x1TextureHandle(&graphics, texture))
			DrawScreenQuad(graphics, resources, pso, projection, { x, y }, { width, height }, color, texture);
	}

	// スプライトは各シーンの ECS から準備し、メニュー等を順番に重ねる。
	void PrepareSceneSprites(
		QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources,
		QFE::EntityManager& entityManager,
		QFE::GRAPHIC::D3D12GraphicEngine* d3d12GraphicEngine) {
		auto& graphicEngine = systems.graphicEngine;
	// スプライトは3Dモデルと異なり、G-bufferやBLASへ登録せず最終映像へ直接重ねる。
	const QFE::MATH::Matrix4x4 spriteProjection = QFE::MATH::Matrix4x4::MakeOrthographicMatrix(
		0.0f, 0.0f,
		static_cast<float>(resources.windowWidth), static_cast<float>(resources.windowHeight),
		0.0f, 1.0f);
	entityManager.Each<QFE::SCENE::SpriteRenderComponent>(
		[&](uint32_t entityId, QFE::SCENE::SpriteRenderComponent& sprite) {
			sprite.canRender = false;
			if (!sprite.visible) {
				sprite.renderErrorMessage.clear();
				return;
			}
			if (!entityManager.HasComponent<QFE::SCENE::TransformComponent>(entityId)) {
				sprite.renderErrorMessage = "Missing TransformComponent for entity: " + std::to_string(entityId);
				return;
			}
			if (!entityManager.HasComponent<QFE::SCENE::MaterialComponent>(entityId)) {
				sprite.renderErrorMessage = "Missing MaterialComponent for entity: " + std::to_string(entityId);
				return;
			}

			QFE::MATH::EulerTransform spriteTransform =
				entityManager.GetComponent<QFE::SCENE::TransformComponent>(entityId).transform;
			if (entityManager.HasComponent<QFE::SCENE::AnimationComponent>(entityId)) {
				const QFE::SCENE::AnimationComponent& animation =
					entityManager.GetComponent<QFE::SCENE::AnimationComponent>(entityId);
				spriteTransform.translate += animation.transform.translate;
				spriteTransform.rotate += animation.transform.rotate;
				spriteTransform.scale *= animation.transform.scale;
			}
			const QFE::MATH::Matrix4x4 worldMatrix =
				QFE::SCENE::GetWorldMatrix(entityManager, entityId, &spriteTransform);

			QFE::GRAPHIC::DirectXResourceAllocator* resourceAllocator =
				d3d12GraphicEngine->GetDirectXResourceAllocator();
			const QFE::GRAPHIC::DirectXResourceHandle transformHandle =
				resourceAllocator->AllocateConstantBuffer<ObjectTransformGpuData>("SpriteTransform");
			QFE::GRAPHIC::UpdateObject3dWVPMatrix(
				graphicEngine.get(), transformHandle, worldMatrix, spriteProjection);
			sprite.transformMatrixBufferHandle = static_cast<uint32_t>(transformHandle);

			const QFE::GRAPHIC::DirectXResourceHandle materialHandle =
				resourceAllocator->AllocateConstantBuffer<MaterialGpuData>("SpriteMaterial");
			MaterialGpuData* materialData =
				d3d12GraphicEngine->GetConstantBufferData<MaterialGpuData>(materialHandle);
			if (!materialData) {
				sprite.renderErrorMessage = "Failed to allocate sprite material for entity: " + std::to_string(entityId);
				return;
			}
			const QFE::SCENE::MaterialComponent& material =
				entityManager.GetComponent<QFE::SCENE::MaterialComponent>(entityId);
			materialData->color = material.albedoColor;
			materialData->metallic = material.metallic;
			materialData->smoothness = material.smoothness;
			materialData->uvTransform = QFE::MATH::Matrix4x4::MakeAffineMatrix(material.uvTransform);
			sprite.materialResourceHandle = static_cast<uint32_t>(materialHandle);

			QFE::GRAPHIC::DirectXResourceHandle textureHandle;
			QFE::GRAPHIC::GetWhite1x1TextureHandle(graphicEngine.get(), textureHandle);
			std::string textureName = sprite.textureName;
			if (IsDdsTexture(textureName)) { sprite.renderErrorMessage = "Sprite textures require a 2D image, not a DDS cubemap."; return; }
			if (!textureName.empty()) {
				if (!QFE::FRAMEWORK::LoadTexture(
					systems, resources.assetDir, textureName,
						resources.textureHandleMap)) {
					sprite.renderErrorMessage = "Failed to load texture: " + textureName;
					return;
				}
				textureHandle = static_cast<QFE::GRAPHIC::DirectXResourceHandle>(resources.textureHandleMap.at(textureName));
			}
			sprite.textureResourceHandle = static_cast<uint32_t>(textureHandle);
			sprite.canRender = true;
			sprite.renderErrorMessage.clear();
		});

	}

	void DrawTextWithFont(QFE::GRAPHIC::IGraphicEngine& graphics, QFE::FRAMEWORK::WindowsEngineResources& resources,
		const std::filesystem::path& fontRoot, const std::string& fontName, const std::string& text,
		float fontSize, const QFE::MATH::Vector4& color, const QFE::MATH::Matrix4x4& worldViewProjection, bool screenSpace) {
		const auto name = PathFromUtf8(fontName);
		// シーンとアプリのどちらも、同じプロジェクトのフォントフォルダーから名前で参照する。
		if (name.empty() || name.has_root_path() || name != name.filename() || name == L"." || name == L"..") return;
		resources.textRenderer.Draw(graphics, fontRoot / name, text, fontSize, color, worldViewProjection, screenSpace,
			resources.viewportHandle, resources.scissorRectHandle, resources.spriteVertexBufferHandle,
			static_cast<QFE::GRAPHIC::RenderTargetHandle>(resources.finalRenderTargetHandle));
	}

	template<typename TextComponent>
	void DrawSceneText(QFE::GRAPHIC::IGraphicEngine& graphics, QFE::FRAMEWORK::WindowsEngineResources& resources,
		QFE::EntityManager& entities, const std::filesystem::path& fontRoot,
		bool screenSpace, const QFE::MATH::Matrix4x4& projection) {
		entities.Each<TextComponent, QFE::SCENE::TransformComponent>(
			[&](uint32_t id, const TextComponent& text, const QFE::SCENE::TransformComponent&) {
				if (!text.visible || text.text.empty() || text.fontName.empty()) return;
				const auto world = QFE::SCENE::GetWorldMatrix(entities, id);
				DrawTextWithFont(graphics, resources, fontRoot, text.fontName, text.text, text.fontSize, text.color,
					QFE::MATH::Matrix4x4::Multiply(world, projection), screenSpace);
			});
	}

	void UpdateParticleEmitters(
		QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources) {
		if (!systems.sceneManager || !systems.graphicEngine || !systems.fpsCounter ||
			resources.particleComputePsoHandle == QFE::GRAPHIC::ComputePSOHandle::Invalid) {
			return;
		}

		auto* d3d12GraphicEngine =
			dynamic_cast<QFE::GRAPHIC::D3D12GraphicEngine*>(systems.graphicEngine.get());
		if (d3d12GraphicEngine == nullptr) {
			return;
		}

		QFE::SCENE::SceneManager& sceneManager = *systems.sceneManager;
		// Entity ID と GPU バッファはシーンごとに独立させる。
		auto& particles = resources.particleScenes[sceneManager.GetCurrentSceneId()];
		QFE::EntityManager& entityManager = sceneManager.GetCurrentSceneEntityManager();
		if (particles.particleEmitterSceneRevision != sceneManager.GetSceneRevision()) {
			for (auto& [entityId, runtime] : particles.particleEmitters) {
				(void)entityId;
				runtime.nextSpawnIndex = 0;
				runtime.emissionRemainder = 0.0f;
				runtime.elapsedTime = 0.0f;
				runtime.needsReset = true;
			}
			particles.particleEmitterSceneRevision = sceneManager.GetSceneRevision();
		}
		const float deltaTime = std::clamp(systems.fpsCounter->GetDeltaTime(), 0.0f, 0.1f);
		entityManager.Each<QFE::SCENE::ParticleEmitterComponent>(
			[](uint32_t, QFE::SCENE::ParticleEmitterComponent& emitter) {
				emitter.canRender = false;
			});

		struct ParticleLayoutRequest {
			uint32_t entityId;
			uint32_t capacity;
		};
		std::vector<ParticleLayoutRequest> layoutRequests;
		entityManager.Each<QFE::SCENE::ParticleEmitterComponent, QFE::SCENE::TransformComponent>(
			[&](uint32_t entityId,
				QFE::SCENE::ParticleEmitterComponent& emitter,
				QFE::SCENE::TransformComponent&) {
				const uint32_t particleCount = (std::max)(emitter.maxParticles, 1u);
				layoutRequests.push_back({ entityId, particleCount });
			});
		std::sort(layoutRequests.begin(), layoutRequests.end(),
			[](const ParticleLayoutRequest& lhs, const ParticleLayoutRequest& rhs) {
				return lhs.entityId < rhs.entityId;
			});

		std::unordered_set<uint32_t> activeEmitterIds;
		uint64_t requiredCapacity = 0;
		bool capacityExceeded = false;
		for (const ParticleLayoutRequest& request : layoutRequests) {
			activeEmitterIds.insert(request.entityId);
			auto& runtime = particles.particleEmitters[request.entityId];
			const uint32_t particleOffset = static_cast<uint32_t>(requiredCapacity);
			const uint32_t capacity = (std::min)(request.capacity,
				resources.config.particleMaxNum - particleOffset);
			capacityExceeded |= capacity < request.capacity;
			if (runtime.particleOffset != particleOffset ||
				runtime.allocatedCapacity != capacity ||
				runtime.particleCount != capacity) {
				runtime.particleOffset = particleOffset;
				runtime.allocatedCapacity = capacity;
				runtime.particleCount = capacity;
				runtime.nextSpawnIndex = 0;
				runtime.emissionRemainder = 0.0f;
				runtime.elapsedTime = 0.0f;
				runtime.needsReset = true;
			}
			requiredCapacity += capacity;
		}
		if (capacityExceeded && !particles.particleCapacityWarning) {
			QFE::DebugLog("Particle buffer capacity exceeded; additional particles will not be emitted.", QFE::LogLevel::Warning);
		}
		particles.particleCapacityWarning = capacityExceeded;
		for (auto runtimeIt = particles.particleEmitters.begin();
			runtimeIt != particles.particleEmitters.end();) {
			if (!activeEmitterIds.contains(runtimeIt->first)) {
				runtimeIt = particles.particleEmitters.erase(runtimeIt);
			} else {
				++runtimeIt;
			}
		}

		if (requiredCapacity == 0) {
			return;
		}
		if (particles.particleBufferHandle == QFE::GRAPHIC::DirectXResourceHandle::Invalid) {
			const uint32_t newCapacity = resources.config.particleMaxNum;

			QFE::GRAPHIC::DirectXResourceHandle newBufferHandle =
				QFE::GRAPHIC::DirectXResourceHandle::Invalid;
			if (!QFE::GRAPHIC::CreateReadWriteStructuredBuffer(
				systems.graphicEngine.get(), L"SharedParticleBuffer",
				newCapacity, sizeof(ParticleSimulationData), newBufferHandle)) {
				for (const ParticleLayoutRequest& request : layoutRequests) {
					entityManager.GetComponent<QFE::SCENE::ParticleEmitterComponent>(
						request.entityId).renderErrorMessage =
						"Failed to create the shared GPU particle buffer.";
				}
				return;
			}
			particles.particleBufferHandle = newBufferHandle;
			particles.particleBufferCapacity = newCapacity;
			for (auto& [entityId, runtime] : particles.particleEmitters) {
				(void)entityId;
				runtime.nextSpawnIndex = 0;
				runtime.emissionRemainder = 0.0f;
				runtime.elapsedTime = 0.0f;
				runtime.needsReset = true;
			}
		}

		entityManager.Each<QFE::SCENE::ParticleEmitterComponent, QFE::SCENE::TransformComponent>(
			[&](uint32_t entityId,
				QFE::SCENE::ParticleEmitterComponent& emitter,
				QFE::SCENE::TransformComponent&) {
				auto& runtime = particles.particleEmitters[entityId];
				if (runtime.particleCount == 0) {
					emitter.renderErrorMessage = "The shared GPU particle buffer is full.";
					return;
				}
				if (runtime.lastRandomSeed != emitter.randomSeed) {
					runtime.lastRandomSeed = emitter.randomSeed;
					runtime.nextSpawnIndex = 0;
					runtime.emissionRemainder = 0.0f;
					runtime.needsReset = true;
				}

				uint32_t spawnCount = 0;
				if (emitter.oneShot) {
					spawnCount = runtime.particleCount;
				} else if (emitter.emitting && emitter.emissionRate > 0.0f) {
					runtime.emissionRemainder += emitter.emissionRate * deltaTime;
					const float integralSpawnCount = std::floor(runtime.emissionRemainder);
					runtime.emissionRemainder -= integralSpawnCount;
					spawnCount = static_cast<uint32_t>((std::min)(
						integralSpawnCount, static_cast<float>(runtime.particleCount)));
				}

				const uint32_t spawnStart = runtime.nextSpawnIndex;
				if (spawnCount > 0) {
					runtime.nextSpawnIndex =
						(runtime.nextSpawnIndex + spawnCount) % runtime.particleCount;
				}

				const auto constantBufferHandle = d3d12GraphicEngine->GetDirectXResourceAllocator()
					->AllocateConstantBuffer<ParticleEmitterForGPU>("ParticleEmitterConstants");
				ParticleEmitterForGPU* gpuEmitter =
					d3d12GraphicEngine->GetConstantBufferData<ParticleEmitterForGPU>(constantBufferHandle);
				if (gpuEmitter == nullptr) {
					emitter.renderErrorMessage = "Failed to allocate particle emitter constants.";
					return;
				}

				const QFE::MATH::Matrix4x4 worldMatrix =
					QFE::SCENE::GetWorldMatrix(entityManager, entityId);
				gpuEmitter->emitterPosition = {
					worldMatrix.m[3][0], worldMatrix.m[3][1], worldMatrix.m[3][2] };
				gpuEmitter->deltaTime = deltaTime;
				gpuEmitter->acceleration = emitter.acceleration;
				gpuEmitter->maxParticles = runtime.particleCount;
				gpuEmitter->velocityMin = {
					(std::min)(emitter.velocityMin.x, emitter.velocityMax.x),
					(std::min)(emitter.velocityMin.y, emitter.velocityMax.y),
					(std::min)(emitter.velocityMin.z, emitter.velocityMax.z) };
				gpuEmitter->spawnStart = spawnStart;
				gpuEmitter->velocityMax = {
					(std::max)(emitter.velocityMin.x, emitter.velocityMax.x),
					(std::max)(emitter.velocityMin.y, emitter.velocityMax.y),
					(std::max)(emitter.velocityMin.z, emitter.velocityMax.z) };
				gpuEmitter->spawnCount = spawnCount;
				gpuEmitter->startColor = emitter.startColor;
				gpuEmitter->endColor = emitter.endColor;
				gpuEmitter->lifetimeMin = (std::max)(0.01f,
					(std::min)(emitter.lifetimeMin, emitter.lifetimeMax));
				gpuEmitter->lifetimeMax = (std::max)(gpuEmitter->lifetimeMin,
					(std::max)(emitter.lifetimeMin, emitter.lifetimeMax));
				gpuEmitter->startSize = (std::max)(0.0f, emitter.startSize);
				gpuEmitter->endSize = (std::max)(0.0f, emitter.endSize);
				gpuEmitter->emitterRadius = (std::max)(0.0f, emitter.emitterRadius);
				gpuEmitter->time = runtime.elapsedTime;
				gpuEmitter->angularVelocityMin = (std::min)(
					emitter.angularVelocityMin, emitter.angularVelocityMax);
				gpuEmitter->angularVelocityMax = (std::max)(
					emitter.angularVelocityMin, emitter.angularVelocityMax);
				gpuEmitter->randomSeed = emitter.randomSeed;
				gpuEmitter->reset = runtime.needsReset ? 1u : 0u;
				gpuEmitter->particleOffset = runtime.particleOffset;
				gpuEmitter->padding1 = 0;

				if (!QFE::GRAPHIC::DispatchComputePSO(
					systems.graphicEngine.get(), resources.particleComputePsoHandle,
					{ constantBufferHandle, particles.particleBufferHandle },
					{ QFE::GRAPHIC::ViewTypeFlags::ConstantBufferView,
						QFE::GRAPHIC::ViewTypeFlags::UnorderedAccessView },
					runtime.particleCount)) {
					emitter.renderErrorMessage = "Failed to dispatch the particle compute shader.";
					return;
				}
				emitter.oneShot = false;

				runtime.needsReset = false;
				runtime.elapsedTime += deltaTime;
				QFE::GRAPHIC::DirectXResourceHandle textureHandle;
				QFE::GRAPHIC::GetWhite1x1TextureHandle(systems.graphicEngine.get(), textureHandle);
				std::string textureName = emitter.textureName;
				if (IsDdsTexture(textureName)) { emitter.renderErrorMessage = "Particle textures require a 2D image, not a DDS cubemap."; return; }
				
				if (!textureName.empty()) {
					if (!QFE::FRAMEWORK::LoadTexture(
						systems, resources.assetDir, textureName,
						resources.textureHandleMap)) {
						emitter.renderErrorMessage = "Failed to load particle texture: " + textureName;
						return;
					}
					textureHandle = static_cast<QFE::GRAPHIC::DirectXResourceHandle>(resources.textureHandleMap.at(textureName));
				}
				emitter.textureResourceHandle = static_cast<uint32_t>(textureHandle);
				emitter.canRender = true;
				emitter.renderErrorMessage.clear();
			});
	}

	void DrawParticleEmitters(
		QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources) {
		if (!systems.sceneManager || !systems.graphicEngine ||
			resources.spriteVertexBufferHandle == QFE::GRAPHIC::DirectXResourceHandle::Invalid) return;
		const auto found = resources.particleScenes.find(systems.sceneManager->GetCurrentSceneId());
		if (found == resources.particleScenes.end()) return;
		auto& particles = found->second;
		if (particles.particleBufferHandle == QFE::GRAPHIC::DirectXResourceHandle::Invalid) return;
		const QFE::GRAPHIC::PSOHandle particlePso =
			resources.finalRenderTargetHandle == QFE::FRAMEWORK::RenderTargetHandle::SwapChain
			? resources.particleSrgbPsoHandle
			: resources.particleUnormPsoHandle;
		if (particlePso == QFE::GRAPHIC::PSOHandle::Invalid) {
			return;
		}

		auto* d3d12GraphicEngine =
			dynamic_cast<QFE::GRAPHIC::D3D12GraphicEngine*>(systems.graphicEngine.get());
		if (d3d12GraphicEngine == nullptr) {
			return;
		}
		const auto viewBufferHandle = d3d12GraphicEngine->GetDirectXResourceAllocator()
			->AllocateConstantBuffer<ParticleViewForGPU>("ParticleViewConstants");
		ParticleViewForGPU* particleView =
			d3d12GraphicEngine->GetConstantBufferData<ParticleViewForGPU>(viewBufferHandle);
		if (particleView == nullptr) {
			return;
		}
		particleView->viewProjection = resources.viewProj;
		particleView->cameraPosition = resources.cameraPosition;
		particleView->padding = 0.0f;

		QFE::EntityManager& entityManager =
			systems.sceneManager->GetCurrentSceneEntityManager();
		QFE::GRAPHIC::TransitionResourceToState(
			systems.graphicEngine.get(), particles.particleBufferHandle,
			D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
		entityManager.Each<QFE::SCENE::ParticleEmitterComponent>(
			[&](uint32_t entityId, QFE::SCENE::ParticleEmitterComponent& emitter) {
				const auto runtimeIt = particles.particleEmitters.find(entityId);
				if (!emitter.visible || !emitter.canRender ||
					runtimeIt == particles.particleEmitters.end()) {
					return;
				}
				const auto& runtime = runtimeIt->second;
				QFE::GRAPHIC::DrawGraphicPSO(
					systems.graphicEngine.get(), particlePso,
					resources.viewportHandle, resources.scissorRectHandle,
					resources.spriteVertexBufferHandle,
					{ particles.particleBufferHandle, viewBufferHandle,
						static_cast<QFE::GRAPHIC::DirectXResourceHandle>(emitter.textureResourceHandle) },
					{ static_cast<QFE::GRAPHIC::RenderTargetHandle>(resources.finalRenderTargetHandle) },
					runtime.particleCount, runtime.particleOffset);
			});
	}
}

bool QFE::FRAMEWORK::CreateWindowsQuickForgeEngineSystems(
	HINSTANCE hInstance, 
	const std::string& mainWindowName, uint32_t mainWindowWidth, uint32_t mainWindowHeight,
	WindowsQuickForgeEngineSystems& outSystems,
	IGameSystem* gameSystem, uint32_t meshCapacity) {

	// デバッグログの初期化
	QFE::MyDebugLog::GetInstance()->Initialize();

	// ゲームウィンドウマネージャの初期化とウィンドウの追加
	outSystems.windowManager = 
		QFE::FRAMEWORK::CreateWindowManager(mainWindowName, mainWindowWidth, mainWindowHeight);
	// ウィンドウマネージャの初期化に失敗した場合はエラーを報告して終了
	if(outSystems.windowManager == nullptr) {
		QFE_REPORT_SYSTEM_ERROR("Failed to create GameWindowManager.",QFE::SystemError::Abort);
		return false;
	}
	// ウィンドウのハンドルを取得してグラフィックエンジンを初期化
	QFE::FRAMEWORK::GraphicEngineFeatureState graphicFeatures;
	graphicFeatures.isTextureLoaderEnabled = true;
	graphicFeatures.isComputeEnabled = true;
	// 通常描画はG-bufferとCSで完結するため、DXRの初期化は要求しない。
	// アプリ共通の描画とコンピュート処理で使う組み込みパイプラインを準備する。
	graphicFeatures.isBuiltInPipelineStateObjectsEnabled = true;
	graphicFeatures.isBuiltInComputePipelineStateObjectsEnabled = true;
	graphicFeatures.isLineRenderingEnabled = true;
	outSystems.graphicEngine =
		QFE::FRAMEWORK::CreateGraphicEngine(*outSystems.windowManager, graphicFeatures, meshCapacity);
	// グラフィックエンジンの初期化に失敗した場合はエラーを報告して終了
	if(outSystems.graphicEngine == nullptr) {
		QFE_REPORT_SYSTEM_ERROR("Failed to create D3D12GraphicEngine.",QFE::SystemError::Abort);
		return false;
	}

	outSystems.guiManager = QFE::FRAMEWORK::CreateGuiManager(
		*outSystems.graphicEngine, *outSystems.windowManager);
	if (outSystems.guiManager == nullptr) {
		QFE_REPORT_SYSTEM_ERROR("Failed to create D3D12GuiManager.", QFE::SystemError::Abort);
		return false;
	}

	// InputInterfaceの初期化
	// 入力の初期化に必要な Windows ハンドルは入力フレームワーク側で取得する。
	(void)hInstance; // 既存の呼び出し元との互換性のため引数は維持する。
	outSystems.inputInterface = QFE::FRAMEWORK::CreateInputInterface(*outSystems.windowManager);
	// InputInterfaceの初期化に失敗した場合はエラーを報告して終了
	if (outSystems.inputInterface == nullptr) {
		QFE_REPORT_SYSTEM_ERROR("Failed to create InputInterface.", QFE::SystemError::Abort);
		return false;
	}

	// FPSカウンターの初期化
	outSystems.fpsCounter = std::make_unique<QFE::FPSCounter>();
	outSystems.fpsCounter->Reset();

	// エンジン標準とアプリケーション固有のコンポーネントを明示登録してから固定する。
	outSystems.componentRegistry = std::make_shared<QFE::StaticComponentRegistry>();
	if (!QFE::RegisterEngineComponents(*outSystems.componentRegistry)) {
		return false;
	}
	if (gameSystem && !gameSystem->RegisterGameComponents(*outSystems.componentRegistry)) {
		return false;
	}
	outSystems.componentRegistry->Freeze();

	// シーンマネージャの初期化。Registryの所有権はSystemsに残す。
	outSystems.sceneManager = std::make_unique<QFE::SCENE::SceneManager>(outSystems.componentRegistry);
	outSystems.sceneManager->Initialize();
	outSystems.audioEngine = std::make_unique<QFE::AUDIO::AudioEngine>();
	if (!outSystems.audioEngine->Initialize()) {
		QFE_LOG("Audio initialization failed; sound playback is unavailable.");
	}

	// モデルローダーの初期化
	outSystems.assetManager = std::make_unique<QFE::ASSET::AssetManager>();
	outSystems.modelLoader = std::make_unique<QFE::ASSET::ModelLoader>();

	return true;
}

bool QFE::FRAMEWORK::BeginWindowsEngineFrame(WindowsQuickForgeEngineSystems& systems) {
	if (!systems.fpsCounter || !systems.inputInterface || !systems.guiManager) {
		return false;
	}
	systems.fpsCounter->FrameStart();
	systems.inputInterface->Update();
	// エディター更新でも同じフレームの ImGui 入力を参照できるようにする。
	QFE::FRAMEWORK::PreDrawGui(*systems.guiManager);
	return true;
}

void QFE::FRAMEWORK::UpdateMovieComponents(WindowsQuickForgeEngineSystems& systems, WindowsEngineResources& resources, float deltaTime) {
	if (!systems.sceneManager) return;
	auto& scene = *systems.sceneManager;
	auto& entities = scene.GetCurrentSceneEntityManager();
	std::vector<uint32_t> ids;
	entities.Each<SCENE::MovieComponent>([&](uint32_t id, SCENE::MovieComponent&) { ids.push_back(id); });
	for (const auto id : ids) {
		auto* movie = entities.GetComponentPtr<SCENE::MovieComponent>(id);
		if (!movie || !movie->enabled) continue;
		if (!movie->initialized || movie->request) {
			const bool start = movie->request || (!movie->initialized && movie->playOnStart);
			movie->initialized = true;
			movie->request = false;
			movie->playing = start;
			movie->completed = false;
			movie->elapsed = 0.0f;
			movie->spawnedUuids.clear();
			movie->executed.assign(movie->movieCommands.is_array() ? movie->movieCommands.size() : 0, false);
			if (movie->playing) SeekEvent(entities, id, 0.0f);
		}
		if (!movie->playing) continue;
		const float duration = std::isfinite(movie->duration) ? (std::max)(0.0f, movie->duration) : 0.0f;
		const bool skip = GetActionTrigger(systems.inputInterface.get(), resources.inputActions, movie->skipActionName);
		const float endTime = skip ? duration : (std::min)(duration, movie->elapsed + (std::max)(0.0f, deltaTime));
		// 一度の更新で複数の時刻を越えても順番を保ち、スキップ時も同じ処理を通す。
		std::vector<std::pair<float, size_t>> due;
		for (size_t i = 0; i < movie->executed.size(); ++i) {
			const auto& command = movie->movieCommands[i];
			if (!command.is_object() || !command.contains("time") || !command["time"].is_number()) continue;
			const float time = command["time"].get<float>();
			if (!movie->executed[i] && std::isfinite(time) && time >= 0.0f && time <= endTime) due.emplace_back(time, i);
		}
		std::stable_sort(due.begin(), due.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
		for (const auto& [time, index] : due) {
			movie = entities.GetComponentPtr<SCENE::MovieComponent>(id);
			if (!movie || index >= movie->executed.size()) break;
			const auto command = movie->movieCommands[index];
			movie->executed[index] = true;
			SeekEvent(entities, id, time, &movie->spawnedUuids);
			const std::string type = command.value("type", std::string{});
			if (type == "Destroy") {
				uint32_t target = UINT32_MAX;
				std::string uuid = command.value("targetUuid", std::string{});
				if (const auto found = movie->spawnedUuids.find(uuid); found != movie->spawnedUuids.end()) uuid = found->second;
				if (SCENE::TryGetEntityIdByUuid(entities, uuid, target) && target != id)
					entities.RemoveEntity(target);
			} else if (type == "Spawn") {
				const std::string name = command.value("entityPath", std::string{});
				const std::filesystem::path relative(std::u8string(reinterpret_cast<const char8_t*>(name.data()), name.size()));
				const auto base = ASSETS::GetProjectAssets();
				const auto path = base / relative;
				if (relative.empty() || relative.is_absolute() || relative.extension() != ".entity" || !ASSETS::IsPathWithin(path, base)) {
					QFE_LOG("Invalid movie entity asset: " + name, QFE::LogLevel::Error);
					continue;
				}
				const auto utf8 = path.u8string();
				const uint32_t spawned = LoadSceneEntity(scene, std::string(reinterpret_cast<const char*>(utf8.data()), utf8.size()));
				movie = entities.GetComponentPtr<SCENE::MovieComponent>(id);
				const std::string alias = command.value("spawnUuid", std::string{});
				// 情報コンポーネントのないアセットにも、後続トラック用の識別子を付ける。
				if (!alias.empty() && entities.IsActiveEntity(spawned) && !entities.HasComponent<SCENE::ObjectInfoComponent>(spawned) &&
					entities.HasComponentStorage<SCENE::ObjectInfoComponent>()) entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(spawned);
				const auto* info = entities.GetComponentPtr<SCENE::ObjectInfoComponent>(spawned);
				if (movie && info && !alias.empty()) movie->spawnedUuids[alias] = info->uuid;
				if (auto* transform = entities.GetComponentPtr<SCENE::TransformComponent>(spawned)) {
					const auto position = command.value("position", nlohmann::json::object());
					if (position.is_object()) transform->transform.translate = { position.value("x", 0.0f), position.value("y", 0.0f), position.value("z", 0.0f) };
				}
			}
		}
		movie = entities.GetComponentPtr<SCENE::MovieComponent>(id);
		if (!movie) continue;
		SeekEvent(entities, id, endTime, &movie->spawnedUuids);
		movie->elapsed = endTime;
		if (endTime >= duration) {
			movie->playing = false;
			movie->completed = true;
			const std::string next = movie->nextScene;
			if (!next.empty() && entities.HasComponentStorage<SCENE::SceneChangeComponent>()) {
				auto* change = entities.GetComponentPtr<SCENE::SceneChangeComponent>(id);
				if (!change) change = &entities.AddDefaultComponent<SCENE::SceneChangeComponent>(id);
				change->sceneNames = { next }; change->nextSceneNumber = 0; change->request = true;
			}
		}
	}
}

void QFE::FRAMEWORK::UpdateWindowsSceneSystems(WindowsQuickForgeEngineSystems& systems, WindowsEngineResources& resources, float deltaTime,
	RoomRegionProvider collectRoomRegions) {
	if (!systems.sceneManager) return;
	auto& scene = *systems.sceneManager;
	auto& entities = scene.GetCurrentSceneEntityManager();
	if (resources.gamePaused) {
		// タイトルへのフェードだけは実時間で進め、置き換え後は古いサブシーンを破棄する。
		const auto id = scene.GetCurrentSceneId();
		const auto revision = scene.GetSceneRevision(id);
		systems.sceneChangeTransition.Update(scene, deltaTime, id);
		if (resources.pauseReturningTitle && id == SCENE::MainSceneId && scene.GetSceneRevision(id) != revision) {
			// 削除したサブシーンに紐づく音声も残さない。
			if (systems.audioEngine) for (auto& [sceneId, audio] : systems.subSceneAudio) {
				(void)sceneId;
				if (audio) audio->Reset(*systems.audioEngine);
			}
			systems.subSceneAudio.clear();
			scene.ClearSubScenes();
			resources.gamePaused = false;
			resources.pauseReturningTitle = false;
		}
		return;
	}
	if (HasActiveDeathScreen(scene)) {
		// 演出中は遷移や生成を起こさず、見た目の動きを時間倍率に合わせる。
		UpdateAnimationComponents(entities, deltaTime);
		UpdateSplineMovement(entities, deltaTime);
		if (collectRoomRegions) UpdateRoomCameras(entities, deltaTime, collectRoomRegions(entities));
		return;
	}
	const bool movieWasActive = HasActiveMovie(scene);
	UpdateMovieComponents(systems, resources, deltaTime);
	if (movieWasActive) {
		// ムービーの位置を他のイベントやカメラ追跡で上書きしない。
		UpdateAnimationComponents(entities, deltaTime);
		systems.sceneChangeTransition.Update(scene, deltaTime, scene.GetCurrentSceneId());
		return;
	}
	// ゲーム固有の更新で出たイベント要求を受け、エンジン共通処理を本体側で実行する。
	UpdateEventComponents(entities, deltaTime);
	UpdateSceneControlRequests(scene);
	UpdateSceneSpawnRequests(scene);
	UpdateAnimationComponents(entities, deltaTime);
	UpdateSplineMovement(entities, deltaTime);
	if (collectRoomRegions) UpdateRoomCameras(entities, deltaTime, collectRoomRegions(entities));
	// 置き換えによって EntityManager が無効になり得るため、遷移は最後に行う。
	systems.sceneChangeTransition.Update(scene, deltaTime, scene.GetCurrentSceneId());
}

void QFE::FRAMEWORK::EndWindowsEngineFrame(WindowsQuickForgeEngineSystems& systems) {
	if (systems.sceneManager && systems.audioEngine) {
		for (const auto id : systems.sceneManager->GetSceneIds()) {
			AudioComponentSystem* audio = &systems.audioComponents;
			if (id != QFE::SCENE::MainSceneId) {
				auto& sub = systems.subSceneAudio[id];
				if (!sub) sub = std::make_unique<AudioComponentSystem>();
				audio = sub.get();
			}
			const bool updating = systems.sceneManager->IsSceneUpdating(id);
			audio->SetPaused(*systems.audioEngine, !updating);
			if (updating) audio->Update(*systems.sceneManager->GetSceneEntityManager(id),
				systems.sceneManager->GetSceneRevision(id), *systems.audioEngine);
		}
		systems.audioEngine->Update();
	}
	if (systems.guiManager) QFE::FRAMEWORK::PostDrawGui(*systems.guiManager);
	if (systems.graphicEngine) QFE::FRAMEWORK::PostDrawGraphicEngine(systems.graphicEngine.get());
	if (systems.sceneManager) systems.sceneManager->EndFrame();
	if (systems.fpsCounter) systems.fpsCounter->FrameEnd();
	if (systems.inputInterface) systems.inputInterface->EndFrame();
}

void QFE::FRAMEWORK::ShutdownWindowsQuickForgeEngineSystems(WindowsQuickForgeEngineSystems& systems) {
	if (systems.audioEngine) {
		systems.audioComponents.Reset(*systems.audioEngine);
		for (auto& [id, audio] : systems.subSceneAudio) { (void)id; audio->Reset(*systems.audioEngine); }
		systems.subSceneAudio.clear();
		systems.audioEngine->Shutdown();
	}
	if (systems.sceneManager) systems.sceneManager->Shutdown();
	if (systems.guiManager) QFE::FRAMEWORK::ShutdownGui(*systems.guiManager);
	if (systems.graphicEngine) QFE::FRAMEWORK::ShutdownGraphicEngine(systems.graphicEngine.get());
	if (systems.windowManager) QFE::FRAMEWORK::ShutdownWindowManager(*systems.windowManager);
}

QFE::FRAMEWORK::PSOHandle QFE::FRAMEWORK::CreateModelPSO(
	WindowsQuickForgeEngineSystems& systems, WindowsEngineResources& resources,
	ShaderPairHandle shaderPair, ModelRasterizer rasterizer) {
	// 現時点では既存の G-buffer 用シェーダーペアだけがモデル描画の入出力と一致する。
	if (!systems.graphicEngine || shaderPair == ShaderPairHandle::Invalid || shaderPair != resources.modelShaderPair)
		return PSOHandle::Invalid;
	const auto index = static_cast<size_t>(rasterizer);
	if (index >= resources.modelPSOs.size()) return PSOHandle::Invalid;

	// 同じ設定の PSO は使い回し、描画時に毎回生成しない。
	auto& cached = resources.modelPSOs[index];
	if (cached != PSOHandle::Invalid) return cached;
	static_assert(static_cast<QFE::GRAPHIC::RasterizerType>(ModelRasterizer::Solid) == QFE::GRAPHIC::RasterizerType::Default);
	static_assert(static_cast<QFE::GRAPHIC::RasterizerType>(ModelRasterizer::Wireframe) == QFE::GRAPHIC::RasterizerType::Wireframe);
	static_assert(static_cast<QFE::GRAPHIC::RasterizerType>(ModelRasterizer::CullNone) == QFE::GRAPHIC::RasterizerType::CullNone);
	QFE::GRAPHIC::PSOHandle pipeline = QFE::GRAPHIC::PSOHandle::Invalid;
	if (QFE::GRAPHIC::CreateGraphicPSO(systems.graphicEngine.get(),
		static_cast<QFE::GRAPHIC::ShaderPairHandle>(shaderPair), static_cast<QFE::GRAPHIC::RasterizerType>(rasterizer),
		QFE::GRAPHIC::BlendMode::kBlendModeGBuffer, QFE::GRAPHIC::DepthStencilDescType::Default, pipeline)) {
		cached = static_cast<PSOHandle>(pipeline);
	}
	return cached;
}

void QFE::FRAMEWORK::EngineInitialize(WindowsQuickForgeEngineSystems& systems, WindowsEngineResources& resources) {
	auto& graphicEngine = systems.graphicEngine;
	// ゲームごとの設定がない旧プロジェクトには従来のキー割り当てを使う。
	const auto projectRoot = QFE::FRAMEWORK::ASSETS::GetProjectRoot();
	if (!projectRoot.empty() && !QFE::FRAMEWORK::LoadGameInputActions(projectRoot / "project.json", resources.inputActions))
		QFE_LOG("Failed to load game input actions; using defaults.", QFE::LogLevel::Warning);
	if (!projectRoot.empty() && !QFE::FRAMEWORK::LoadCollisionGroups(projectRoot / "project.json", resources.collisionGroups))
		QFE_LOG("Failed to load collision groups; using defaults.", QFE::LogLevel::Warning);

	std::string psDirName = resources.psDirName;
	std::string vsDirName = resources.vsDirName;
	std::string csDirName = resources.csDirName;

	//====================
	// ここから描画の準備
	//====================

	// 既存のモデル用シェーダーペアを登録し、アプリからも同じ ID を使えるようにする。
	QFE::GRAPHIC::ShaderPairHandle modelPair = QFE::GRAPHIC::ShaderPairHandle::Invalid;
	resources.modelPSOs.fill(PSOHandle::Invalid);
	resources.modelShaderPair = ShaderPairHandle::Invalid;
	if (QFE::GRAPHIC::CreateShaderPair(graphicEngine.get(), vsDirName, psDirName,
		"Object3d.GBuffer.VS.hlsl", "Object3d.GBuffer.PS.hlsl", modelPair)) {
		resources.modelShaderPair = static_cast<ShaderPairHandle>(modelPair);
	}
	if (CreateModelPSO(systems, resources, resources.modelShaderPair) == PSOHandle::Invalid) {
		QFE_LOG("Failed to initialize the default model PSO.", QFE::LogLevel::Warning);
	}

	// 画面合成用スプライトのシェーダーとPSOを準備する。
	QFE::GRAPHIC::CreateShaderPair(
		graphicEngine.get(), vsDirName, psDirName,
		"Object2d.VS.hlsl", "Object2d.PS.hlsl", resources.spriteShaderPairHandle);
	QFE::GRAPHIC::CreateGraphicPSO(
		graphicEngine.get(), resources.spriteShaderPairHandle,
		QFE::GRAPHIC::RasterizerType::CullNone, QFE::GRAPHIC::BlendMode::kBlendModeNormal,
		QFE::GRAPHIC::DepthStencilDescType::None, DXGI_FORMAT_R8G8B8A8_UNORM,
		resources.spriteUnormPsoHandle);
	QFE::GRAPHIC::CreateGraphicPSO(
		graphicEngine.get(), resources.spriteShaderPairHandle,
		QFE::GRAPHIC::RasterizerType::CullNone, QFE::GRAPHIC::BlendMode::kBlendModeNormal,
		QFE::GRAPHIC::DepthStencilDescType::None, DXGI_FORMAT_R8G8B8A8_UNORM_SRGB,
		resources.spriteSrgbPsoHandle);

	const std::vector<MeshVertexData> spriteVertices = QFE::ASSET::CreatePrimitiveMesh("Primitive/Quad");
	QFE::GRAPHIC::CreateVertexBuffer(
		graphicEngine.get(), spriteVertices, "SpriteQuad", resources.spriteVertexBufferHandle);
	if (!resources.textRenderer.Initialize(*graphicEngine, vsDirName, psDirName)) {
		QFE_LOG("Failed to initialize DirectX 12 MSDF text pipelines.", QFE::LogLevel::Warning);
	}

	// GPUパーティクル用の描画・コンピュートパイプラインを準備する。
	QFE::GRAPHIC::CreateShaderPair(
		graphicEngine.get(), vsDirName, psDirName,
		"GpuParticle.VS.hlsl", "GpuParticle.PS.hlsl", resources.particleShaderPairHandle);
	QFE::GRAPHIC::CreateGraphicPSO(
		graphicEngine.get(), resources.particleShaderPairHandle,
		QFE::GRAPHIC::RasterizerType::CullNone, QFE::GRAPHIC::BlendMode::kBlendModeAdd,
		QFE::GRAPHIC::DepthStencilDescType::Translucent, DXGI_FORMAT_R8G8B8A8_UNORM,
		resources.particleUnormPsoHandle);
	QFE::GRAPHIC::CreateGraphicPSO(
		graphicEngine.get(), resources.particleShaderPairHandle,
		QFE::GRAPHIC::RasterizerType::CullNone, QFE::GRAPHIC::BlendMode::kBlendModeAdd,
		QFE::GRAPHIC::DepthStencilDescType::Translucent, DXGI_FORMAT_R8G8B8A8_UNORM_SRGB,
		resources.particleSrgbPsoHandle);
	QFE::GRAPHIC::CreateComputePSO(
		graphicEngine.get(), csDirName, "ParticleEmitter.CS.hlsl",
		resources.particleComputePsoHandle);

	// 既定テクスチャも、アセットから読み込んだ画像と同じ型でキャッシュする。
	QFE::GRAPHIC::DirectXResourceHandle texture;
	if (QFE::GRAPHIC::GetBlackCubeMapTextureHandle(graphicEngine.get(), texture))
		resources.textureHandleMap["BlackCubeMap"] = static_cast<TextureHandle>(texture);
	if (QFE::GRAPHIC::GetWhite1x1TextureHandle(graphicEngine.get(), texture))
		resources.textureHandleMap["White1x1"] = static_cast<TextureHandle>(texture);

	// オフスクリーンレンダーターゲットの作成
	for (int i = 0; i < 4; ++i) {
		QFE::GRAPHIC::RenderTargetHandle offScreenRenderTargetHandle;
		QFE::GRAPHIC::CreateOffScreenRenderTarget(
			graphicEngine.get(), offScreenRenderTargetHandle, resources.windowWidth, resources.windowHeight, DXGI_FORMAT_R16G16B16A16_FLOAT);
		resources.renderTargets.push_back(offScreenRenderTargetHandle);
	}

	// ビューポートとシザー矩形の作成
	QFE::GRAPHIC::CreateViewport(graphicEngine.get(), resources.viewportHandle, resources.windowWidth, resources.windowHeight);
	QFE::GRAPHIC::CreateScissorRect(graphicEngine.get(), resources.scissorRectHandle, 0, 0,
		static_cast<int32_t>(resources.windowWidth), static_cast<int32_t>(resources.windowHeight));

	// シーン合成の出力をポストプロセスへ渡せるようにする。
	const bool postProcessEnabled = resources.config.postProcess.IsEnabled();
	if (!resources.sceneLighting.Initialize(*graphicEngine, vsDirName, psDirName, csDirName,
		resources.windowWidth, resources.windowHeight, postProcessEnabled)) {
		QFE_LOG("Failed to initialize scene lighting.", QFE::LogLevel::Error);
	}
	if (postProcessEnabled && !resources.scenePostProcess.Initialize(
		*graphicEngine, csDirName, resources.windowWidth, resources.windowHeight)) {
		QFE_LOG("Failed to initialize scene post-processing; using the original scene color.", QFE::LogLevel::Warning);
	}
}

void QFE::FRAMEWORK::EnginePreDraw(WindowsQuickForgeEngineSystems& systems, WindowsEngineResources& resources,
	[[maybe_unused]] RoomRegionProvider collectRoomRegions) {
	auto& graphicEngine = systems.graphicEngine;
	auto& guiManager = systems.guiManager;
	auto& fpsCounter = systems.fpsCounter;
	auto* d3d12GraphicEngine =
		dynamic_cast<QFE::GRAPHIC::D3D12GraphicEngine*>(graphicEngine.get());
	if (d3d12GraphicEngine == nullptr || guiManager == nullptr) {
		return;
	}
	QFE::SCENE::SceneManager& sceneManager = *systems.sceneManager;
	QFE::EntityManager& entityManager = sceneManager.GetCurrentSceneEntityManager();
	const DeathScreenView deathScreen = FindDeathScreen(sceneManager);
	if (resources.showCinematicBars) {
		// ゲーム実行中は一部の操作だけが禁止された場合も黒帯を進める。
		const bool inputBlocked = QFE::FRAMEWORK::HasBlockedGameInput(sceneManager);
		const float deltaTime = systems.fpsCounter ? systems.fpsCounter->GetDeltaTime() : 0.0f;
		for (const auto sceneId : sceneManager.GetSceneIds()) {
			auto* sceneEntities = sceneManager.GetSceneEntityManager(sceneId);
			if (!sceneEntities) continue;
			sceneEntities->Each<QFE::SCENE::CinematicBarsComponent>([&](uint32_t, QFE::SCENE::CinematicBarsComponent& bars) {
				QFE::FRAMEWORK::UpdateCinematicBars(bars, inputBlocked || bars.gameInputLocked, deltaTime);
			});
		}
	}
	resources.debugLines.clear();

	if (resources.showSplinePaths && sceneManager.IsSceneVisible(QFE::SCENE::MainSceneId)) QFE::FRAMEWORK::DrawSplineMovementPaths(
		entityManager,
		[&resources](
			const QFE::MATH::Vector3& start,
			const QFE::MATH::Vector3& end,
			const QFE::MATH::Vector4& color) {
			resources.debugLines.push_back({ start, end, color });
		});

#if defined(QFE_MODE_DEBUG) || defined(QFE_MODE_DEVELOPMENT)
	if (resources.showRoomBounds && collectRoomRegions && sceneManager.IsSceneVisible(QFE::SCENE::MainSceneId)) {
		// カメラ切り替えと同じ中心・範囲を使い、デバッグ表示の境界を一致させる。
		for (const auto& room : collectRoomRegions(entityManager)) {
			QFE::MATH::EulerTransform boxTransform{};
			boxTransform.translate = room.center;
			QFE::FRAMEWORK::ColliderDebugDraw::Box(boxTransform, room.halfExtents, false,
				[&resources](const QFE::MATH::Vector3& start, const QFE::MATH::Vector3& end) {
					resources.debugLines.push_back({ start, end, { 1.0f, 0.75f, 0.1f, 1.0f } });
				});
		}
	}
	if (resources.showColliders && sceneManager.IsSceneVisible(QFE::SCENE::MainSceneId)) {
	// Use the same local Transform and unscaled dimensions as CollisionSystem.
	const auto drawColliderLine = [&resources](const QFE::MATH::Vector3& start,
		const QFE::MATH::Vector3& end) {
		resources.debugLines.push_back({ start, end, { 0.2f, 1.0f, 0.3f, 1.0f } });
	};
	entityManager.Each<QFE::SCENE::SphereColliderComponent, QFE::SCENE::TransformComponent>(
		[&](uint32_t, const QFE::SCENE::SphereColliderComponent& collider,
			const QFE::SCENE::TransformComponent& transform) {
			QFE::FRAMEWORK::ColliderDebugDraw::Sphere(transform.transform.translate, collider.radius, drawColliderLine);
		});
	entityManager.Each<QFE::SCENE::AABBColliderComponent, QFE::SCENE::TransformComponent>(
		[&](uint32_t, const QFE::SCENE::AABBColliderComponent& collider,
			const QFE::SCENE::TransformComponent& transform) {
			QFE::FRAMEWORK::ColliderDebugDraw::Box(transform.transform, collider.halfExtents, false, drawColliderLine);
		});
	entityManager.Each<QFE::SCENE::OBBColliderComponent, QFE::SCENE::TransformComponent>(
		[&](uint32_t, const QFE::SCENE::OBBColliderComponent& collider,
			const QFE::SCENE::TransformComponent& transform) {
			QFE::FRAMEWORK::ColliderDebugDraw::Box(transform.transform, collider.halfExtents, true, drawColliderLine);
		});
	}
#endif

	// 旧スカイボックスと同様、シーン内の最初の可視キューブマップを背景に使う。
	QFE::GRAPHIC::GetBlackCubeMapTextureHandle(graphicEngine.get(), resources.skyBoxTextureHandle);
	resources.skyBoxVisible = false;
	if (sceneManager.IsSceneVisible(QFE::SCENE::MainSceneId)) entityManager.Each<QFE::SCENE::SkyBoxComponent>(
		[&](uint32_t, QFE::SCENE::SkyBoxComponent& skyBox) {
			if (!skyBox.visible || resources.skyBoxVisible) return;
			std::string textureName = skyBox.textureName;
			const std::string texturePathUtf8 = resources.assetDir + textureName;
			const std::filesystem::path texturePath(std::u8string(reinterpret_cast<const char8_t*>(texturePathUtf8.data()), texturePathUtf8.size()));
			if (textureName.empty()) {
				skyBox.renderErrorMessage = "Select a cubemap DDS texture.";
				return;
			}
			std::string extension = texturePath.extension().string();
			std::transform(extension.begin(), extension.end(), extension.begin(),
				[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			if (extension != ".dds" || !std::filesystem::is_regular_file(texturePath)) {
				skyBox.renderErrorMessage = "Cubemap DDS not found: " + textureName;
				return;
			}
			if (!QFE::FRAMEWORK::LoadTexture(systems, resources.assetDir, textureName,
				resources.textureHandleMap)) {
				skyBox.renderErrorMessage = "Failed to load cubemap: " + textureName;
				return;
			}
			resources.skyBoxTextureHandle = static_cast<QFE::GRAPHIC::DirectXResourceHandle>(resources.textureHandleMap.at(textureName));
			resources.skyBoxVisible = true;
			skyBox.renderErrorMessage.clear();
		});

	auto& meshes = d3d12GraphicEngine->GetMeshManager();
	const auto loadedScenes = sceneManager.GetSceneIds();
	// サブシーンが破棄された場合も、専用のメッシュスロットを GPU の完了後に返す。
	std::erase_if(resources.modelScenes, [&](const auto& entry) {
		if (std::ranges::find(loadedScenes, entry.first) != loadedScenes.end()) return false;
		for (const auto& [entity, handle] : entry.second.animatedMeshesByEntity) {
			(void)entity;
			meshes.Remove(handle);
		}
		return true;
	});
	// モデルの処理とアニメーション用 GPU リソースはシーンごとに分離する。
	for (const auto sceneId : loadedScenes) {
		if (!sceneManager.IsSceneVisible(sceneId) || !sceneManager.SetCurrentScene(sceneId)) continue;
		auto& sceneEntities = sceneManager.GetCurrentSceneEntityManager();
		auto& modelState = resources.modelScenes[sceneId];
		if (modelState.animatedVertexSceneRevision != sceneManager.GetSceneRevision()) {
			for (const auto& [entityId, handle] : modelState.animatedMeshesByEntity) {
				if (auto* model = sceneEntities.GetComponentPtr<QFE::SCENE::ModelRenderComponent>(entityId)) {
					if (model->animatedMeshHandle == static_cast<uint32_t>(handle)) {
						model->animatedMeshHandle = UINT32_MAX;
						model->animatedBufferModelName.clear();
					}
				}
				meshes.Remove(handle);
			}
			modelState.animatedMeshesByEntity.clear();
			modelState.animatedVertexSceneRevision = sceneManager.GetSceneRevision();
		}
		std::unordered_set<uint32_t> activeAnimatedVertices;
		sceneEntities.Each<QFE::SCENE::ModelRenderComponent>([&](uint32_t, QFE::SCENE::ModelRenderComponent& model) {
			// Transformを失ったEntityにも前フレームの描画ハンドルを残さない。
			model.canRender = false;
		});

		sceneEntities.Each<QFE::SCENE::ModelRenderComponent, QFE::SCENE::TransformComponent>(
			[&](uint32_t entityId, QFE::SCENE::ModelRenderComponent& modelRenderComp, QFE::SCENE::TransformComponent& transformComp) {
				modelRenderComp.canRender = false;
				QFE::MATH::EulerTransform objTransform = transformComp.transform;

				if (sceneEntities.HasComponent < QFE::SCENE::AnimationComponent>(entityId)) {
					QFE::SCENE::AnimationComponent& animationComp = sceneEntities.GetComponent<QFE::SCENE::AnimationComponent>(entityId);
					objTransform.translate += animationComp.transform.translate;
					objTransform.rotate += animationComp.transform.rotate;
					objTransform.scale *= animationComp.transform.scale;
				}
				const QFE::MATH::Matrix4x4 worldMatrix =
					QFE::SCENE::GetWorldMatrix(sceneEntities, entityId, &objTransform);

				QFE::GRAPHIC::DirectXResourceAllocator* resourceAllocator =
					d3d12GraphicEngine->GetDirectXResourceAllocator();
				QFE::GRAPHIC::DirectXResourceHandle transformMatrixBufferHandle =
					resourceAllocator->AllocateConstantBuffer<ObjectTransformGpuData>();
				QFE::GRAPHIC::UpdateObject3dWVPMatrix(graphicEngine.get(), transformMatrixBufferHandle, worldMatrix, resources.viewProj);
				modelRenderComp.transformMatrixBufferHandle =
					static_cast<uint32_t>(transformMatrixBufferHandle);

				// マテリアルの更新
				if (sceneEntities.HasComponent<QFE::SCENE::MaterialComponent>(entityId) == false) {
					modelRenderComp.renderErrorMessage = "Missing MaterialComponent for entity: " + std::to_string(entityId);
					return;
				}
				QFE::GRAPHIC::DirectXResourceHandle materialBufferHandle =
					resourceAllocator->AllocateConstantBuffer<MaterialGpuData>();
				MaterialGpuData* materialData =
					d3d12GraphicEngine->GetConstantBufferData<MaterialGpuData>(materialBufferHandle);
				QFE::SCENE::MaterialComponent& materialComp = sceneEntities.GetComponent<QFE::SCENE::MaterialComponent>(entityId);
				materialData->color = materialComp.albedoColor;
				materialData->metallic = materialComp.metallic;
				materialData->smoothness = materialComp.smoothness;
				materialData->uvTransform = QFE::MATH::Matrix4x4::MakeAffineMatrix(materialComp.uvTransform);
				materialData->outlineMask = 0u;
				const auto& postProcess = resources.config.postProcess;
				if (!deathScreen.active && postProcess.HasOutlines()) {
					if (const auto* info = sceneEntities.GetComponentPtr<QFE::SCENE::ObjectInfoComponent>(entityId)) {
						const auto& styles = postProcess.outlineStyles;
						const size_t count = (std::min)(styles.size(), static_cast<size_t>(ScenePostProcessSettings::maxOutlineStyles));
						// 一つのモデルに複数の輪郭を重ねるため、一致したタグをすべて残す。
						for (size_t i = 0; i < count; ++i) {
							if (std::ranges::find(info->tags, styles[i].tag) == info->tags.end()) continue;
							materialData->outlineMask |= (1u << i);
						}
					}
				}
				const QFE::SCENE::ShaderComponent* shader = sceneEntities.HasComponent<QFE::SCENE::ShaderComponent>(entityId)
					? &sceneEntities.GetComponent<QFE::SCENE::ShaderComponent>(entityId) : nullptr;
				if (deathScreen.active) {
					// G-buffer に対象識別値を入れ、最終映像で対象だけを赤くする。
					const bool selected = sceneId == deathScreen.sceneId &&
						(entityId == deathScreen.playerId || entityId == deathScreen.causeId || entityId == deathScreen.attackerId);
					materialData->receiveShadow = selected ? 3.0f : 2.0f;
				} else {
					materialData->receiveShadow = shader == nullptr || shader->receiveShadow ? 1.0f : 0.0f;
				}
				modelRenderComp.materialResourceHandle = static_cast<uint32_t>(materialBufferHandle);

				// 頂点バッファの更新
				std::string modelError;
				const auto modelAsset = systems.modelLoader->LoadModel(modelRenderComp.modelName, resources.modelDir, modelError);
				if (!modelAsset || !modelAsset->data) {
					modelRenderComp.renderErrorMessage = "Failed to load model: " + modelError;
					return;
				}
				const auto& modelData = *modelAsset->data;
				const std::string& modelKey = modelRenderComp.modelName;
				const auto mesh = PrepareModelMesh(meshes, resources, modelKey, modelAsset, modelRenderComp.renderErrorMessage);
				if (mesh == QFE::GRAPHIC::MeshHandle::Invalid) return;
				modelRenderComp.meshHandle = static_cast<uint32_t>(mesh);
				const std::string& pathText = modelAsset->sourcePath.empty() ? modelRenderComp.modelName : modelAsset->sourcePath;
				const std::filesystem::path modelPath(std::u8string(reinterpret_cast<const char8_t*>(pathText.data()), pathText.size()));
				std::string extension = modelPath.extension().string();
				std::transform(extension.begin(), extension.end(), extension.begin(),
					[](unsigned char value) { return static_cast<char>(std::tolower(value)); });
				bool animatedGlb = false;
				std::vector<MeshVertexData> sampledVertices;
				auto* skeleton = sceneEntities.GetComponentPtr<QFE::SCENE::SkeletonAnimationComponent>(entityId);
				if (extension == ".glb" && skeleton != nullptr && modelAsset->loader) {
					const std::string& filePath = modelAsset->sourcePath;
					const auto clipNames = modelAsset->loader->GetGlbAnimationNames(filePath);
					animatedGlb = !clipNames.empty();
					if (animatedGlb) {
						const double duration = modelAsset->loader->GetGlbAnimationDuration(filePath, skeleton->glbAnimationName);
						if (!skeleton->glbAnimationName.empty() &&
							std::find(clipNames.begin(), clipNames.end(), skeleton->glbAnimationName) == clipNames.end()) {
							modelRenderComp.renderErrorMessage = "GLB animation not found: " + skeleton->glbAnimationName;
							return;
						}
						if (modelRenderComp.animatedBufferModelName != modelKey) {
							const auto previous = modelState.animatedMeshesByEntity.find(entityId);
							if (previous != modelState.animatedMeshesByEntity.end()) {
								meshes.Remove(previous->second);
								modelState.animatedMeshesByEntity.erase(previous);
							}
							modelRenderComp.animatedMeshHandle = UINT32_MAX;
							modelRenderComp.animatedBufferModelName = modelKey;
							skeleton->glbAnimationTime = 0.0;
						}
						if (skeleton->activeGlbAnimationName != skeleton->glbAnimationName) {
							skeleton->glbAnimationTime = 0.0;
							skeleton->activeGlbAnimationName = skeleton->glbAnimationName;
						}
						if (!resources.gamePaused && skeleton->playGlbAnimation && sceneManager.IsSceneUpdating(sceneId)) {
							skeleton->glbAnimationTime +=
								static_cast<double>(fpsCounter->GetDeltaTime() * deathScreen.timeScale) * (std::max)(0.0f, skeleton->glbAnimationSpeed);
							if (duration > 0.0) {
								skeleton->glbAnimationTime = skeleton->loopGlbAnimation
									? std::fmod(skeleton->glbAnimationTime, duration)
									: (std::min)(skeleton->glbAnimationTime, duration);
							}
						}
						if (!modelAsset->loader->SampleGlbAnimation(
							filePath, skeleton->glbAnimationName, skeleton->glbAnimationTime, sampledVertices)) {
							modelRenderComp.renderErrorMessage = "Failed to sample GLB animation: " + skeleton->glbAnimationName;
							return;
						}
						if (sampledVertices.size() != modelData.meshes[0].vertices.size()) {
							modelRenderComp.renderErrorMessage = "GLB animation vertex count changed";
							return;
						}
						auto animatedMesh = static_cast<QFE::GRAPHIC::MeshHandle>(modelRenderComp.animatedMeshHandle);
						if (animatedMesh == QFE::GRAPHIC::MeshHandle::Invalid) {
							// 同じモデルでも姿勢が異なるので、アニメーションの頂点はシーンと個体で分ける。
							const auto name = "\x1f" "Animated:" + std::to_string(sceneId) + ":" + std::to_string(entityId);
							animatedMesh = meshes.Register(name, sampledVertices, modelData.meshes[0].indices.GetInternalVector());
							if (animatedMesh == QFE::GRAPHIC::MeshHandle::Invalid) {
								modelRenderComp.renderErrorMessage = "Failed to register animated mesh: " + modelKey;
								return;
							}
							modelRenderComp.animatedMeshHandle = static_cast<uint32_t>(animatedMesh);
						} else if (!meshes.UpdateVertices(animatedMesh, sampledVertices)) {
							modelRenderComp.renderErrorMessage = "Failed to update animated mesh: " + modelKey;
							return;
						}
						modelRenderComp.meshHandle = static_cast<uint32_t>(animatedMesh);
						modelState.animatedMeshesByEntity[entityId] = animatedMesh;
						activeAnimatedVertices.insert(entityId);
					}
				}
				if (!animatedGlb) {
					modelRenderComp.animatedBufferModelName.clear();
					modelRenderComp.animatedMeshHandle = UINT32_MAX;
					if (skeleton) {
						skeleton->activeGlbAnimationName.clear();
						skeleton->glbAnimationTime = 0.0;
					}
				}

				// モデル固有の色を掛け、テクスチャの選択は DrawModel と共通化する。
				const auto& modelMaterial = modelData.meshes[0].material;
				materialData->color *= modelMaterial.baseColor;
				QFE::GRAPHIC::DirectXResourceHandle textureHandle;
				if (!PrepareModelTexture(systems, resources, *d3d12GraphicEngine, modelMaterial,
					modelRenderComp.textureName, textureHandle, modelRenderComp.renderErrorMessage)) return;
				modelRenderComp.textureResourceHandle = static_cast<uint32_t>(textureHandle);

				// 通常描画とシャドウマップで使うバッファがすべて揃った。
				modelRenderComp.canRender = true;
				modelRenderComp.renderErrorMessage = "";
			});


		// コンポーネント削除・Entity削除・静的モデルへの切り替えも含めて回収する。
		for (const auto& [entityId, handle] : CollectUnusedAnimatedBuffers(modelState.animatedMeshesByEntity, activeAnimatedVertices)) {
			if (auto* model = sceneEntities.GetComponentPtr<QFE::SCENE::ModelRenderComponent>(entityId)) {
				if (model->animatedMeshHandle == static_cast<uint32_t>(handle)) {
					model->animatedMeshHandle = UINT32_MAX;
					model->animatedBufferModelName.clear();
				}
			}
			meshes.Remove(handle);
		}

	}
	sceneManager.SetCurrentScene(QFE::SCENE::MainSceneId);

	// 表示対象ごとに独立した EntityManager からスプライトを準備する。
	for (const auto sceneId : sceneManager.GetSceneIds()) {
		if (!sceneManager.IsSceneVisible(sceneId)) continue;
		PrepareSceneSprites(systems, resources, *sceneManager.GetSceneEntityManager(sceneId), d3d12GraphicEngine);
	}

	QFE::FRAMEWORK::PreDrawGraphicEngine(graphicEngine.get());
}

void QFE::FRAMEWORK::EnginePostDraw(WindowsQuickForgeEngineSystems& systems, WindowsEngineResources& resources) {
	auto& graphicEngine = systems.graphicEngine;
	auto* d3d12GraphicEngine =
		dynamic_cast<QFE::GRAPHIC::D3D12GraphicEngine*>(graphicEngine.get());
	if (d3d12GraphicEngine == nullptr) {
		resources.modelDrawQueue.Clear();
		resources.screenDrawQueue.Clear();
		return;
	}
	QFE::SCENE::SceneManager& sceneManager = *systems.sceneManager;
	const DeathScreenView deathScreen = FindDeathScreen(sceneManager);
	const bool deathScreenActive = deathScreen.active;
	// Graphics を呼ぶ箇所で使用する描画先の型に変換する。
	const auto finalTarget = static_cast<QFE::GRAPHIC::RenderTargetHandle>(resources.finalRenderTargetHandle);
	// 更新を止めたシーンは GPU 上の粒子状態も進めない。
	for (const auto sceneId : sceneManager.GetSceneIds()) {
		if (!deathScreenActive && !resources.gamePaused && sceneManager.IsSceneUpdating(sceneId) && sceneManager.SetCurrentScene(sceneId)) UpdateParticleEmitters(systems, resources);
	}
	sceneManager.SetCurrentScene(QFE::SCENE::MainSceneId);


	// 表示中のシーンのライトを集め、既存と同じ順序で上限を適用する。
	std::vector<std::pair<std::pair<uint64_t, uint32_t>, DirectionalLightGpu>> lights;
	std::vector<QFE::GRAPHIC::MeshDrawItem> sceneModels, shadowCasters;
	struct ModelBatch {
		size_t first;
		PSOHandle pipeline;
	};
	std::vector<ModelBatch> modelBatches;
	const auto defaultPipeline = resources.modelPSOs[static_cast<size_t>(ModelRasterizer::Solid)];
	const auto addModel = [&](const QFE::GRAPHIC::MeshDrawItem& item, PSOHandle pipeline) {
		// ブレンドの順番を維持するため、同じ PSO が連続する範囲だけをまとめる。
		if (modelBatches.empty() || modelBatches.back().pipeline != pipeline)
			modelBatches.push_back({ sceneModels.size(), pipeline });
		sceneModels.push_back(item);
	};
	for (const auto sceneId : sceneManager.GetSceneIds()) {
		if (!sceneManager.IsSceneVisible(sceneId)) continue;
		auto& entities = *sceneManager.GetSceneEntityManager(sceneId);
		entities.Each<QFE::SCENE::DirectionalLightComponent>(
			[&](uint32_t entityId, const QFE::SCENE::DirectionalLightComponent& light) {
				const auto direction = QFE::SCENE::DirectionalLightComponent::NormalizeDirection(light.direction);
				lights.push_back({ { sceneId, entityId }, { { direction.x, direction.y, direction.z,
					(std::max)(0.0f, light.intensity) } } });
			});
		entities.Each<QFE::SCENE::ModelRenderComponent>(
			[&](uint32_t entityId, const QFE::SCENE::ModelRenderComponent& model) {
				if (!model.canRender) return;
				using Handle = QFE::GRAPHIC::DirectXResourceHandle;
				const QFE::GRAPHIC::MeshDrawItem item{
					static_cast<QFE::GRAPHIC::MeshHandle>(model.meshHandle),
					static_cast<Handle>(model.transformMatrixBufferHandle),
					static_cast<Handle>(model.materialResourceHandle),
					static_cast<Handle>(model.textureResourceHandle)
				};
				addModel(item, defaultPipeline);
				const auto* shader = entities.GetComponentPtr<QFE::SCENE::ShaderComponent>(entityId);
				if (!deathScreenActive && (!shader || shader->castShadow)) shadowCasters.push_back(item);
			});
	}
	// アプリからの要求も同じ G-buffer と影の描画に渡し、フレームをまたいで持ち越さない。
	auto& meshes = d3d12GraphicEngine->GetMeshManager();
	auto* allocator = d3d12GraphicEngine->GetDirectXResourceAllocator();
	for (const auto& request : resources.modelDrawQueue.GetRequests()) {
		std::string error;
		const auto asset = systems.modelLoader->LoadModel(request.modelName, resources.modelDir, error);
		if (!asset || !asset->data) continue;
		const auto mesh = PrepareModelMesh(meshes, resources, request.modelName, asset, error);
		if (mesh == QFE::GRAPHIC::MeshHandle::Invalid) continue;
		const auto& modelMaterial = asset->data->meshes[0].material;
		QFE::GRAPHIC::DirectXResourceHandle texture;
		if (!PrepareModelTexture(systems, resources, *d3d12GraphicEngine, modelMaterial, {}, texture, error)) continue;

		const auto transform = allocator->AllocateConstantBuffer<ObjectTransformGpuData>();
		QFE::GRAPHIC::UpdateObject3dWVPMatrix(graphicEngine.get(), transform,
			QFE::MATH::Matrix4x4::MakeAffineMatrix(request.transform), resources.viewProj);
		const auto material = allocator->AllocateConstantBuffer<MaterialGpuData>();
		auto* materialData = d3d12GraphicEngine->GetConstantBufferData<MaterialGpuData>(material);
		*materialData = MaterialGpuData{};
		materialData->color = request.color;
		materialData->color *= modelMaterial.baseColor;
		// 死亡演出中はシーンの演出対象外モデルと同じ識別値にする。
		materialData->receiveShadow = deathScreenActive ? 2.0f : (request.receiveShadow ? 1.0f : 0.0f);

		const QFE::GRAPHIC::MeshDrawItem item{ mesh, transform, material, texture };
		// 他の描画パス用の PSO をモデル用として扱わず、指定が無効なら既定の PSO で描く。
		const auto pipeline = request.pipeline != PSOHandle::Invalid &&
			std::ranges::find(resources.modelPSOs, request.pipeline) != resources.modelPSOs.end()
			? request.pipeline : defaultPipeline;
		addModel(item, pipeline);
		if (!deathScreenActive && request.castShadow) shadowCasters.push_back(item);
	}
	resources.modelDrawQueue.Clear();

	// 通常描画はブレンド順を保ち、深度だけの影はメッシュとテクスチャでまとめる。
	for (size_t index = 0; index < modelBatches.size(); ++index) {
		const auto& batch = modelBatches[index];
		const size_t end = index + 1 < modelBatches.size() ? modelBatches[index + 1].first : sceneModels.size();
		const auto items = std::span<const QFE::GRAPHIC::MeshDrawItem>(sceneModels).subspan(batch.first, end - batch.first);
		if (!QFE::GRAPHIC::DrawMeshInstances(*graphicEngine, static_cast<QFE::GRAPHIC::PSOHandle>(batch.pipeline),
			resources.viewportHandle, resources.scissorRectHandle, resources.renderTargets, items)) {
			QFE_LOG("Failed to draw scene mesh instances.", QFE::LogLevel::Warning);
		}
	}
	std::sort(shadowCasters.begin(), shadowCasters.end(), [](const auto& a, const auto& b) {
		return std::pair{ a.mesh, a.texture } < std::pair{ b.mesh, b.texture };
	});
	std::sort(lights.begin(), lights.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
	const bool lightCapacityExceeded = lights.size() > resources.config.directionalLightMaxNum;
	if (lightCapacityExceeded && !resources.directionalLightCapacityWarning) {
		QFE::DebugLog("Directional light capacity exceeded; additional lights are ignored.", QFE::LogLevel::Warning);
	}
	resources.directionalLightCapacityWarning = lightCapacityExceeded;
	std::vector<DirectionalLightGpu> activeLights;
	const size_t lightCount = (std::min)(lights.size(), static_cast<size_t>(resources.config.directionalLightMaxNum));
	activeLights.reserve(lightCount);
	for (size_t i = 0; i < lightCount; ++i) activeLights.push_back(lights[i].second);

	// 背景は描画モデルのないシーンでも生成し、ポストプロセスには既存のG-bufferを渡す。
	std::array<QFE::GRAPHIC::DirectXResourceHandle, 4> gBuffer;
	for (size_t i = 0; i < gBuffer.size(); ++i) {
		QFE::GRAPHIC::GetRenderResourceHandle(graphicEngine.get(), resources.renderTargets[i], gBuffer[i]);
	}
	auto sceneColor = resources.sceneLighting.Render(*graphicEngine, gBuffer, resources.viewProj,
		resources.cameraPosition, resources.skyBoxTextureHandle, resources.skyBoxVisible, deathScreenActive,
		activeLights, shadowCasters);
	if (sceneColor != QFE::GRAPHIC::DirectXResourceHandle::Invalid) {
		if (!deathScreenActive) {
			auto depth = QFE::GRAPHIC::DirectXResourceHandle::Invalid;
			QFE::GRAPHIC::GetDepthStencilResourceHandle(graphicEngine.get(), depth);
			sceneColor = resources.scenePostProcess.Apply(*graphicEngine, resources.config.postProcess,
				sceneColor, gBuffer[0], gBuffer[1], depth, resources.viewProj, resources.cameraPosition);
		}
		QFE::GRAPHIC::CopySceneColorToRenderTarget(graphicEngine.get(), sceneColor, finalTarget);
	}

	// 表示を止めたシーンはその粒子を描かない。
	for (const auto sceneId : sceneManager.GetSceneIds()) {
		if (!deathScreenActive && sceneManager.IsSceneVisible(sceneId) && sceneManager.SetCurrentScene(sceneId)) DrawParticleEmitters(systems, resources);
	}
	sceneManager.SetCurrentScene(QFE::SCENE::MainSceneId);

	const QFE::GRAPHIC::PSOHandle spritePsoHandle =
		resources.finalRenderTargetHandle == RenderTargetHandle::SwapChain
		? resources.spriteSrgbPsoHandle
		: resources.spriteUnormPsoHandle;
	const auto fontRoot = PathFromUtf8(resources.assetDir) / L"fonts";
	if (!deathScreenActive) {
		// 3D テキストは不透明モデルの深度を使い、HUD より先に描く。
		for (const auto sceneId : sceneManager.GetSceneIds()) {
			if (!sceneManager.IsSceneVisible(sceneId)) continue;
			if (auto* sceneEntities = sceneManager.GetSceneEntityManager(sceneId)) {
				DrawSceneText<QFE::SCENE::Text3DComponent>(*graphicEngine, resources, *sceneEntities, fontRoot, false, resources.viewProj);
			}
		}
	}
	const auto screenProjection = QFE::MATH::Matrix4x4::MakeOrthographicMatrix(0.0f, 0.0f,
		static_cast<float>(resources.windowWidth), static_cast<float>(resources.windowHeight), 0.0f, 1.0f);
	// メインを先に描き、読み込み順にサブシーンを重ねる。
	for (const auto sceneId : sceneManager.GetSceneIds()) {
		if (deathScreenActive || !sceneManager.IsSceneVisible(sceneId) || !sceneManager.SetCurrentScene(sceneId)) continue;
		QFE::FRAMEWORK::DrawSceneSprites(
			sceneManager, graphicEngine.get(), spritePsoHandle,
			resources.viewportHandle, resources.scissorRectHandle,
			resources.spriteVertexBufferHandle, finalTarget);
		DrawSceneText<QFE::SCENE::Text2DComponent>(*graphicEngine, resources,
			*sceneManager.GetSceneEntityManager(sceneId), fontRoot, true, screenProjection);
	}
	sceneManager.SetCurrentScene(QFE::SCENE::MainSceneId);
	if (!deathScreenActive && resources.windowWidth > 0 && resources.windowHeight > 0) {
		// アプリの HUD はシーンの HUD の上、黒帯やフェードの下に重ねる。
		for (const auto& image : resources.screenDrawQueue.GetImages()) {
			// DDS は現在のテクスチャローダーでキューブマップとして扱う。
			if (IsDdsTexture(image.imageName) ||
				!LoadTexture(systems, resources.assetDir, image.imageName, resources.textureHandleMap)) continue;
			DrawScreenQuad(*d3d12GraphicEngine, resources, spritePsoHandle, screenProjection,
				image.position, image.size, image.color,
				static_cast<QFE::GRAPHIC::DirectXResourceHandle>(resources.textureHandleMap.at(image.imageName)));
		}
		for (const auto& text : resources.screenDrawQueue.GetTexts()) {
			const auto world = QFE::MATH::Matrix4x4::MakeTranslateMatrix({ text.position.x, text.position.y, 0.0f });
			DrawTextWithFont(*graphicEngine, resources, fontRoot, text.fontName, text.text, text.fontSize, text.color,
				QFE::MATH::Matrix4x4::Multiply(world, screenProjection), true);
		}
	}
	// 演出で HUD を隠している場合も、このフレームの要求は使い切る。
	resources.screenDrawQueue.Clear();
	if (resources.showCinematicBars && !deathScreenActive) {
		// 黒帯はゲーム実行時の演出として、全シーンのスプライトの上に重ねる。
		for (const auto sceneId : sceneManager.GetSceneIds()) {
			if (!sceneManager.IsSceneVisible(sceneId)) continue;
			auto* sceneEntities = sceneManager.GetSceneEntityManager(sceneId);
			if (!sceneEntities) continue;
			sceneEntities->Each<QFE::SCENE::CinematicBarsComponent>([&](uint32_t, QFE::SCENE::CinematicBarsComponent& bars) {
				const float height = static_cast<float>(resources.windowHeight) * QFE::FRAMEWORK::GetCinematicBarHeightRatio(bars);
				const float width = static_cast<float>(resources.windowWidth);
				DrawScreenRectangle(*d3d12GraphicEngine, resources, spritePsoHandle, screenProjection,
					0.0f, 0.0f, width, height, { 0.0f, 0.0f, 0.0f, 1.0f });
				DrawScreenRectangle(*d3d12GraphicEngine, resources, spritePsoHandle, screenProjection, 0.0f,
					static_cast<float>(resources.windowHeight) - height, width, height, { 0.0f, 0.0f, 0.0f, 1.0f });
			});
		}
	}
	if (!deathScreenActive && resources.finalRenderTargetHandle == RenderTargetHandle::SwapChain) {
		// 実行画面では ImGui の foreground に重ね、エディターでは各ビューがそれぞれ描画する。
		const auto displaySize = ImGui::GetIO().DisplaySize;
		QFE::FRAMEWORK::DrawDebugLines(resources.debugLines, resources.viewProj,
			{ 0.0f, 0.0f }, { displaySize.x, displaySize.y }, true);
	}

	// 全画面フェードをメニューの上に重ねると別シーンまで暗くなる。
	// 個別レンダーターゲットがない間は、サブシーン表示中の全画面フェードを省く。
	bool hasVisibleSubScene = false;
	for (const auto sceneId : sceneManager.GetSceneIds()) {
		if (sceneId != QFE::SCENE::MainSceneId && sceneManager.IsSceneVisible(sceneId)) hasVisibleSubScene = true;
	}
	const float sceneFadeAlpha = hasVisibleSubScene ? 0.0f : systems.sceneChangeTransition.GetFadeAlpha();
	if (deathScreenActive && deathScreen.fade > 0.0f) {
		// 背景だけでなく赤く強調した対象も、ゲーム描画の上から黒へ消す。
		DrawScreenRectangle(*d3d12GraphicEngine, resources, spritePsoHandle, screenProjection, 0.0f, 0.0f,
			static_cast<float>(resources.windowWidth), static_cast<float>(resources.windowHeight),
			{ 0.0f, 0.0f, 0.0f, deathScreen.fade });
	}
	if (!deathScreenActive && sceneFadeAlpha > 0.0f) {
		// フェードもゲーム画面の演出なので ImGui ではなくスプライトで描画する。
		DrawScreenRectangle(*d3d12GraphicEngine, resources, spritePsoHandle, screenProjection, 0.0f, 0.0f,
			static_cast<float>(resources.windowWidth), static_cast<float>(resources.windowHeight),
			{ 0.0f, 0.0f, 0.0f, sceneFadeAlpha });
	}

	// Editorの最終映像はImGuiからSRVとして読むため、スプライト描画後に読み取り状態へ戻す。
	if (resources.finalRenderTargetHandle != RenderTargetHandle::SwapChain) {
		QFE::GRAPHIC::DirectXResourceHandle finalRenderTargetResourceHandle;
		if (QFE::GRAPHIC::GetRenderResourceHandle(
			graphicEngine.get(), finalTarget, finalRenderTargetResourceHandle)) {
			QFE::GRAPHIC::TransitionResourceToState(
				graphicEngine.get(), finalRenderTargetResourceHandle,
				D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
		}
	}

	QFE::FRAMEWORK::SetSwapChainRenderTarget(*graphicEngine);
}

bool QFE::FRAMEWORK::LoadTexture(
	WindowsQuickForgeEngineSystems& systems, 
	const std::string& textureDir, const std::string& textureName, 
	std::map<std::string, TextureHandle>& textureHandles) {
	
	// すでに読み込まれている場合はスキップ
	if (textureHandles.find(textureName) != textureHandles.end()) {	
		return true;
	}

	const auto requested = PathFromUtf8(textureName);
	std::error_code pathError;
	std::string texturePath = std::filesystem::is_regular_file(requested, pathError) && !pathError
		? textureName : textureDir + textureName;
	QFE::GRAPHIC::DirectXResourceHandle textureHandle;
	bool result = QFE::GRAPHIC::LoadTextureFromFile(systems.graphicEngine.get(), texturePath, textureHandle);
	if (result) {
		// Graphics から返った整数 ID をフレームワーク側の型に変換して保存する。
		textureHandles[textureName] = static_cast<TextureHandle>(textureHandle);
	}
	return result;
}
