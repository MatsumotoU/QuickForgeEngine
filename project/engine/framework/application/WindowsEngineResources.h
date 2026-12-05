#pragma once
#include <array>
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
#include "framework/graphic/GraphicEngineCoreFramework.h"
#include "framework/graphic/SceneLighting.h"
#include "framework/graphic/MsdfTextRenderer.h"
#include "framework/gui/GuiCoreFramework.h"
#include "framework/input/InputFrameWork.h"
#include "components/CollisionGroupSettings.h"

namespace QFE::ASSET { struct ModelAsset; }

namespace QFE::FRAMEWORK {
	/// @brief Windows版QuickForgeEngineのアプリケーションに必要なリソースを管理するクラス
	class WindowsEngineResources {
	public:
		EngineConfig config;
		void ApplyConfig(bool editor) {
			windowName = editor ? config.editorWindowName : config.runtimeWindowName;
			// 編集中はムービーの自動再生待ちでもシーン全体を確認できるようにする。
			showCinematicBars = !editor;
			windowWidth = config.windowWidth; windowHeight = config.windowHeight;
			assetDir = config.assetDir; modelDir = config.modelDir;
			psDirName = config.psDirName; vsDirName = config.vsDirName;
			csDirName = config.csDirName;
		}
		std::string windowName = "mainWindow";
		uint32_t windowWidth = 1280;
		uint32_t windowHeight = 720;

		std::string assetDir = "resources/";
		std::string modelDir = "resources/";
		std::string psDirName = "engine/resources/shaders/ps/";
		std::string vsDirName = "engine/resources/shaders/vs/";
		std::string csDirName = "engine/resources/shaders/cs/";
		QFE::GRAPHIC::DirectXResourceHandle skyBoxTextureHandle = QFE::GRAPHIC::DirectXResourceHandle::Invalid;
		bool skyBoxVisible = false;

		QFE::MATH::EulerTransform cameraTransform;
		QFE::MATH::Vector3 cameraPosition{ 0.0f, 0.0f, 0.0f };

		// アプリからの描画要求は、このエンジンのフレーム内で消費する。
		ModelDrawQueue modelDrawQueue;
		ScreenDrawQueue screenDrawQueue;

		// 同名のアセットが再読み込みされた場合だけ、登録済みメッシュを差し替える。
		std::unordered_map<std::string, std::weak_ptr<const QFE::ASSET::ModelAsset>> meshSources;
		struct ModelSceneRuntime {
			// シーンを読み替えたとき、古いアニメーションのメッシュを回収する。
			std::unordered_map<uint32_t, QFE::GRAPHIC::MeshHandle> animatedMeshesByEntity;
			uint64_t animatedVertexSceneRevision = UINT64_MAX;
		};
		// アニメーション用 GPU リソースの所有者をシーン別に保つ。
		std::unordered_map<uint64_t, ModelSceneRuntime> modelScenes;

		// 読み込み済みのテクスチャはフレームワークの型で共有する。
		std::map<std::string, TextureHandle> textureHandleMap;

		QFE::GRAPHIC::ViewPortHandle viewportHandle;
		QFE::GRAPHIC::ScissorRectHandle scissorRectHandle;

		// G-bufferからシーン色を作る処理と、シーン色を加工する処理を順に実行する。
		SceneLighting sceneLighting;
		// 設定が有効なときだけ、この合成パスのGPUリソースを準備する。
		ScenePostProcess scenePostProcess;

		std::vector<QFE::GRAPHIC::RenderTargetHandle> renderTargets;

		// アプリは初期化済みのモデル用シェーダーペアと PSO の ID を使う。
		ShaderPairHandle modelShaderPair = ShaderPairHandle::Invalid;
		std::array<PSOHandle, 3> modelPSOs{ PSOHandle::Invalid, PSOHandle::Invalid, PSOHandle::Invalid };

		QFE::GRAPHIC::ShaderPairHandle spriteShaderPairHandle = QFE::GRAPHIC::ShaderPairHandle::Invalid;
		QFE::GRAPHIC::PSOHandle spriteUnormPsoHandle = QFE::GRAPHIC::PSOHandle::Invalid;
		QFE::GRAPHIC::PSOHandle spriteSrgbPsoHandle = QFE::GRAPHIC::PSOHandle::Invalid;
		QFE::GRAPHIC::DirectXResourceHandle spriteVertexBufferHandle = QFE::GRAPHIC::DirectXResourceHandle::Invalid;
		// フォントはシーンを切り替えても同じ GPU リソースを再利用する。
		MsdfTextRenderer textRenderer;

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

		// アプリはフレームワークの描画先 ID を指定する。
		RenderTargetHandle finalRenderTargetHandle = RenderTargetHandle::SwapChain;

		QFE::MATH::Matrix4x4 viewProj = QFE::MATH::Matrix4x4::MakeIdentity4x4();
		bool showCinematicBars = true;
		bool showColliders = true;
		// 編集時に表示する補助線は種類ごとに切り替える。
		bool showRoomBounds = true;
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
