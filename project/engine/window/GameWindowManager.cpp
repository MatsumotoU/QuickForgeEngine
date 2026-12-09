#include "GameWindowManager.h"
#include "GameWindow.h"
#include "EngineDefines.h"

namespace QFE::WINDOW {

	GameWindowManager::GameWindowManager() {
	}

	void GameWindowManager::Initialize() {
		
	}

	void GameWindowManager::Update() {
		for (auto& window : windows) {
			window->Update();
		}
	}

	void GameWindowManager::Draw() {
		for (auto& window : windows) {
			window->Draw();
		}
	}

	void GameWindowManager::Shutdown() {
		for (auto& window : windows) {
			window->Shutdown();
		}
		windows.clear();
	}

	bool GameWindowManager::PeekWindowMessage() {
		// メッセージを処理
		MSG msg{};
		while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
			if (msg.message == WM_QUIT) {
				return false;
			}
			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}
		return true;
	}

	void GameWindowManager::AddWindow(uint32_t width, uint32_t height, const std::string& windowName) {
		auto window = std::make_unique<GameWindow>();
		window->Initialize(width, height, windowName);
		windows.push_back(std::move(window));
	}

	bool GameWindowManager::IsWindowActive() const {
		for (const auto& window : windows) {
			if (window->IsWindowActive()) {
				return true;
			}
		}
		
		return false;
	}

	std::vector<DroppedFile> GameWindowManager::ConsumeDroppedFiles() {
		std::vector<DroppedFile> result;
		for (const auto& window : windows) {
			if (auto* gameWindow = dynamic_cast<GameWindow*>(window.get())) {
				auto files = gameWindow->ConsumeDroppedFiles();
				result.insert(result.end(), files.begin(), files.end());
			}
		}
		return result;
	}

	HWND GameWindowManager::GetWindow(const std::string& windowName) const {
		for (const auto& window : windows) {
			if (window->GetWindowName() == windowName) {
				// IGameWindow* から GameWindow* へキャスト
				if (auto gameWindow = dynamic_cast<GameWindow*>(window.get())) {
					return gameWindow->GetHwnd();
				}
			}
		}
		QFE_REPORT_SYSTEM_ERROR(std::string("GameWindowManager: Window not found - ") + windowName, SystemError::Abort);
		return nullptr;
	}

	HWND GameWindowManager::GetMainWindow() const {
		if (windows.empty()) {
			return nullptr;
		}
		const auto* gameWindow = dynamic_cast<const GameWindow*>(windows.front().get());
		return gameWindow != nullptr ? gameWindow->GetHwnd() : nullptr;
	}

}
