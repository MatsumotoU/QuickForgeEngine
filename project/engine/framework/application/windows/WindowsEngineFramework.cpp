#include "framework/application/WindowsEngineFramework.h"
#include "framework/application/RetiredModelResources.h"
#include "framework/application/CinematicBars.h"
#include "EngineDefines.h"

#include "core/file/FileUtility.h"

#include "graphics/D3D12GraphicEngine.h"
#include "graphics/interface/DirectXResourceFramework.h"
#include "graphics/interface/DirectXRenderFramework.h"
#include "gui/interface/IGuiManager.h"
#include "framework/window/WindowCoreFrameWork.h"
#include "framework/graphic/GraphicEngineCoreFramework.h"
#include "framework/gui/GuiCoreFramework.h"
#include "framework/assets/AssetsCoreFramework.h"
#include "input/interface/InputInterface.h"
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
#include "graphics/dx12/command/DirectXCommandManager.h"
#include "graphics/dx12/pipeline/rtpso/RaytracingAccelerationStructure.h"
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

	// 既存のスプライト描画を使い、ゲーム画面に画面座標の単色矩形を重ねる。
	void DrawScreenRectangle(QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, QFE::GRAPHIC::PSOHandle pso,
		float x, float y, float width, float height, const QFE::MATH::Vector4& color) {
		if (!systems.graphicEngine || width <= 0.0f || height <= 0.0f ||
			resources.windowWidth == 0 || resources.windowHeight == 0 ||
			pso == QFE::GRAPHIC::PSOHandle::Invalid ||
			resources.spriteVertexBufferHandle == QFE::GRAPHIC::DirectXResourceHandle::Invalid) return;
		auto* graphics = dynamic_cast<QFE::GRAPHIC::D3D12GraphicEngine*>(systems.graphicEngine.get());
		if (!graphics) return;
		auto* allocator = graphics->GetDirectXResourceAllocator();
		const auto transformHandle = allocator->AllocateConstantBuffer<ObjectTransformGpuData>("ScreenOverlayTransform");
		const auto materialHandle = allocator->AllocateConstantBuffer<MaterialGpuData>("ScreenOverlayMaterial");
		auto* material = graphics->GetConstantBufferData<MaterialGpuData>(materialHandle);
		if (!material) return;
		material->color = color;
		material->uvTransform = QFE::MATH::Matrix4x4::MakeIdentity4x4();
		material->metallic = 0.0f;
		material->smoothness = 0.0f;
		QFE::MATH::EulerTransform transform{};
		transform.scale = { width, height, 1.0f };
		transform.translate = { x + width * 0.5f, y + height * 0.5f, 0.0f };
		const auto projection = QFE::MATH::Matrix4x4::MakeOrthographicMatrix(0.0f, 0.0f,
			static_cast<float>(resources.windowWidth), static_cast<float>(resources.windowHeight), 0.0f, 1.0f);
		QFE::GRAPHIC::UpdateObject3dWVPMatrix(systems.graphicEngine.get(), transformHandle,
			QFE::MATH::Matrix4x4::MakeAffineMatrix(transform), projection);
		QFE::GRAPHIC::DirectXResourceHandle texture;
		QFE::GRAPHIC::GetWhite1x1TextureHandle(systems.graphicEngine.get(), texture);
		QFE::GRAPHIC::DrawGraphicPSO(systems.graphicEngine.get(), pso, resources.viewportHandle,
			resources.scissorRectHandle, resources.spriteVertexBufferHandle,
			{ transformHandle, materialHandle, texture }, { resources.finalRenderTargetHandle });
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
			if (QFE::FILE::HasExtension(textureName, "dds")) { sprite.renderErrorMessage = "Sprite textures require a 2D image, not a DDS cubemap."; return; }
			if (!textureName.empty()) {
				if (!QFE::FRAMEWORK::LoadTexture(
					systems, resources.assetDir, textureName,
					resources.textureHandleMap, resources.textureGpuIndexMap)) {
					sprite.renderErrorMessage = "Failed to load texture: " + textureName;
					return;
				}
				textureHandle = resources.textureHandleMap[textureName];
			}
			sprite.textureResourceHandle = static_cast<uint32_t>(textureHandle);
			sprite.canRender = true;
			sprite.renderErrorMessage.clear();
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
				if (QFE::FILE::HasExtension(textureName,"dds")) { emitter.renderErrorMessage = "Particle textures require a 2D image, not a DDS cubemap."; return; }
				
				if (!textureName.empty()) {
					if (!QFE::FRAMEWORK::LoadTexture(
						systems, resources.assetDir, textureName,
						resources.textureHandleMap, resources.textureGpuIndexMap)) {
						emitter.renderErrorMessage = "Failed to load particle texture: " + textureName;
						return;
					}
					textureHandle = resources.textureHandleMap.at(textureName);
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
			resources.finalRenderTargetHandle == QFE::GRAPHIC::RenderTargetHandle::SwapChain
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
					{ resources.finalRenderTargetHandle },
					runtime.particleCount, runtime.particleOffset);
			});
	}
}

bool QFE::FRAMEWORK::CreateWindowsQuickForgeEngineSystems(
	HINSTANCE hInstance, 
	const std::string& mainWindowName, uint32_t mainWindowWidth, uint32_t mainWindowHeight,
	WindowsQuickForgeEngineSystems& outSystems,
	ComponentRegistrationCallback registerApplicationComponents) {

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
	graphicFeatures.isRaytracingEnabled = true;
	graphicFeatures.isBuildInPipelineStateObjectsEnabled = true;
	graphicFeatures.isBuildInComputePipelineStateObjectsEnabled = true;
	graphicFeatures.isLineRenderingEnabled = true;
	outSystems.graphicEngine =
		QFE::FRAMEWORK::CreateGraphicEngine(*outSystems.windowManager, graphicFeatures);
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
	if (registerApplicationComponents != nullptr &&
		!registerApplicationComponents(*outSystems.componentRegistry)) {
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

void QFE::FRAMEWORK::UpdateWindowsSceneSystems(WindowsQuickForgeEngineSystems& systems, WindowsEngineResources& resources, float deltaTime) {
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
		UpdateRoomCameras(entities, deltaTime);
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
	UpdateRoomCameras(entities, deltaTime);
	// 置き換えによって EntityManager が無効になり得るため、遷移は最後に行う。
	systems.sceneChangeTransition.Update(scene, deltaTime, scene.GetCurrentSceneId());
}

void QFE::FRAMEWORK::EndWindowsEngineFrame(WindowsQuickForgeEngineSystems& systems, WindowsEngineResources* resources) {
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
	const bool gpuComplete = systems.graphicEngine && QFE::FRAMEWORK::PostDrawGraphicEngine(systems.graphicEngine.get());
	if (gpuComplete && resources) {
		// PostDrawはコマンドを送信し、GPUの完了を待つ。古い版はこの後でのみ解放する。
		auto* graphics = dynamic_cast<QFE::GRAPHIC::D3D12GraphicEngine*>(systems.graphicEngine.get());
		if (graphics) {
			auto* container = graphics->GetDirectXResourceContainer();
			if (container) {
				for (const auto handle : resources->retiredAnimatedVertexBuffers) container->RemoveResource(handle);
				resources->retiredAnimatedVertexBuffers.clear();
			}

		}
	}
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
	std::string rtDirName = resources.rtDirName;

	//====================
	// ここから描画の準備
	//====================

	// シェーダーペアを生成
	QFE::GRAPHIC::CreateShaderPair(graphicEngine.get(), vsDirName, psDirName, "Object3d.GBuffer.VS.hlsl", "Object3d.GBuffer.PS.hlsl", resources.shaderPairHandle);
	// パイプラインステートオブジェクトを生成
	
	QFE::GRAPHIC::CreateGraphicPSO(graphicEngine.get(), resources.shaderPairHandle,
		QFE::GRAPHIC::RasterizerType::Default, QFE::GRAPHIC::BlendMode::kBlendModeNormal,
		QFE::GRAPHIC::DepthStencilDescType::Default, resources.psoHandle);
	QFE::GRAPHIC::GetGraphicPSORootParameterTypeList(graphicEngine.get(), resources.psoHandle, resources.rootParameterTypes);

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

	QFE::GRAPHIC::GetBlackCubeMapTextureHandle(graphicEngine.get(), resources.textureHandleMap["BlackCubeMap"]);
	QFE::GRAPHIC::GetWhite1x1TextureHandle(graphicEngine.get(), resources.textureHandleMap["White1x1"]);
	if (auto* graphics = dynamic_cast<QFE::GRAPHIC::D3D12GraphicEngine*>(graphicEngine.get())) {
		auto* container = graphics->GetDirectXResourceContainer();
		resources.textureGpuIndexMap["BlackCubeMap"] = container->GetTextureDescriptorIndex(resources.textureHandleMap["BlackCubeMap"]);
		resources.textureGpuIndexMap["White1x1"] = container->GetTextureDescriptorIndex(resources.textureHandleMap["White1x1"]);
	}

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

	// ポストプロセスを使う場合は、レイトレーシングの出力をCSから読めるようにする。
	const bool postProcessEnabled = resources.config.postProcess.IsEnabled();
	const bool sceneColorReady = QFE::GRAPHIC::CreateUAVBuffer(graphicEngine.get(), resources.uavBufferHandle,
		resources.windowWidth, resources.windowHeight, L"UAVBuffer", postProcessEnabled);
	if (postProcessEnabled && sceneColorReady && !resources.scenePostProcess.Initialize(
		*graphicEngine, csDirName, resources.windowWidth, resources.windowHeight)) {
		QFE_LOG("Failed to initialize scene post-processing; using the original scene color.", QFE::LogLevel::Warning);
	}

	// レイトレーシングパイプラインステートオブジェクトの作成
	QFE::GRAPHIC::CreateRayTracingPSO(graphicEngine.get(), resources.rtpsoHandle, rtDirName, "ShadowRaytracing.hlsl");
}

void QFE::FRAMEWORK::EnginePreDraw(WindowsQuickForgeEngineSystems& systems, WindowsEngineResources& resources) {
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
	auto* accelerationStructure = d3d12GraphicEngine->GetRaytracingAccelerationStructure();
	// 全操作禁止だけでなく、登録された操作の一部だけが禁止された場合も黒帯を表示する。
	const bool inputBlocked = QFE::FRAMEWORK::HasBlockedGameInput(sceneManager);
	const float deltaTime = systems.fpsCounter ? systems.fpsCounter->GetDeltaTime() : 0.0f;
	for (const auto sceneId : sceneManager.GetSceneIds()) {
		auto* sceneEntities = sceneManager.GetSceneEntityManager(sceneId);
		if (!sceneEntities) continue;
		sceneEntities->Each<QFE::SCENE::CinematicBarsComponent>([&](uint32_t, QFE::SCENE::CinematicBarsComponent& bars) {
			QFE::FRAMEWORK::UpdateCinematicBars(bars, inputBlocked || bars.gameInputLocked, deltaTime);
		});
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
	if (resources.showCameraRooms && sceneManager.IsSceneVisible(QFE::SCENE::MainSceneId)) {
		// 部屋判定と同じワールド座標の中心と軸に合わせ、親子関係も反映する。
		entityManager.Each<QFE::SCENE::CameraRoomComponent, QFE::SCENE::TransformComponent>(
			[&](uint32_t id, const QFE::SCENE::CameraRoomComponent& room,
				const QFE::SCENE::TransformComponent& transform) {
				auto boxTransform = transform.transform;
				const auto world = QFE::SCENE::GetWorldMatrix(entityManager, id);
				boxTransform.translate = { world.m[3][0], world.m[3][1], world.m[3][2] };
				QFE::FRAMEWORK::ColliderDebugDraw::Box(boxTransform, room.halfExtents, false,
					[&resources](const QFE::MATH::Vector3& start, const QFE::MATH::Vector3& end) {
						resources.debugLines.push_back({ start, end, { 1.0f, 0.75f, 0.1f, 1.0f } });
					});
			});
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
				resources.textureHandleMap, resources.textureGpuIndexMap)) {
				skyBox.renderErrorMessage = "Failed to load cubemap: " + textureName;
				return;
			}
			resources.skyBoxTextureHandle = resources.textureHandleMap.at(textureName);
			resources.skyBoxVisible = true;
			skyBox.renderErrorMessage.clear();
		});

	// 各エンティティのModelRenderComponentを更新
	std::vector<QFE::GRAPHIC::RaytracingInstance> raytracingInstances;
	std::vector<RaytracingVertexAttribute> globalVertexAttributes;
	std::vector<uint32_t> globalTriIndices;
	std::vector<RaytracingInstanceMeta> instanceMetaAligned;
	std::unordered_map<std::string, RaytracingInstanceMeta> staticModelMeta;
	// モデルの処理とアニメーション用 GPU リソースはシーンごとに分離する。
	for (const auto sceneId : sceneManager.GetSceneIds()) {
		if (!sceneManager.IsSceneVisible(sceneId) || !sceneManager.SetCurrentScene(sceneId)) continue;
		auto& sceneEntities = sceneManager.GetCurrentSceneEntityManager();
		auto& modelState = resources.modelScenes[sceneId];
		if (modelState.animatedBlasSceneRevision != sceneManager.GetSceneRevision()) {
			for (const auto& [entityId, handle] : modelState.animatedVertexBuffersByEntity) {
				if (auto* model = sceneEntities.GetComponentPtr<QFE::SCENE::ModelRenderComponent>(entityId)) {
					if (model->animatedVertexResourceHandle == static_cast<uint32_t>(handle)) {
						model->animatedVertexResourceHandle = UINT32_MAX;
						model->animatedBufferModelName.clear();
					}
				}
				resources.retiredAnimatedVertexBuffers.push_back(handle);
			}
			modelState.animatedVertexBuffersByEntity.clear();
			for (const auto& [entityId, blas] : modelState.animatedBlasByEntity) {
				accelerationStructure->RemoveBLAS(blas.handle);
			}
			modelState.animatedBlasByEntity.clear();
			modelState.animatedBlasSceneRevision = sceneManager.GetSceneRevision();
		}
		std::unordered_set<uint32_t> activeAnimatedEntities;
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
				if (resources.vertexBufferMap.find(modelKey) != resources.vertexBufferMap.end()) {
					modelRenderComp.vertexResourceHandle = static_cast<uint32_t>(resources.vertexBufferMap[modelKey]);
				} else {
					if (QFE::FRAMEWORK::LoadModelVertexData(systems, resources.modelDir, modelKey, resources.vertexBufferMap)) {
						modelRenderComp.vertexResourceHandle = static_cast<uint32_t>(resources.vertexBufferMap[modelKey]);
					} else {
						modelRenderComp.renderErrorMessage = "Failed to load vertex buffer for model: " + modelRenderComp.modelName;
						return;
					}
				}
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
							const auto previous = modelState.animatedVertexBuffersByEntity.find(entityId);
							if (previous != modelState.animatedVertexBuffersByEntity.end()) {
								resources.retiredAnimatedVertexBuffers.push_back(previous->second);
								modelState.animatedVertexBuffersByEntity.erase(previous);
							}
							modelRenderComp.animatedVertexResourceHandle = UINT32_MAX;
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
						if (modelRenderComp.animatedVertexResourceHandle == UINT32_MAX) {
							QFE::GRAPHIC::DirectXResourceHandle handle;
							if (!QFE::GRAPHIC::CreateVertexBuffer(graphicEngine.get(), sampledVertices,
								modelRenderComp.modelName + "_animated", handle)) {
								modelRenderComp.renderErrorMessage = "Failed to create animated vertex buffer";
								return;
							}
							modelRenderComp.animatedVertexResourceHandle = static_cast<uint32_t>(handle);
						} else {
							MeshVertexData* mapped =
								d3d12GraphicEngine->GetDirectXResourceContainer()->GetMappedData<MeshVertexData>(
									static_cast<QFE::GRAPHIC::DirectXResourceHandle>(
										modelRenderComp.animatedVertexResourceHandle));
							if (!mapped) {
								modelRenderComp.renderErrorMessage = "Animated vertex buffer is not mapped";
								return;
							}
							std::memcpy(mapped, sampledVertices.data(), sampledVertices.size() * sizeof(MeshVertexData));
						}
						modelRenderComp.vertexResourceHandle = modelRenderComp.animatedVertexResourceHandle;
						modelState.animatedVertexBuffersByEntity[entityId] = static_cast<QFE::GRAPHIC::DirectXResourceHandle>(modelRenderComp.animatedVertexResourceHandle);
						activeAnimatedVertices.insert(entityId);
					}
				}
				if (!animatedGlb) {
					modelRenderComp.animatedBufferModelName.clear();
					modelRenderComp.animatedVertexResourceHandle = UINT32_MAX;
					if (skeleton) {
						skeleton->activeGlbAnimationName.clear();
						skeleton->glbAnimationTime = 0.0;
					}
				}

				// インデックスバッファの更新
				if (resources.indexBufferMap.find(modelKey) != resources.indexBufferMap.end()) {
					modelRenderComp.indexResourceHandle = static_cast<uint32_t>(resources.indexBufferMap[modelKey]);
				} else {
					if (QFE::FRAMEWORK::LoadModelIndexBuffer(systems, resources.modelDir, modelKey, resources.indexBufferMap)) {
						modelRenderComp.indexResourceHandle = static_cast<uint32_t>(resources.indexBufferMap[modelKey]);
					} else {
						modelRenderComp.renderErrorMessage = "Failed to load index buffer for model: " + modelRenderComp.modelName;
						return;
					}
				}

				// テクスチャの更新: White1x1 < モデル内蔵 < 明示指定
				QFE::GRAPHIC::DirectXResourceHandle textureHandle;
				QFE::GRAPHIC::GetWhite1x1TextureHandle(graphicEngine.get(), textureHandle);
				std::string effectiveTextureName;
				const QFE::ASSET::ModelMaterialData* modelMaterial = nullptr;
				{
					if (!modelData.meshes.empty()) {
						modelMaterial = &modelData.meshes[0].material;
						effectiveTextureName = modelMaterial->textureName;
					}
				}
				const bool hasTextureOverride = !modelRenderComp.textureName.empty();
				if (hasTextureOverride) effectiveTextureName = modelRenderComp.textureName;
				if (modelMaterial) {
					materialData->color *= modelMaterial->baseColor;
				}
				if (QFE::FILE::HasExtension(effectiveTextureName, "dds")) { modelRenderComp.renderErrorMessage = "Model textures require a 2D image, not a DDS cubemap."; return; }
				if (!effectiveTextureName.empty()) {
					if (!hasTextureOverride && modelMaterial &&
						!modelMaterial->embeddedTextureData.empty()) {
						if (!resources.textureHandleMap.contains(effectiveTextureName)) {
							const auto& bytes = modelMaterial->embeddedTextureData;
							const auto loaded = d3d12GraphicEngine->GetTextureLoader()->LoadTextureFromMemory(
								effectiveTextureName, bytes.data(), bytes.size());
							if (loaded == QFE::GRAPHIC::DirectXResourceHandle::Invalid) {
								modelRenderComp.renderErrorMessage = "Failed to load embedded texture: " + effectiveTextureName;
								return;
							}
							const auto index = d3d12GraphicEngine->GetDirectXResourceContainer()->GetTextureDescriptorIndex(loaded);
							if (index == UINT32_MAX) { modelRenderComp.renderErrorMessage = "Missing embedded texture descriptor."; return; }
							resources.textureHandleMap[effectiveTextureName] = loaded;
							resources.textureGpuIndexMap[effectiveTextureName] = index;
						}
						textureHandle = resources.textureHandleMap[effectiveTextureName];
					} else {
						if (QFE::FRAMEWORK::LoadTexture(systems, resources.assetDir, effectiveTextureName, resources.textureHandleMap, resources.textureGpuIndexMap)) {
							textureHandle = resources.textureHandleMap[effectiveTextureName];
						} else {
							modelRenderComp.renderErrorMessage = "Failed to load texture: " + effectiveTextureName;
							return;
						}
					}
				}
				modelRenderComp.textureResourceHandle = static_cast<uint32_t>(textureHandle);

				// 頂点変形のあるGLBはエンティティごとに更新可能なBLASを所有する。
				const auto& mesh = modelData.meshes[0];
				const auto& indices = mesh.indices.GetInternalVector();
				const auto& vertices = animatedGlb ? sampledVertices : mesh.vertices.GetInternalVector();
				QFE::GRAPHIC::BLASHandle blasHandle = QFE::GRAPHIC::BLASHandle::Invalid;
				if (animatedGlb) {
					auto existing = modelState.animatedBlasByEntity.find(entityId);
					if (existing != modelState.animatedBlasByEntity.end() && existing->second.modelName != modelKey) {
						accelerationStructure->RemoveBLAS(existing->second.handle);
						modelState.animatedBlasByEntity.erase(existing);
						existing = modelState.animatedBlasByEntity.end();
					}
					if (existing == modelState.animatedBlasByEntity.end()) {
						if (!QFE::GRAPHIC::CreateBLAS(graphicEngine.get(), vertices, indices,
							"animated_entity_" + std::to_string(entityId), blasHandle, true)) {
							modelRenderComp.renderErrorMessage = "Failed to create animated BLAS";
							return;
						}
						modelState.animatedBlasByEntity[entityId] = { modelKey, blasHandle };
					} else {
						blasHandle = existing->second.handle;
						const auto positions = QFE::GRAPHIC::GetModelVertexPositions(vertices.data(), vertices.size());
						if (!accelerationStructure->UpdateBLAS(
							blasHandle,
							d3d12GraphicEngine->GetDirectXCommandManager()->GetCommandList4(
								D3D12_COMMAND_LIST_TYPE_DIRECT),
							positions)) {
							modelRenderComp.renderErrorMessage = "Failed to update animated BLAS";
							return;
						}
					}
					activeAnimatedEntities.insert(entityId);
				} else {
					if (!resources.blasHandleMap.contains(modelKey) &&
						!QFE::FRAMEWORK::LoadModelAndCreateBLAS(systems, resources.modelDir,
							modelKey, resources.blasHandleMap)) {
						modelRenderComp.renderErrorMessage = "Failed to load BLAS for model: " + modelRenderComp.modelName;
						return;
					}
					blasHandle = resources.blasHandleMap.at(modelKey);
				}

				RaytracingInstanceMeta instanceMeta{};
				if (!animatedGlb && staticModelMeta.contains(modelKey)) {
					instanceMeta = staticModelMeta.at(modelKey);
				} else {
					instanceMeta.vertexBase = static_cast<uint32_t>(globalVertexAttributes.size());
					instanceMeta.vertexCount = static_cast<uint32_t>(vertices.size());
					instanceMeta.primitiveBase = static_cast<uint32_t>(globalTriIndices.size() / 3);
					for (const auto& vertex : vertices) {
						RaytracingVertexAttribute attribute{};
						attribute.texcoord = vertex.texcoord;
						attribute.normal = vertex.normal;
						globalVertexAttributes.push_back(attribute);
					}
					globalTriIndices.insert(globalTriIndices.end(), indices.begin(), indices.end());
					if (!animatedGlb) staticModelMeta[modelKey] = instanceMeta;
				}
				instanceMeta.baseColor = materialData->color;
				instanceMeta.uvTransform = materialData->uvTransform;
				instanceMeta.metallic = materialData->metallic;
				instanceMeta.smoothness = materialData->smoothness;
				instanceMeta.padding[0] = shader == nullptr || shader->receiveShadow ? 1.0f : 0.0f;
				const auto textureIndex = resources.textureGpuIndexMap.find(effectiveTextureName);
				instanceMeta.materialIndex = textureIndex != resources.textureGpuIndexMap.end() ? textureIndex->second : resources.textureGpuIndexMap.at("White1x1");
				instanceMetaAligned.push_back(instanceMeta);
				raytracingInstances.push_back({ blasHandle, worldMatrix,
					static_cast<uint8_t>(shader == nullptr || shader->castShadow ? 0x03 : 0x01) });

				// レンダリング可能
				modelRenderComp.canRender = true;
				modelRenderComp.renderErrorMessage = "";
			});


		// コンポーネント削除・Entity削除・静的モデルへの切り替えも含めて回収する。
		for (const auto& [entityId, handle] : CollectUnusedAnimatedBuffers(modelState.animatedVertexBuffersByEntity, activeAnimatedVertices)) {
			if (auto* model = sceneEntities.GetComponentPtr<QFE::SCENE::ModelRenderComponent>(entityId)) {
				if (model->animatedVertexResourceHandle == static_cast<uint32_t>(handle)) {
					model->animatedVertexResourceHandle = UINT32_MAX;
					model->animatedBufferModelName.clear();
				}
			}
			resources.retiredAnimatedVertexBuffers.push_back(handle);
		}


		// シーンから消えたモデルやアニメーションを外したモデルのBLASを解放する。
		for (auto it = modelState.animatedBlasByEntity.begin(); it != modelState.animatedBlasByEntity.end();) {
			if (!activeAnimatedEntities.contains(it->first)) {
				accelerationStructure->RemoveBLAS(it->second.handle);
				it = modelState.animatedBlasByEntity.erase(it);
			} else {
				++it;
			}
		}

	}
	sceneManager.SetCurrentScene(QFE::SCENE::MainSceneId);

	// 表示対象ごとに独立した EntityManager からスプライトを準備する。
	for (const auto sceneId : sceneManager.GetSceneIds()) {
		if (!sceneManager.IsSceneVisible(sceneId)) continue;
		PrepareSceneSprites(systems, resources, *sceneManager.GetSceneEntityManager(sceneId), d3d12GraphicEngine);
	}

	// BLASインスタンスと同じ順序で属性、インデックス、マテリアルをアップロードする。
	size_t vertexAttributeBytes = globalVertexAttributes.size() * sizeof(RaytracingVertexAttribute);
	size_t triBytes = globalTriIndices.size() * sizeof(uint32_t);
	size_t metaBytes = instanceMetaAligned.size() * sizeof(RaytracingInstanceMeta);

	// 空シーンではSRV用バッファが作られないため、このフレームのDXR描画を省略する。
	resources.hasRayTracingGeometry = !raytracingInstances.empty() &&
		!globalVertexAttributes.empty() && !globalTriIndices.empty() &&
		instanceMetaAligned.size() == raytracingInstances.size();
	if (resources.hasRayTracingGeometry) {
		if (!QFE::GRAPHIC::EnsureBufferCapacityAndUpload(
			graphicEngine.get(), resources.globalUVHandle, globalVertexAttributes.data(),
			vertexAttributeBytes, sizeof(RaytracingVertexAttribute), "GlobalVertexAttributes")) {
			assert(false && "Failed to ensure/upload GlobalVertexAttributes");
			resources.hasRayTracingGeometry = false;
		}
		if (!QFE::GRAPHIC::EnsureBufferCapacityAndUpload(graphicEngine.get(), resources.globalTriHandle, globalTriIndices.data(), triBytes, sizeof(uint32_t) * 3, "GlobalTriIndices")) {
			assert(false && "Failed to ensure/upload GlobalTriIndices");
			resources.hasRayTracingGeometry = false;
		}
		if (!QFE::GRAPHIC::EnsureBufferCapacityAndUpload(graphicEngine.get(), resources.instanceMetaHandle, instanceMetaAligned.data(), metaBytes, sizeof(RaytracingInstanceMeta), "InstanceMeta")) {
			assert(false && "Failed to ensure/upload InstanceMeta");
			resources.hasRayTracingGeometry = false;
		}

		if (resources.hasRayTracingGeometry) {
			QFE::GRAPHIC::UpdateBLASInstanceBuffer(graphicEngine.get(), raytracingInstances);
		}
	}

	QFE::FRAMEWORK::PreDrawGraphicEngine(graphicEngine.get());
}

void QFE::FRAMEWORK::EnginePostDraw(WindowsQuickForgeEngineSystems& systems, WindowsEngineResources& resources) {
	auto& graphicEngine = systems.graphicEngine;
	auto* d3d12GraphicEngine =
		dynamic_cast<QFE::GRAPHIC::D3D12GraphicEngine*>(graphicEngine.get());
	if (d3d12GraphicEngine == nullptr) {
		return;
	}
	QFE::SCENE::SceneManager& sceneManager = *systems.sceneManager;
	const DeathScreenView deathScreen = FindDeathScreen(sceneManager);
	const bool deathScreenActive = deathScreen.active;
	// 更新を止めたシーンは GPU 上の粒子状態も進めない。
	for (const auto sceneId : sceneManager.GetSceneIds()) {
		if (!deathScreenActive && !resources.gamePaused && sceneManager.IsSceneUpdating(sceneId) && sceneManager.SetCurrentScene(sceneId)) UpdateParticleEmitters(systems, resources);
	}
	sceneManager.SetCurrentScene(QFE::SCENE::MainSceneId);

	for (const auto sceneId : sceneManager.GetSceneIds()) {
		if (!sceneManager.IsSceneVisible(sceneId) || !sceneManager.SetCurrentScene(sceneId)) continue;
		QFE::FRAMEWORK::DrawSceneModels(
			sceneManager, graphicEngine.get(), resources.psoHandle, resources.viewportHandle,
			resources.scissorRectHandle, resources.renderTargets, resources.rootParameterTypes);
	}
	sceneManager.SetCurrentScene(QFE::SCENE::MainSceneId);

	if (resources.hasRayTracingGeometry) {
		std::vector<QFE::GRAPHIC::DirectXResourceHandle> rayTracingRootResources(4);
		for (std::size_t i = 0; i < 4; ++i) {
			QFE::GRAPHIC::GetRenderResourceHandle(graphicEngine.get(), resources.renderTargets[i], rayTracingRootResources[i]);
		}

		// カメラの位置をGPUに送るための定数バッファを作成
		QFE::GRAPHIC::DirectXResourceHandle cameraBufferHandle;
		cameraBufferHandle = d3d12GraphicEngine->GetDirectXResourceAllocator()
			->AllocateConstantBuffer<CameraForGPU>("CameraBuffer");
		CameraForGPU* cameraPos =
			d3d12GraphicEngine->GetConstantBufferData<CameraForGPU>(cameraBufferHandle);
		if(cameraPos == nullptr) {
			assert(false && "Failed to get CameraForGPU constant buffer data.");
			return;
		}
		cameraPos->cameraPosition = resources.cameraPosition;
		cameraPos->inverseViewProjection = resources.viewProj.Inverse();
		cameraPos->padding = deathScreenActive ? 2.0f : (resources.skyBoxVisible ? 1.0f : 0.0f);

		std::vector<std::pair<std::pair<uint64_t, uint32_t>, DirectionalLightGpu>> lights;
		// 同じ ID のライトもシーン別に並べ、表示中のシーンから集める。
		for (const auto sceneId : sceneManager.GetSceneIds()) {
			if (!sceneManager.IsSceneVisible(sceneId)) continue;
			sceneManager.GetSceneEntityManager(sceneId)->Each<QFE::SCENE::DirectionalLightComponent>(
				[&](uint32_t entityId, QFE::SCENE::DirectionalLightComponent& light) {
					const auto direction = QFE::SCENE::DirectionalLightComponent::NormalizeDirection(light.direction);
					lights.push_back({ { sceneId, entityId }, { { direction.x, direction.y, direction.z,
						(std::max)(0.0f, light.intensity) } } });
				});
		}
		std::sort(lights.begin(), lights.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
		const bool lightCapacityExceeded = lights.size() > resources.config.directionalLightMaxNum;
		if (lightCapacityExceeded && !resources.directionalLightCapacityWarning) {
			QFE::DebugLog("Directional light capacity exceeded; additional lights are ignored.", QFE::LogLevel::Warning);
		}
		resources.directionalLightCapacityWarning = lightCapacityExceeded;
		const uint32_t lightCount = static_cast<uint32_t>((std::min)(lights.size(),
			static_cast<size_t>(resources.config.directionalLightMaxNum)));
		const auto lightBufferHandle = d3d12GraphicEngine->GetDirectXResourceAllocator()
			->AllocateConstantBuffer<DirectionalLightConstants>("DirectionalLightBuffer");
		auto* lightBuffer = d3d12GraphicEngine->GetConstantBufferData<DirectionalLightConstants>(lightBufferHandle);
		const auto lightDataHandle = d3d12GraphicEngine->GetDirectXResourceAllocator()
			->AllocateStructuredBuffer<DirectionalLightGpu>(resources.config.directionalLightMaxNum, "DirectionalLights");
		auto* lightData = d3d12GraphicEngine->GetDirectXResourceContainer()->GetMappedData<DirectionalLightGpu>(lightDataHandle);
		if (lightBuffer == nullptr || lightData == nullptr) {
			assert(false && "Failed to get directional light constant buffer data.");
			return;
		}
		lightBuffer->count = lightCount;
		for (uint32_t i = 0; i < lightCount; ++i) lightData[i] = lights[i].second;

		QFE::GRAPHIC::DirectXResourceHandle textureFirstResourceHandle;
		QFE::GRAPHIC::GetBlackCubeMapTextureHandle(graphicEngine.get(), textureFirstResourceHandle);

		if (QFE::GRAPHIC::DispatchShadowSpecularRayTracingPSO(
			graphicEngine.get(), resources.rtpsoHandle, resources.uavBufferHandle,
			cameraBufferHandle, lightBufferHandle, lightDataHandle, resources.globalTriHandle, resources.globalUVHandle,
			resources.instanceMetaHandle, textureFirstResourceHandle, resources.skyBoxTextureHandle,
			rayTracingRootResources)) {
			// 死亡演出の赤と黒を保ち、通常時はスプライトやGUIを重ねる前に3D映像を合成する。
			auto sceneColor = resources.uavBufferHandle;
			if (!deathScreenActive) {
				sceneColor = resources.scenePostProcess.Apply(*graphicEngine, resources.config.postProcess,
					sceneColor, rayTracingRootResources[0], resources.cameraPosition);
			}
			QFE::GRAPHIC::CopySceneColorToRenderTarget(graphicEngine.get(), sceneColor, resources.finalRenderTargetHandle);
		}
	}

	// 表示を止めたシーンはその粒子を描かない。
	for (const auto sceneId : sceneManager.GetSceneIds()) {
		if (!deathScreenActive && sceneManager.IsSceneVisible(sceneId) && sceneManager.SetCurrentScene(sceneId)) DrawParticleEmitters(systems, resources);
	}
	sceneManager.SetCurrentScene(QFE::SCENE::MainSceneId);

	const QFE::GRAPHIC::PSOHandle spritePsoHandle =
		resources.finalRenderTargetHandle == QFE::GRAPHIC::RenderTargetHandle::SwapChain
		? resources.spriteSrgbPsoHandle
		: resources.spriteUnormPsoHandle;
	// メインを先に描き、読み込み順にサブシーンを重ねる。
	for (const auto sceneId : sceneManager.GetSceneIds()) {
		if (deathScreenActive || !sceneManager.IsSceneVisible(sceneId) || !sceneManager.SetCurrentScene(sceneId)) continue;
		QFE::FRAMEWORK::DrawSceneSprites(
			sceneManager, graphicEngine.get(), spritePsoHandle,
			resources.viewportHandle, resources.scissorRectHandle,
			resources.spriteVertexBufferHandle, resources.finalRenderTargetHandle);
	}
	sceneManager.SetCurrentScene(QFE::SCENE::MainSceneId);
	// 黒帯はゲームの映像として、既存の DirectX スプライト描画で全シーンの上に重ねる。
	for (const auto sceneId : sceneManager.GetSceneIds()) {
		if (deathScreenActive || !sceneManager.IsSceneVisible(sceneId)) continue;
		auto* sceneEntities = sceneManager.GetSceneEntityManager(sceneId);
		if (!sceneEntities) continue;
		sceneEntities->Each<QFE::SCENE::CinematicBarsComponent>([&](uint32_t, QFE::SCENE::CinematicBarsComponent& bars) {
			const float height = static_cast<float>(resources.windowHeight) * QFE::FRAMEWORK::GetCinematicBarHeightRatio(bars);
			const float width = static_cast<float>(resources.windowWidth);
			DrawScreenRectangle(systems, resources, spritePsoHandle, 0.0f, 0.0f, width, height, { 0.0f, 0.0f, 0.0f, 1.0f });
			DrawScreenRectangle(systems, resources, spritePsoHandle, 0.0f,
				static_cast<float>(resources.windowHeight) - height, width, height, { 0.0f, 0.0f, 0.0f, 1.0f });
		});
	}
	if (!deathScreenActive && resources.finalRenderTargetHandle == QFE::GRAPHIC::RenderTargetHandle::SwapChain) {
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
		DrawScreenRectangle(systems, resources, spritePsoHandle, 0.0f, 0.0f,
			static_cast<float>(resources.windowWidth), static_cast<float>(resources.windowHeight),
			{ 0.0f, 0.0f, 0.0f, deathScreen.fade });
	}
	if (!deathScreenActive && sceneFadeAlpha > 0.0f) {
		// フェードもゲーム画面の演出なので ImGui ではなくスプライトで描画する。
		DrawScreenRectangle(systems, resources, spritePsoHandle, 0.0f, 0.0f,
			static_cast<float>(resources.windowWidth), static_cast<float>(resources.windowHeight),
			{ 0.0f, 0.0f, 0.0f, sceneFadeAlpha });
	}

	// Editorの最終映像はImGuiからSRVとして読むため、スプライト描画後に読み取り状態へ戻す。
	if (resources.finalRenderTargetHandle != QFE::GRAPHIC::RenderTargetHandle::SwapChain) {
		QFE::GRAPHIC::DirectXResourceHandle finalRenderTargetResourceHandle;
		if (QFE::GRAPHIC::GetRenderResourceHandle(
			graphicEngine.get(), resources.finalRenderTargetHandle, finalRenderTargetResourceHandle)) {
			QFE::GRAPHIC::TransitionResourceToState(
				graphicEngine.get(), finalRenderTargetResourceHandle,
				D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
		}
	}

	QFE::FRAMEWORK::SetSwapChainRenderTarget(*graphicEngine);
}

bool QFE::FRAMEWORK::LoadModelVertexData(
	WindowsQuickForgeEngineSystems& systems, 
	const std::string& modelDir, const std::string& modelName,
	std::unordered_map<std::string, QFE::GRAPHIC::DirectXResourceHandle>& vertexBuffers) {

	std::string error;
	const auto asset = systems.modelLoader->LoadModel(modelName, modelDir, error);
	if (asset && asset->data) {
		bool result = QFE::GRAPHIC::CreateVertexBuffer(
			systems.graphicEngine.get(),
			asset->data->meshes[0].vertices.GetInternalVector(),
			modelName, vertexBuffers[modelName]);
		return result;
	}
	return false;
}

bool QFE::FRAMEWORK::LoadModelIndexBuffer(
	WindowsQuickForgeEngineSystems& systems, 
	const std::string& modelDir, const std::string& modelName,
	std::unordered_map<std::string, QFE::GRAPHIC::DirectXResourceHandle>& indexBuffers) {

	std::string error;
	const auto asset = systems.modelLoader->LoadModel(modelName, modelDir, error);
	if (asset && asset->data) {
		bool result = QFE::GRAPHIC::CreateIndexBuffer(
			systems.graphicEngine.get(),
			asset->data->meshes[0].indices.GetInternalVector(),
			modelName, indexBuffers[modelName]);
		return result;
	}
	return false;
}

bool QFE::FRAMEWORK::LoadModelAndCreateBLAS(
	WindowsQuickForgeEngineSystems& systems, 
	const std::string& modelDir, const std::string& modelName,
	std::unordered_map<std::string, QFE::GRAPHIC::BLASHandle>& blasHandles) {

	std::string error;
	const auto asset = systems.modelLoader->LoadModel(modelName, modelDir, error);
	if (asset && asset->data) {
		bool result = QFE::GRAPHIC::CreateBLAS(
			systems.graphicEngine.get(), asset->data->meshes[0].vertices.GetInternalVector(),
			asset->data->meshes[0].indices.GetInternalVector(),
			modelName, blasHandles[modelName]);
		return result;
	}
	return false;
}

bool QFE::FRAMEWORK::LoadTexture(
	WindowsQuickForgeEngineSystems& systems, 
	const std::string& textureDir, const std::string& textureName, 
	std::map<std::string, QFE::GRAPHIC::DirectXResourceHandle>& textureHandles,
	std::map<std::string, uint32_t>& textureGpuIndexMap) {
	
	// すでに読み込まれている場合はスキップ
	if (textureHandles.find(textureName) != textureHandles.end()) {	
		return true;
	}

	const std::filesystem::path requested(std::u8string(reinterpret_cast<const char8_t*>(textureName.data()), textureName.size()));
	std::error_code pathError;
	std::string texturePath = std::filesystem::is_regular_file(requested, pathError) && !pathError
		? textureName : textureDir + textureName;
	QFE::GRAPHIC::DirectXResourceHandle textureHandle;
	bool result = QFE::GRAPHIC::LoadTextureFromFile(systems.graphicEngine.get(), texturePath, textureHandle);
	if (result) {
		auto* graphics = dynamic_cast<QFE::GRAPHIC::D3D12GraphicEngine*>(systems.graphicEngine.get());
		if (!graphics || !graphics->GetDirectXResourceContainer()) return false;
		const auto index = graphics->GetDirectXResourceContainer()->GetTextureDescriptorIndex(textureHandle);
		if (index == UINT32_MAX) return false;
		textureHandles[textureName] = textureHandle;
		textureGpuIndexMap[textureName] = index;
	}
	return result;
}
