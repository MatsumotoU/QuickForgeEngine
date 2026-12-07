#pragma once
#include <unordered_map>
#include <memory>

#include "framework/graphic/GraphicEngineCoreFramework.h"


namespace QFE::FRAMEWORK{
	/// @brief ゲームエンジンの機能をすべて持ったクラス
	class QuickForgeEngine final {
	public:


	private:
		std::unique_ptr<QFE::GRAPHIC::IGraphicEngine> graphicEngine_;
	};
}
