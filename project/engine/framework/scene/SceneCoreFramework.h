#pragma once
#include "scene/SceneManager.h"
#include <functional>
#include <span>

namespace QFE::FRAMEWORK {
	// NetworkFramework と同様、データ型を共有し、操作をフレームワークに集約する。
	// 実装側の変更がアプリケーションに広がらないようにするための窓口。
	void InitializeScene(SCENE::SceneManager& scene);
	uint32_t CreateSceneCamera(SCENE::SceneManager& scene);
	uint32_t CreateSceneDirectionalLight(SCENE::SceneManager& scene);
	// ECS の所有権はシーンに残る。参照はシーンマネージャーの寿命内で使用する。
	EntityManager& GetSceneEntities(SCENE::SceneManager& scene);
	/// @brief 読み込まれた各シーンのエンティティを順に処理する。
	void ForEachSceneEntities(SCENE::SceneManager& scene, const std::function<void(EntityManager&)>& callback);
	// 非表示のシーンでも描画用エンティティを片付けられるよう、表示状態を添えて全シーンを列挙する。
	void ForEachSceneEntitiesWithVisibility(SCENE::SceneManager& scene, const std::function<void(EntityManager&, bool)>& callback);
	// シーン ID を公開せず、現在の処理対象がメインシーンか確認する。
	bool IsMainSceneCurrent(const SCENE::SceneManager& scene);
	// 呼び出し時点の一覧から更新対象を選び、処理後はメインシーンに戻す。
	void ForEachUpdatingScene(SCENE::SceneManager& scene, const std::function<void()>& update);
	/// @brief 読み込まれた全シーンの入力制御を合わせ、アクションが許可されているか調べる。
	bool IsGameActionEnabled(SCENE::SceneManager& scene, const std::string& action);
	/// @brief 読み込まれたシーンに一つでも操作を禁止する設定があるか調べる。
	bool HasBlockedGameInput(SCENE::SceneManager& scene);
	/// @brief 読み込み中のシーンで死亡画面が有効か確認する。
	bool HasActiveDeathScreen(SCENE::SceneManager& scene);
	// 自動再生待ちも含め、ムービー中はゲーム側の更新開始前から判定する。
	bool HasActiveMovie(SCENE::SceneManager& scene);
	// 死亡したフレームからアニメーションに同じ倍率を適用する。
	float GetDeathScreenTimeScale(SCENE::SceneManager& scene);
	// 実時間で死亡演出を進め、完了時はタイトルへ遷移する。
	float UpdateDeathScreen(SCENE::SceneManager& scene, float realDeltaTime, bool& sceneChanged);
	// 未保存時は空文字列。参照はシーンの変更をまたいで保持しない。
	const std::string& GetScenePath(const SCENE::SceneManager& scene);
	void LoadScene(SCENE::SceneManager& scene, const std::string& path);
	bool LoadScene(SCENE::SceneManager& scene, const nlohmann::json& data);
	void SaveScene(SCENE::SceneManager& scene, const std::string& path);
	// 保存前のファイル内容を退避し、保存操作を取り消せるようにする。
	nlohmann::json ReadSceneJson(SCENE::SceneManager& scene, const std::string& path);
	// シーン内容と保存先を合わせて退避し、読み込み操作を取り消せるようにする。
	SCENE::SceneSnapshot CaptureScene(SCENE::SceneManager& scene);
	bool RestoreScene(SCENE::SceneManager& scene, const SCENE::SceneSnapshot& snapshot);
	uint32_t LoadSceneEntity(SCENE::SceneManager& scene, const std::string& path);
	// シーンの原点が origin になるよう、エンティティを追加する。
	uint32_t AppendScene(SCENE::SceneManager& scene, const std::string& path, const QFE::MATH::Vector3& origin);
	// scenes フォルダーからの相対パスを、存在するシーンアセットに解決する。
	std::filesystem::path ResolveSceneSpawnAsset(const std::string& relativePath);
	// イベント等からの追加要求をまとめて処理する。
	void UpdateSceneSpawnRequests(SCENE::SceneManager& scene);
	// 実行時のみ、現在のシーンにあるエンティティスポナーを展開する。
	void UpdateSceneEntitySpawners(SCENE::SceneManager& scene);
	// 停止中のシーンも描画に備えて展開し、処理後はメインシーンに戻す。
	void UpdateAllSceneEntitySpawners(SCENE::SceneManager& scene);
	// 現在更新中のシーンから、独立シーンの読み込みと状態変更を要求する。
	void UpdateSceneControlRequests(SCENE::SceneManager& scene);
	// ゲーム側の部屋を、ワールド座標の範囲と任意のカメラ設定で表す。
	struct RoomRegion {
		uint32_t entityId;
		MATH::Vector3 center;
		MATH::Vector3 halfExtents;
		MATH::Vector3 cameraOffset;
		bool cameraEnabled;
	};
	// 範囲はワールド軸に沿い、境界上の点も部屋に含める。
	bool IsInsideRoomBounds(const MATH::Vector3& position, const MATH::Vector3& center, const MATH::Vector3& halfExtents);
	void UpdateRoomCameras(EntityManager& entities, float deltaTime, std::span<const RoomRegion> regions);
}


#include "math/MathInclude.h"
#include "graphics/interface/DirectXRenderFramework.h"
#include <unordered_map>
#include <vector>

namespace QFE::SCENE {
	class SceneManager;
}

namespace QFE::GRAPHIC {
	class IGraphicEngine;
	enum class DirectXResourceHandle : uint32_t;
	enum class BLASHandle : uint32_t;
}

namespace QFE::FRAMEWORK {
	/// @brief シーンマネージャーを使用してエンティティを作成する関数
	uint32_t CreateEntity(QFE::SCENE::SceneManager& sceneManager, const std::string& name);
	/// @brief シーンマネージャーを使用してエンティティを作成し、マテリアルコンポーネントを追加する関数
	uint32_t CreateEntityWithMaterial(QFE::SCENE::SceneManager& sceneManager, const std::string& name, const QFE::MATH::Vector4& albedoColor);

	/// @brief メインカメラの行列を更新してview-projection行列を返す。
	QFE::MATH::Matrix4x4 UpdateMainCamera(
		QFE::SCENE::SceneManager& sceneManager, QFE::MATH::Vector3* outCameraPosition = nullptr);

	/// @brief 描画可能なSpriteRenderComponentを描画順に最終ターゲットへ描画する。
	void DrawSceneSprites(
		QFE::SCENE::SceneManager& sceneManager,
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		QFE::GRAPHIC::PSOHandle psoHandle,
		QFE::GRAPHIC::ViewPortHandle viewportHandle,
		QFE::GRAPHIC::ScissorRectHandle scissorRectHandle,
		QFE::GRAPHIC::DirectXResourceHandle vertexBufferHandle,
		QFE::GRAPHIC::RenderTargetHandle renderTarget);

}
