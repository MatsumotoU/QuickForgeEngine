#pragma once

#include "framework/application/IQuickForgeEngine.h"
#include "InspectorOptions.h"

#include <algorithm>
#include <cctype>
#include <imgui/imgui.h>
#include <imgui_stdlib.h>

namespace QFE::EDITOR {
	struct ColorPalette;

	/// @brief Archive のリフレクション情報から ImGui の編集UIを生成する
	class ImGuiArchive final : public Archive {
	public:
		using Archive::Process;

		/// @brief 制御点の登録と視点の復元に使う Scene ビューのカメラ姿勢を借りる
		ImGuiArchive(EntityManager& entities, uint32_t id, const InspectorOptions& options, ColorPalette& palette,
			MATH::EulerTransform& debugCamera)
			: entityManager_(&entities), entityId_(id), options_(options), palette_(palette), debugCamera_(debugCamera) {}
		/// @brief 専用 UI を持つコンポーネントを優先して編集する
		void DrawComponent(const std::string& name);
		/// @brief 編集中のコンポーネント名を設定する
		void SetComponentType(const std::string& name) { componentType_ = name; }

		/// @brief 保存データの読み込み時だけ行う変換を避ける
		bool IsLoading() const override {
			return false;
		}
		/// @brief 現在の構造体で定義されたフィールドをすべて扱う
		bool HasField(const std::string&) const override {
			return true;
		}

		/// @brief bool の編集欄を描画する
		void Process(const std::string& name, bool& value) override;
		/// @brief float の編集欄を描画する
		void Process(const std::string& name, float& value) override;
		/// @brief int32_t の編集欄を描画する
		void Process(const std::string& name, int32_t& value) override;
		/// @brief uint32_t の編集欄を描画する
		void Process(const std::string& name, uint32_t& value) override;
		/// @brief std::string の編集欄を描画する
		void Process(const std::string& name, std::string& value) override;
		/// @brief std::vector<std::string> の編集欄を描画する
		void Process(const std::string& name, std::vector<std::string>& value) override;

		/// @brief MATH::Vector2 の編集欄を描画する
		void Process(const std::string& name, MATH::Vector2& value) override;
		/// @brief MATH::Vector3 の編集欄を描画する
		void Process(const std::string& name, MATH::Vector3& value) override;
		/// @brief 色を表す Vector4 だけパレットと数値入力を併用する
		void Process(const std::string& name, MATH::Vector4& value) override;

		/// @brief MATH::EulerTransform の編集欄を描画する
		void Process(const std::string& name, MATH::EulerTransform& value) override;
		/// @brief std::vector<MATH::EulerTransform> の編集欄を描画する
		void Process(const std::string& name, std::vector<MATH::EulerTransform>& value) override;
		/// @brief カメラとスプライン移動に共通の制御点を編集する
		void Process(const std::string& name, std::vector<MATH::SplineControlPoint>& value) override;
		/// @brief MATH::Matrix4x4 の編集欄を描画する
		void Process(const std::string& name, MATH::Matrix4x4& value) override;
		/// @brief MATH::Bit32 の編集欄を描画する
		void Process(const std::string& name, MATH::Bit32& value) override;
		/// @brief EntityReference の編集欄を描画する
		void Process(const std::string& name, EntityReference& value) override;
		/// @brief nlohmann::json の編集欄を描画する
		void Process(const std::string& name, nlohmann::json& value) override;

	private:
		/// @brief 構造体配列の追加と削除を反映する
		void ProcessReflectedArray(
			const std::string& name,
			const std::string& itemTypeName,
			std::size_t size,
			const ResizeReflectedArray& resize,
			const EraseReflectedArrayItem& erase,
			const ReflectArrayItem& reflect) override;

		EntityManager* entityManager_;
		uint32_t entityId_;
		const InspectorOptions& options_;
		ColorPalette& palette_;
		MATH::EulerTransform& debugCamera_;
		std::string componentType_;
	};
}
