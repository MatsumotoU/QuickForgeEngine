#include "SceneDataEditor.h"
#ifdef USE_IMGUI
#include "framework/application/built-in/RenderingFramework.h"
#include "framework/application/built-in/ImGuiUtilityFramework.h"
#include <algorithm>

namespace QFE::EDITOR {
	void SceneDataEditor::GameViewer() {
		// メインカメラがない場合に編集カメラの映像を誤表示しない
		const bool main = std::any_of(data_.begin(), data_.end(), [](const auto& entry) {
			const auto& components = entry.second;
			return components.contains("CameraComponent") && components.at("CameraComponent").value("isMainCamera", false);
		});
		if (!main) { ImGui::TextDisabled("No main camera"); return; }
		const auto size = ImGui::GetContentRegionAvail();
		const float width = std::min(size.x, size.y * 16.f / 9.f);
		if (width <= 0) return;
		// 編集ビューと同じ参照先をメインカメラから描画する
		FRAMEWORK::DrawScene(&engine_, scene_, gameView_.color, gameView_.depth, &previewContext_);
		FRAMEWORK::DrawImGuiImage(engine_, gameView_.color, width, width * 9.f / 16.f);
	}
}
#endif
