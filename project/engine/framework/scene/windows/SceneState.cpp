#include "framework/scene/SceneState.h"

#include "components/SceneChangeComponent.h"
#include "components/SceneSpawnComponent.h"
#include "components/SceneEntitySpawnerComponent.h"
#include "components/TransformHierarchy.h"
#include "core/logger/MyDebugLog.h"
#include "components/SceneControlComponent.h"
#include "framework/scene/SceneCoreFramework.h"
#include "ecs/entity/EntityManager.h"
#include "scene/SceneManager.h"

#include "assetfactory/game-data/GameProjectPaths.h"
#include <filesystem>
#include <algorithm>
#include <cctype>
#include <string>
#include <utility>
#include <vector>
#include <unordered_set>
#include <cmath>

// 便利関数
namespace {
	// 行列を既存の EulerTransform に戻せるときはワールド座標に焼き込み、
	// ローカル座標を直接参照する既存のゲーム処理でも出現位置を一致させる。
	bool TryDecomposeSpawnTransform(const QFE::MATH::Matrix4x4& matrix, QFE::MATH::EulerTransform& result) {
		using namespace QFE::MATH;
		float scale[3]{};
		float r[3][3]{};
		for (int i = 0; i < 3; ++i) {
			scale[i] = std::sqrt(matrix.m[i][0]*matrix.m[i][0] + matrix.m[i][1]*matrix.m[i][1] + matrix.m[i][2]*matrix.m[i][2]);
			if (!std::isfinite(scale[i]) || scale[i] < 1.0e-6f) return false;
			for (int j = 0; j < 3; ++j) r[i][j] = matrix.m[i][j] / scale[i];
		}
		const float determinant = r[0][0]*(r[1][1]*r[2][2]-r[1][2]*r[2][1]) - r[0][1]*(r[1][0]*r[2][2]-r[1][2]*r[2][0]) + r[0][2]*(r[1][0]*r[2][1]-r[1][1]*r[2][0]);
		if (determinant < 0.0f) { scale[0] = -scale[0]; for (int j = 0; j < 3; ++j) r[0][j] = -r[0][j]; }
		result.scale = {scale[0], scale[1], scale[2]};
		result.translate = {matrix.m[3][0], matrix.m[3][1], matrix.m[3][2]};
		result.rotate.y = std::asin(std::clamp(-r[0][2], -1.0f, 1.0f));
		if (std::abs(std::cos(result.rotate.y)) > 1.0e-5f) {
			result.rotate.x = std::atan2(r[1][2], r[2][2]);
			result.rotate.z = std::atan2(r[0][1], r[0][0]);
		} else {
			result.rotate.x = std::atan2(-r[2][1], r[1][1]);
			result.rotate.z = 0.0f;
		}
		// 非一様な拡縮と回転の組み合わせで発生するせん断は EulerTransform では表せない。
		const auto rebuilt = Matrix4x4::MakeAffineMatrix(result);
		for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j)
			if (std::abs(matrix.m[i][j] - rebuilt.m[i][j]) > 1.0e-4f * (1.0f + std::abs(matrix.m[i][j]))) return false;
		return true;
	}
	std::filesystem::path FindSceneFile(
		const std::string& sceneName,
		const std::string& currentScenePath) {
		if (sceneName.empty()) return {};

		// シーン名と現在のパスはいずれも UTF-8 で保持する。
		const std::filesystem::path scenePath(std::u8string(
			reinterpret_cast<const char8_t*>(sceneName.data()), sceneName.size()));
		std::vector<std::filesystem::path> candidates;
		const auto addCandidates = [&candidates](const std::filesystem::path& path) {
			candidates.push_back(path);
			if (path.extension().empty()) {
				std::filesystem::path scenePath = path;
				scenePath += ".scene";
				candidates.push_back(std::move(scenePath));
				std::filesystem::path jsonPath = path;
				jsonPath += ".json";
				candidates.push_back(std::move(jsonPath));
			}
		};

		if (scenePath.is_absolute() || QFE::PROJECT::Root().empty()) addCandidates(scenePath);
		if (scenePath.is_relative()) {
			if (!QFE::PROJECT::Root().empty() && !scenePath.empty() && *scenePath.begin() == "resources") addCandidates(QFE::PROJECT::Resolve(scenePath));
			if (!currentScenePath.empty()) {
				addCandidates(std::filesystem::path(std::u8string(
					reinterpret_cast<const char8_t*>(currentScenePath.data()), currentScenePath.size())).parent_path() / scenePath);
			}
			addCandidates(QFE::PROJECT::Assets() / (QFE::PROJECT::Root().empty() ? "scene" : "scenes") / scenePath);
		}

		for (const std::filesystem::path& candidate : candidates) {
			std::error_code error;
			if (!QFE::PROJECT::Root().empty() &&
				!QFE::PROJECT::IsWithin(candidate, QFE::PROJECT::Assets() / "scenes")) continue;
			if (std::filesystem::is_regular_file(candidate, error)) return candidate;
		}
		return {};
	}
}

namespace QFE::FRAMEWORK {
	void UpdateSceneEntitySpawners(SCENE::SceneManager& sceneManager) {
		auto& entities = sceneManager.GetCurrentSceneEntityManager();
		struct Pending { uint32_t id; std::vector<std::filesystem::path> ancestors; };
		std::vector<Pending> pending;
		entities.Each<SCENE::SceneEntitySpawnerComponent>([&](uint32_t id, auto& spawner) {
			if (spawner.enabled && !spawner.attempted) pending.push_back({ id, {} });
		});
		// 展開先にもスポナーがあれば同じ読み込み時に処理する。循環は祖先のパスで検出する。
		for (size_t index = 0; index < pending.size(); ++index) {
			const auto request = pending[index];
			auto* spawner = entities.GetComponentPtr<SCENE::SceneEntitySpawnerComponent>(request.id);
			if (!spawner || !spawner->enabled || spawner->attempted) continue;
			spawner->attempted = true;
			const auto asset = spawner->entityAsset;
			const std::filesystem::path relative(std::u8string(reinterpret_cast<const char8_t*>(asset.data()), asset.size()));
			const auto root = PROJECT::Assets();
			const auto path = (root / relative).lexically_normal();
			std::error_code error;
			if (relative.empty() || relative.is_absolute() || relative.has_root_name() || relative.extension() != ".entity" ||
				!PROJECT::IsWithin(path, root) || !std::filesystem::is_regular_file(path, error) || error ||
				std::find(request.ancestors.begin(), request.ancestors.end(), path) != request.ancestors.end() ||
				request.ancestors.size() >= 32 || pending.size() > 4096) {
				QFE_LOG("Invalid, missing, or recursive entity spawner asset: " + asset, QFE::LogLevel::Error);
				continue;
			}
			const auto before = entities.GetActiveEntityIds();
			const std::unordered_set<uint32_t> old(before.begin(), before.end());
			const auto utf8 = path.u8string();
			if (sceneManager.LoadEntityOnCurrentSceneFromJsonObject(std::string(reinterpret_cast<const char*>(utf8.data()), utf8.size())) == UINT32_MAX) {
				QFE_LOG("Failed to load entity spawner asset: " + asset, QFE::LogLevel::Error);
				continue;
			}
			std::vector<uint32_t> added;
			std::unordered_set<std::string> addedUuids;
			for (const auto id : entities.GetActiveEntityIds()) if (!old.contains(id)) {
				added.push_back(id);
				if (const auto* info = entities.GetComponentPtr<SCENE::ObjectInfoComponent>(id)) addedUuids.insert(info->uuid);
			}
			const auto spawnWorld = SCENE::GetWorldMatrix(entities, request.id);
			// 元の描画・動作は取り除き、スポナー自体が二重に動かないようにする。
			if (!entities.HasComponent<SCENE::ObjectInfoComponent>(request.id)) entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(request.id);
			for (const auto& type : entities.GetComponentTypeNames(request.id)) {
				if (type != "ObjectInfoComponent" && type != "TransformComponent" && type != "ParentComponent") entities.RemoveComponent(request.id, type.c_str());
			}
			auto ancestors = request.ancestors;
			ancestors.push_back(path);
			for (const auto id : added) {
				const auto* parent = entities.GetComponentPtr<SCENE::ParentComponent>(id);
				if (!parent || !addedUuids.contains(parent->parent.uuid)) {
					auto* transform = entities.GetComponentPtr<SCENE::TransformComponent>(id);
					const auto local = transform ? QFE::MATH::Matrix4x4::MakeAffineMatrix(transform->transform) : QFE::MATH::Matrix4x4::MakeIdentity4x4();
					QFE::MATH::EulerTransform placed{};
					if (TryDecomposeSpawnTransform(QFE::MATH::Matrix4x4::Multiply(local, spawnWorld), placed)) {
						if (!transform) transform = &entities.AddDefaultComponent<SCENE::TransformComponent>(id);
						transform->transform = placed;
						SCENE::ClearParent(entities, id);
					} else {
						// 分解できない場合は親子行列を使い、見た目の配置を損なわない。
						(void)SCENE::SetParent(entities, id, request.id);
						QFE_LOG("Entity spawner transform contains shear or zero scale; some gameplay systems may not support its parent transform: " + asset, QFE::LogLevel::Warning);
					}
				}
				if (entities.HasComponent<SCENE::SceneEntitySpawnerComponent>(id)) pending.push_back({ id, ancestors });
			}
		}
	}

	void UpdateAllSceneEntitySpawners(SCENE::SceneManager& scene) {
		// 新しく読み込まれたサブシーンも、初回描画の前にスポナーを展開する。
		for (const auto sceneId : scene.GetSceneIds()) {
			if (scene.SetCurrentScene(sceneId)) UpdateSceneEntitySpawners(scene);
		}
		scene.SetCurrentScene(SCENE::MainSceneId);
	}

	std::filesystem::path ResolveSceneSpawnAsset(const std::string& relativePath) {
		if (relativePath.empty()) return {};
		const std::filesystem::path path(std::u8string(
			reinterpret_cast<const char8_t*>(relativePath.data()), relativePath.size()));
		if (path.is_absolute() || path.has_root_name() || path.has_root_directory()) return {};
		std::string extension = path.extension().string();
		std::transform(extension.begin(), extension.end(), extension.begin(),
			[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		if (extension != ".scene" && extension != ".json") return {};
		// フレームワークが保持するプロジェクトのシーンアセットを基準にする。
		const auto root = PROJECT::Assets() / (PROJECT::Root().empty() ? "scene" : "scenes");
		const auto candidate = root / path;
		std::error_code error;
		// 別フォルダーや別名へのフォールバックを行わず、消えた参照先の誤生成を防ぐ。
		if (!PROJECT::IsWithin(candidate, root) || !std::filesystem::is_regular_file(candidate, error) || error) return {};
		return candidate;
	}

	void UpdateSceneSpawnRequests(SCENE::SceneManager& sceneManager) {
		struct Request { std::string path; QFE::MATH::Vector3 position; };
		std::vector<Request> requests;
		// 走査中のストレージ再配置を避けるため、要求を集めてから追加する。
		sceneManager.GetCurrentSceneEntityManager().Each<SCENE::SceneSpawnComponent>(
			[&](uint32_t, SCENE::SceneSpawnComponent& spawn) {
				if (!spawn.request) spawn.requestHandled = false;
				else if (!spawn.requestHandled) {
					spawn.requestHandled = true;
					spawn.pendingRequests.push_back({ spawn.selectedSceneIndex, spawn.spawnAll });
				}
				for (const auto& pending : spawn.pendingRequests) {
					if (pending.all) {
						if (spawn.scenePaths.empty()) requests.push_back({ {}, spawn.position });
						for (const auto& path : spawn.scenePaths) requests.push_back({ path, spawn.position });
					} else if (pending.sceneIndex < spawn.scenePaths.size()) {
						requests.push_back({ spawn.scenePaths[pending.sceneIndex], spawn.position });
					} else {
						QFE_LOG("Scene spawn index is out of range: " + std::to_string(pending.sceneIndex), QFE::LogLevel::Error);
					}
				}
				spawn.pendingRequests.clear();
			});
		for (const auto& request : requests) {
			const auto path = ResolveSceneSpawnAsset(request.path);
			if (path.empty()) {
				QFE_LOG("Scene spawn asset is unfilled or missing: " + request.path, QFE::LogLevel::Error);
				continue;
			}
			const auto utf8 = path.u8string();
			const std::string pathString(reinterpret_cast<const char*>(utf8.data()), utf8.size());
			sceneManager.AppendScene(pathString, request.position);
		}
	}

	void UpdateSceneControlRequests(SCENE::SceneManager& sceneManager) {
		struct Request { std::string name; std::string path; bool updating; bool visible; };
		std::vector<Request> requests;
		// 走査中にシーンを追加すると参照が無効になるため、要求を先にコピーする。
		sceneManager.GetCurrentSceneEntityManager().Each<SCENE::SceneControlComponent>(
			[&](uint32_t, SCENE::SceneControlComponent& control) {
				if (!control.request) { control.requestHandled = false; return; }
				if (control.requestHandled) return;
				control.requestHandled = true;
				requests.push_back({ control.sceneName, control.scenePath, control.updating, control.visible });
			});
		for (const auto& request : requests) {
			auto id = sceneManager.FindScene(request.name);
			if (id == SCENE::InvalidSceneId) {
				const auto path = ResolveSceneSpawnAsset(request.path);
				if (path.empty() || request.name.empty()) {
					QFE_LOG("Scene control asset is unfilled or missing: " + request.path, QFE::LogLevel::Error);
					continue;
				}
				const auto utf8 = path.u8string();
				id = sceneManager.LoadSubScene(request.name,
					std::string(reinterpret_cast<const char*>(utf8.data()), utf8.size()));
			}
			if (id == SCENE::InvalidSceneId) {
				QFE_LOG("Failed to load controlled scene: " + request.name, QFE::LogLevel::Error);
				continue;
			}
			sceneManager.SetSceneUpdating(id, request.updating);
			sceneManager.SetSceneVisible(id, request.visible);
		}
	}

	/// ISceneState の実装
	std::unique_ptr<ISceneState>
	IdleSceneState::Update(SCENE::SceneManager& sceneManager, uint64_t sceneId, float) {
		QFE::EntityManager* entityManager = sceneManager.GetSceneEntityManager(sceneId);
		const std::string* currentPath = sceneManager.GetScenePath(sceneId);
		if (!entityManager || !currentPath) return nullptr;
		std::string requestedSceneName;
		bool hasRequest = false;
		entityManager->Each<SCENE::SceneChangeComponent>(
			[&](uint32_t, SCENE::SceneChangeComponent& sceneChange) {
				if (hasRequest || !sceneChange.request) return;
				sceneChange.request = false;
				hasRequest = true;
				if (sceneChange.nextSceneNumber < sceneChange.sceneNames.size()) {
					requestedSceneName = sceneChange.sceneNames[sceneChange.nextSceneNumber];
				}
			});

		if (hasRequest && !requestedSceneName.empty()) {
			const std::filesystem::path sceneFile = FindSceneFile(
				requestedSceneName, *currentPath);
			if (!sceneFile.empty()) {
				// ロード側は UTF-8 を受け取るため、Windows のローカルコードページに変換しない。
				const auto utf8 = sceneFile.u8string();
				return std::make_unique<FadeOutSceneState>(
					std::string(reinterpret_cast<const char*>(utf8.data()), utf8.size()));
			}
		}
		return nullptr;
	}

	// FadeOutSceneState の実装
	FadeOutSceneState::FadeOutSceneState(std::string targetScenePath)
		: targetScenePath_(std::move(targetScenePath)) {}

	std::unique_ptr<ISceneState>
	FadeOutSceneState::Update(SCENE::SceneManager& sceneManager, uint64_t sceneId, float deltaTime) {
		const float safeDeltaTime = deltaTime > 0.0f ? deltaTime : 0.0f;
		elapsedSeconds_ += safeDeltaTime;
		fadeAlpha_ = elapsedSeconds_ / fadeDurationSeconds_;
		if (fadeAlpha_ > 1.0f) fadeAlpha_ = 1.0f;
		if (fadeAlpha_ >= 1.0f) {
			// 要求元のシーンだけを入れ替え、ほかの EntityManager は維持する。
			if (!sceneManager.ReplaceScene(sceneId, targetScenePath_)) {
				QFE_LOG("Failed to change scene: " + targetScenePath_, QFE::LogLevel::Error);
			}
			return std::make_unique<FadeInSceneState>();
		}
		return nullptr;
	}

	// FadeInSceneState の実装
	std::unique_ptr<ISceneState>
	FadeInSceneState::Update(SCENE::SceneManager&, uint64_t, float deltaTime) {
		const float safeDeltaTime = deltaTime > 0.0f ? deltaTime : 0.0f;
		elapsedSeconds_ += safeDeltaTime;
		fadeAlpha_ = 1.0f - elapsedSeconds_ / fadeDurationSeconds_;
		if (fadeAlpha_ < 0.0f) fadeAlpha_ = 0.0f;
		if (fadeAlpha_ <= 0.0f) {
			return std::make_unique<IdleSceneState>();
		}
		return nullptr;
	}

}
