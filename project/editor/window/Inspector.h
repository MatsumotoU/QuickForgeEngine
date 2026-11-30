#pragma once
#include "IEditorWindow.h"
#include <imgui/imgui.h>
#include <string>
#include <vector>

namespace QFE {
	class EntityManager;
}
namespace QFE::ASSET { class ModelLoader; }
namespace QFE::FRAMEWORK { struct GameInputAction; }
namespace QFE::SCENE { struct CollisionGroupSettings; }

namespace QFE::EDITOR {
	class ComponentInspectorRegistry;

	/// @brief Inspectorはエンティティの情報を表示します
	class Inspector final : public IEditorWindow {
	public:
		/// @brief Inspectorのコンストラクタ
		Inspector(
			QFE::EntityManager* entityManager,
			QFE::ASSET::ModelLoader* modelLoader,
			const ComponentInspectorRegistry* componentInspectorRegistry,
			const std::vector<std::string>* gameTags,
			const std::vector<QFE::FRAMEWORK::GameInputAction>* gameInputActions,
			const QFE::SCENE::CollisionGroupSettings* collisionGroups);

		/// @brief ウィンドウの初期化処理
		void Initialize() override;
		/// @brief ウィンドウの描画処理
		void Draw(std::set<uint32_t>& selectedEntities, EditorCommandList& commandList) override;

		/// @brief ウィンドウの名前を取得する
		std::string GetWindowName() override;
		/// @brief ウィンドウがアクティブかどうかを取得する
		bool GetIsActive() override;
		/// @brief ウィンドウのアクティブ状態を設定する
		bool SetIsActive(bool isActive) override;
		/// @brief ウィンドウがフォーカスされているかどうかを取得する
		bool GetIsFocus() override;

	private:
		/// @brief コンポーネントの情報を描画する処理
		void DrawComponents(uint32_t entityId);
		/// @brief コンポーネント追加処理
		void AddComponentUI(uint32_t entityId, EditorCommandList& commandList);

		QFE::EntityManager* entityManager_;
		QFE::ASSET::ModelLoader* modelLoader_;
		const ComponentInspectorRegistry* componentInspectorRegistry_;
		const std::vector<std::string>* gameTags_;
		const std::vector<QFE::FRAMEWORK::GameInputAction>* gameInputActions_;
		const QFE::SCENE::CollisionGroupSettings* collisionGroups_;
		bool isActive_;
		bool isFocus_;
	};
}
