#pragma once
#include <string>
#include <memory>
#include <cstdint>
#include <map>
#include <unordered_map>
#include <vector>

#include "math/MathInclude.h"
#include "graphics/dx12/GraphicEngineHandleTypes.h"
#include "graphics/dx12/pipeline/pso/PipelineDescTypes.h"
#include <d3d12.h>
#include "EngineConfig.h"
#include "framework/gui/GuiCoreFramework.h"
#include "framework/input/InputFrameWork.h"
#include "components/CollisionGroupSettings.h"

namespace QFE::FRAMEWORK {
	/// @brief Windows版QuickForgeEngineのアプリケーションに必要なリソースを管理するクラス
	class WindowsEngineResources {
	public:
		EngineConfig config;
		void ApplyConfig(bool editor) {
			windowName = editor ? config.editorWindowName : config.runtimeWindowName;
			windowWidth = config.windowWidth; windowHeight = config.windowHeight;
			assetDir = config.assetDir; modelDir = config.modelDir;
			psDirName = config.psDirName; vsDirName = config.vsDirName;
			csDirName = config.csDirName; rtDirName = config.rtDirName;
		}
		std::string windowName = "mainWindow";
		uint32_t windowWidth = 1280;
		uint32_t windowHeight = 720;

		std::string assetDir = "resources/";
		std::string modelDir = "resources/";
		std::string psDirName = "engine/resources/shaders/ps/";
		std::string vsDirName = "engine/resources/shaders/vs/";
		std::string csDirName = "engine/resources/shaders/cs/";
		std::string rtDirName = "engine/resources/shaders/rt/";

		QFE::GRAPHIC::DirectXResourceHandle globalUVHandle = QFE::GRAPHIC::DirectXResourceHandle::Invalid;
		QFE::GRAPHIC::DirectXResourceHandle globalTriHandle = QFE::GRAPHIC::DirectXResourceHandle::Invalid;
		QFE::GRAPHIC::DirectXResourceHandle instanceMetaHandle = QFE::GRAPHIC::DirectXResourceHandle::Invalid;
		bool hasRayTracingGeometry = false;
		QFE::GRAPHIC::DirectXResourceHandle skyBoxTextureHandle = QFE::GRAPHIC::DirectXResourceHandle::Invalid;
		bool skyBoxVisible = false;

		QFE::MATH::EulerTransform cameraTransform;
		QFE::MATH::Vector3 cameraPosition{ 0.0f, 0.0f, 0.0f };

		std::unordered_map<std::string, QFE::GRAPHIC::DirectXResourceHandle> vertexBufferMap;
		std::unordered_map<std::string, QFE::GRAPHIC::DirectXResourceHandle> indexBufferMap;
		std::unordered_map<std::string, QFE::GRAPHIC::BLASHandle> blasHandleMap;
		struct AnimatedBLAS {
			std::string modelName;
			QFE::GRAPHIC::BLASHandle handle = QFE::GRAPHIC::BLASHandle::Invalid;
		};
		struct ModelSceneRuntime {
			std::unordered_map<uint32_t, AnimatedBLAS> animatedBlasByEntity;
			std::unordered_map<uint32_t, QFE::GRAPHIC::DirectXResourceHandle> animatedVertexBuffersByEntity;
			uint64_t animatedBlasSceneRevision = UINT64_MAX;
		};
		// アニメーション用 GPU リソースの所有者をシーン別に保つ。
		std::unordered_map<uint64_t, ModelSceneRuntime> modelScenes;
		std::vector<QFE::GRAPHIC::DirectXResourceHandle> retiredAnimatedVertexBuffers;

		std::map<std::string, QFE::GRAPHIC::DirectXResourceHandle> textureHandleMap;
		std::map<std::string, uint32_t> textureGpuIndexMap; // テクスチャ名 -> GPU側のインデックスマップ

		QFE::GRAPHIC::ViewPortHandle viewportHandle;
		QFE::GRAPHIC::ScissorRectHandle scissorRectHandle;

		QFE::GRAPHIC::DirectXResourceHandle uavBufferHandle;
		QFE::GRAPHIC::RTPSOHandle rtpsoHandle;
		// 設定が有効なときだけ、この合成パスのGPUリソースを準備する。
		ScenePostProcess scenePostProcess;

		std::vector<QFE::GRAPHIC::RenderTargetHandle> renderTargets;

		QFE::GRAPHIC::ShaderPairHandle shaderPairHandle;
		QFE::GRAPHIC::PSOHandle psoHandle;
		std::vector<D3D12_ROOT_PARAMETER_TYPE> rootParameterTypes;

		QFE::GRAPHIC::ShaderPairHandle spriteShaderPairHandle = QFE::GRAPHIC::ShaderPairHandle::Invalid;
		QFE::GRAPHIC::PSOHandle spriteUnormPsoHandle = QFE::GRAPHIC::PSOHandle::Invalid;
		QFE::GRAPHIC::PSOHandle spriteSrgbPsoHandle = QFE::GRAPHIC::PSOHandle::Invalid;
		QFE::GRAPHIC::DirectXResourceHandle spriteVertexBufferHandle = QFE::GRAPHIC::DirectXResourceHandle::Invalid;

		QFE::GRAPHIC::ShaderPairHandle particleShaderPairHandle = QFE::GRAPHIC::ShaderPairHandle::Invalid;
		QFE::GRAPHIC::PSOHandle particleUnormPsoHandle = QFE::GRAPHIC::PSOHandle::Invalid;
		QFE::GRAPHIC::PSOHandle particleSrgbPsoHandle = QFE::GRAPHIC::PSOHandle::Invalid;
		QFE::GRAPHIC::ComputePSOHandle particleComputePsoHandle = QFE::GRAPHIC::ComputePSOHandle::Invalid;
		bool directionalLightCapacityWarning = false;
		struct ParticleEmitterRuntime {
			uint32_t particleOffset = 0;
			uint32_t allocatedCapacity = 0;
			uint32_t particleCount = 0;
			uint32_t nextSpawnIndex = 0;
			uint32_t lastRandomSeed = 0;
			float emissionRemainder = 0.0f;
			float elapsedTime = 0.0f;
			bool needsReset = true;
		};
		// 同じ Entity ID が別シーンに存在しても、GPU バッファと再生状態を共有しない。
		struct ParticleSceneRuntime {
			QFE::GRAPHIC::DirectXResourceHandle particleBufferHandle = QFE::GRAPHIC::DirectXResourceHandle::Invalid;
			uint32_t particleBufferCapacity = 0;
			bool particleCapacityWarning = false;
			std::unordered_map<uint32_t, ParticleEmitterRuntime> particleEmitters;
			uint64_t particleEmitterSceneRevision = UINT64_MAX;
		};
		std::unordered_map<uint64_t, ParticleSceneRuntime> particleScenes;

		QFE::GRAPHIC::RenderTargetHandle finalRenderTargetHandle = QFE::GRAPHIC::RenderTargetHandle::SwapChain;

		QFE::MATH::Matrix4x4 viewProj = QFE::MATH::Matrix4x4::MakeIdentity4x4();
		bool showColliders = true;
		// 編集時に表示する補助線は種類ごとに切り替える。
		bool showCameraRooms = true;
		bool showSplinePaths = true;
		// 3D で作った補助線を各ビューの ImGui 描画へ渡す。毎フレーム作り直す。
		std::vector<DebugLine> debugLines;
		std::vector<GameInputAction> inputActions = DefaultGameInputActions();
		QFE::SCENE::CollisionGroupSettings collisionGroups;
		// メニュー中はフレームと描画を維持しつつ、ゲーム時間の更新だけを止める。
		bool gamePaused = false;
		bool pauseReturningTitle = false;
		bool quitRequested = false;
	};
}
