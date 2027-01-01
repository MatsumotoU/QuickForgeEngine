#pragma once
// Windows のマクロと標準ライブラリの最小値および最大値の関数の衝突を防ぐ
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "framework/application/IQuickForgeEngine.h"
#include "framework/application/built-in/RenderingFramework.h"
#include "window/GridPlacement.h"
#include "inspector/InspectorOptions.h"
#include "inspector/ColorPalette.h"
#include <set>
#include <deque>
#include <map>
#include <optional>
#include <vector>

namespace QFE::EDITOR {
	/// @brief 1つの編集用シーンを共有する5つのウィンドウ
	class SceneDataEditor final {
	public:
		/// @brief 初期化済みのエンジンを借りて両ビューの描画先を確保する
		SceneDataEditor(FRAMEWORK::IQuickForgeEngine& engine, const std::filesystem::path& root);
		/// @brief PreDraw と PostDraw の間で編集とプレビューを行う
		void Draw();
		/// @brief アセット登録とプレビュー用バッファの確保を描画開始前に行う
		void Update();

	private:
		using Json = nlohmann::json;
		using Path = std::filesystem::path;
		using Snapshot = std::map<uint32_t, Json>;
		/// @brief エンジンと同様に拡張子の大文字小文字を区別しない
		static std::string Extension(const Path& path);
		/// @brief ImGui の表示名とエンジンの検索キーを UTF-8 に統一する
		static std::string Utf8(const Path& path) {
			const auto text = path.generic_u8string();
			return { reinterpret_cast<const char*>(text.data()), text.size() };
		}
		/// @brief 保存用の姿勢を編集カメラとギズモで共有する
		static MATH::EulerTransform Pose(const Json& components);
		/// @brief 編集した姿勢だけを反映する
		static void SetPose(Json& components, const MATH::EulerTransform& pose);
		/// @brief 親の削除に伴う子の削除も履歴に反映する
		void Remove(uint32_t id);
		/// @brief 描画先と対応する深度バッファ
		struct View {
			GRAPHIC::RenderTargetHandle color;
			GRAPHIC::DepthStencilHandle depth;
		};
		/// @brief 編集対象をエンジンが所有するシーンから取得する
		EntityManager& Entities() const;
		/// @brief 連続操作の最初の変更だけを履歴に積む
		void BeforeEdit();
		/// @brief ID を保ったまま編集中のシーンを復元する
		void Restore(const Snapshot& data);
		/// @brief 操作方向に応じて履歴を移す
		void History(bool redo);
		/// @brief アセットの配置と置換では未登録の型を拒否する
		void Validate(const Json& components) const;
		/// @brief 未登録の型は退避してシーンを開き 失敗時は元の編集内容を維持する
		void Open(const Path& path);
		/// @brief 保存結果を確認してからファイルを置き換える
		void Save(const Path& path);
		/// @brief シーン操作とウィンドウの再表示を提供する
		void Menu();
		/// @brief アセット一覧とペイント対象を同期する
		void Refresh();
		/// @brief 種類別にアセットを表示し ドラッグ配置とペイント選択を受け付ける
		void AssetBrowser();
		/// @brief 画像やモデルから描画に必要な構成を生成する
		void Place(const Path& asset, MATH::Vector3 position);
		/// @brief 配置とプレビューで同じ元データを共有する
		std::vector<Json> ReadAsset(const Path& asset) const;
		/// @brief ペイント対象をシーンに保存せず編集ビューだけに重ねる
		void Preview(MATH::Vector3 position);
		/// @brief アセット内の UUID 参照を配置ごとに張り替える
		/// @param replaceId 置換時は先頭の要素に既存の ID と UUID を引き継ぐ
		void Append(std::vector<Json> items, MATH::Vector3 offset, uint32_t replaceId = UINT32_MAX);
		/// @brief 名前と姿勢を持つ新規エンティティを作る
		void Create(const std::string& name, Json components);
		/// @brief エンティティの選択と生成を扱う
		void Hierarchy();
		/// @brief 選択範囲をペイントで再利用できる形式で保存する
		void SaveSelection(const Path& path);
		/// @brief 選択対象の ID と外部参照を維持してアセットを差し替える
		void ReplaceSelection(const Path& path);
		/// @brief 選択とギズモの対象を同期する
		void Select(uint32_t id);
		/// @brief 削除や履歴復元で消えた ID を選択から外す
		void PruneSelection();
		/// @brief 登録済みの型を共通の編集画面で扱う
		void Inspector();
		/// @brief シーンのメインカメラでプレビューする
		void GameViewer();
		/// @brief 編集カメラと配置ツールを扱う
		void SceneViewer();

		FRAMEWORK::IQuickForgeEngine& engine_;
		SCENE::SceneInstanceHandle scene_;
		/// @brief 両ビューで共有し 編集対象の自己参照は同じハンドルに解決する
		FRAMEWORK::SceneDrawContext previewContext_;
		/// @brief 編集対象の切り替え後も以前のプレビュー用インスタンスを再利用する
		std::unordered_map<std::string, SCENE::SceneInstanceHandle> previewInstances_;
		bool refreshSceneReferences_ = true;
		/// @brief シーンデータを変更せず 両ビューのテクスチャプレビューだけを切り替える
		bool previewSceneTextures_ = true;
		MoveToTopStack<SCENE::SceneInstanceHandle> previewOrder_;
		View sceneView_{}, gameView_{};
		MATH::CameraData camera_;
		GridPlacement grid_;
		/// @brief スナップやペイントの状態に依存せず配置面を表示する
		bool showGrid_ = true;
		/// @brief ゲーム画面に重ねず編集ビューだけに視錐台を表示する
		bool showCameraFrustums_ = true;
		Path root_, path_, pendingPath_;
		/// @brief 未保存の確認をメニューと同じ ImGui スコープで行うための予約
		bool openFromBrowser_ = false;
		std::string fileName_, status_;
		std::vector<Path> assets_, brushes_;
		/// @brief 一覧更新時に分類し 毎フレームの再分類を避ける
		std::map<std::string, std::vector<Path>> assetGroups_;
		/// @brief 画像やシーンを選んでもペイント対象は維持する
		Path selectedAsset_;
		Path brush_;
		Path previewPath_;
		std::vector<Json> preview_;
		std::optional<MATH::Vector3> lastPaint_;
		float radius_ = 0.5f;
		int operation_ = 0;
		bool local_ = false, paint_ = false, reload_ = false;
		/// @brief 当たり判定の表示設定は編集ビュー内だけに適用する
		bool showColliders_ = true, selectedCollidersOnly_ = false;
		bool visible_[5] = { true, true, true, true, true };
		uint32_t selected_ = UINT32_MAX;
		std::set<uint32_t> selection_;
		std::string groupName_, entityFile_;
		Path replacement_;
		InspectorOptions options_;
		/// @brief アセットの再走査で初期化される候補一覧から独立させる
		ColorPalette palette_;
		// 保存対象のフィールドだけを保持し GPU ハンドルなどを履歴に含めない
		Snapshot data_;
		/// @brief 未登録の型は編集対象から分離し 削除や取り消しの履歴には含める
		Snapshot unregistered_;
		/// @brief 編集可能なデータと退避したデータを同時に復元する
		struct HistoryEntry {
			Snapshot data;
			Snapshot unregistered;
		};
		std::deque<HistoryEntry> undo_, redo_;
		bool editing_ = false, dirty_ = false;
	};
}
