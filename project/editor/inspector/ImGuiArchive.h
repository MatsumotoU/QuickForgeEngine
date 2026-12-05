#pragma once

#include "ecs/component/Archive.h"

#include <algorithm>
#include <cctype>
#include <imgui/imgui.h>
#include <imgui_stdlib.h>

namespace QFE {
	class EntityManager;
}
namespace QFE::ASSET { class ModelLoader; }
namespace QFE::FRAMEWORK { struct GameInputAction; }
namespace QFE::SCENE { struct CollisionGroupSettings; }

namespace QFE::EDITOR {
	class ComponentInspectorRegistry;
	/// @brief Archive のリフレクション情報から ImGui の編集UIを生成する。
	class ImGuiArchive final : public Archive {
	public:
		using Archive::Process;

		ImGuiArchive(EntityManager* entityManager, uint32_t entityId, ASSET::ModelLoader* modelLoader,
			const std::vector<std::string>* gameTags, const ComponentInspectorRegistry* componentInspectorRegistry,
			const std::vector<QFE::FRAMEWORK::GameInputAction>* gameInputActions,
			const QFE::SCENE::CollisionGroupSettings* collisionGroups);
		/// @brief 編集中のコンポーネント名を設定する。
		void SetComponentType(const std::string& name) { componentType_ = name; }

		bool IsLoading() const override {
			return false;
		}
		bool HasField(const std::string&) const override {
			return true;
		}

		void Process(const std::string& name, bool& value) override;
		void Process(const std::string& name, float& value) override;
		void Process(const std::string& name, int32_t& value) override;
		void Process(const std::string& name, uint32_t& value) override;
		void Process(const std::string& name, std::string& value) override;
		void Process(const std::string& name, std::vector<std::string>& value) override;

		void Process(const std::string& name, MATH::Vector2& value) override;
		void Process(const std::string& name, MATH::Vector3& value) override;
		void Process(const std::string& name, MATH::Vector4& value) override;

		void Process(const std::string& name, MATH::EulerTransform& value) override;
		void Process(const std::string& name, std::vector<MATH::EulerTransform>& value) override;
		void Process(const std::string& name, std::vector<SCENE::SplineControlPoint>& value) override;
		void Process(const std::string& name, MATH::Matrix4x4& value) override;
		void Process(const std::string& name, MATH::Bit32& value) override;
		void Process(const std::string& name, EntityReference& value) override;
		void Process(const std::string& name, nlohmann::json& value) override;

	private:
		void ProcessReflectedArray(
			const std::string& name,
			const std::string& itemTypeName,
			std::size_t size,
			const ResizeReflectedArray& resize,
			const EraseReflectedArrayItem& erase,
			const ReflectArrayItem& reflect) override;

		EntityManager* entityManager_;
		uint32_t entityId_;
		ASSET::ModelLoader* modelLoader_;
		const std::vector<std::string>* gameTags_;
		const ComponentInspectorRegistry* componentInspectorRegistry_;
		const std::vector<QFE::FRAMEWORK::GameInputAction>* gameInputActions_;
		const QFE::SCENE::CollisionGroupSettings* collisionGroups_;
		std::string componentType_;
	};
}
